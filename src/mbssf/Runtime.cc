/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the running key management server
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Runtime.hh"

#include <algorithm>

MBSSF_NAMESPACE_START

namespace {

/* Where the local configuration has no rule for a user the UDM is asked, when the configuration names one.
   Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
std::unique_ptr<UdmAuthorizer> makeUdmAuthorizer(const RuntimeConfig &config, LocalAuthorizer &local)
{
    if (!config.udm.enabled) return nullptr;
    UdmConfig udm;
    udm.udmUrl = config.udm.url;
    CurlGetter::Options getter;
    getter.timeout = config.udm.timeout;
    getter.http2PriorKnowledge = config.udm.http2PriorKnowledge;
    getter.caFile = config.udm.caFile;
    return std::make_unique<UdmAuthorizer>(local, udm, std::make_unique<CurlGetter>(getter));
}

} // namespace

MbssfRuntime::MbssfRuntime(RuntimeConfig config, CredentialProvider &credentials)
    : m_config(std::move(config)), m_credentials(credentials), m_udmAuthorizer(makeUdmAuthorizer(m_config, m_authorizer)), m_mikey(m_config.mikey, m_udp),
      m_mbssf(m_config.mbssf, m_credentials, m_udmAuthorizer ? static_cast<Authorizer &>(*m_udmAuthorizer) : static_cast<Authorizer &>(m_authorizer), m_mikey)
{
    if (m_udmAuthorizer) m_udmAuthorizer->logger = m_config.mbssf.log;
    if (m_config.akmaCredentials) m_mbssf.setAkmaCredentials(m_config.akmaCredentials);
    if (m_config.allowAllUsers) m_authorizer.allowAll();
    for (const auto &[user, service] : m_config.allowedUsers) m_authorizer.allow(user, service);
}

MbssfRuntime::~MbssfRuntime() { stop(); }

bool MbssfRuntime::start()
{
    if (m_running) return true;
    if (!m_udp.start(m_mikey, m_config.mikeyBindAddress, m_config.mikeyBindPort)) return false;
    if (!m_http.start(m_mbssf, m_config.http)) {
        m_udp.stop();
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(m_stopMutex);
        m_stopRequested = false;
    }
    m_running = true;
    m_thread = std::thread([this] { run(); });
    return true;
}

void MbssfRuntime::stop()
{
    if (!m_running) return;
    {
        std::lock_guard<std::mutex> lock(m_stopMutex);
        m_stopRequested = true;
    }
    m_stopCv.notify_all();
    if (m_thread.joinable()) m_thread.join();
    m_http.stop();
    m_udp.stop();
    m_running = false;
}

void MbssfRuntime::run()
{
    std::unique_lock<std::mutex> lock(m_stopMutex);
    while (!m_stopRequested) {
        m_stopCv.wait_for(lock, m_config.tickInterval, [this] { return m_stopRequested; });
        if (m_stopRequested) break;
        lock.unlock();
        tick(std::chrono::system_clock::now());
        lock.lock();
    }
}

void MbssfRuntime::tick(TimePoint now)
{
    const auto due = m_mbssf.rotateDue(now);
    m_mbssf.deliver(due.deliveries);
    m_mikey.tick(now);
    KeyListener listener;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        listener = m_listener;
    }
    if (listener) {
        for (const auto &[session_id, msk_changed] : due.sessions) listener(session_id, msk_changed);
    }
}

std::optional<MbssfRuntime::Protection> MbssfRuntime::protect(const std::string &session_id, const std::vector<std::string> &service_ids, bool streaming,
                                                              const SrtpSession &srtp)
{
    if (!m_config.keyDomain || session_id.empty()) return std::nullopt;
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sessions.find(session_id);
    const bool created = it == m_sessions.end();
    if (created) {
        m_mbssf.protectSession(session_id, *m_config.keyDomain, m_config.keyPolicy, std::chrono::system_clock::now());
        it = m_sessions.emplace(session_id, SessionInfo{streaming, srtp, {}}).first;
    }
    bool ok = true;
    for (const auto &id : service_ids) {
        if (std::find(it->second.serviceIds.begin(), it->second.serviceIds.end(), id) != it->second.serviceIds.end()) continue;
        ProtectedService service;
        service.serviceId = id;
        service.sessionId = session_id;
        service.streaming = it->second.streaming;
        service.srtp = it->second.srtp;
        if (service.streaming) service.policy = SrtpPolicy::streamingDefault();
        if (m_mbssf.addService(service)) it->second.serviceIds.push_back(id);
        else ok = false;
    }
    if (!ok) {
        /* A session whose services could not all be added is not left with keys that nobody can ask for. */
        if (created) {
            m_mbssf.unprotectSession(session_id);
            m_sessions.erase(it);
        }
        return std::nullopt;
    }
    const auto msk = m_mbssf.currentMsk(session_id);
    if (!msk) return std::nullopt;
    return Protection{*m_config.keyDomain, msk->id.keyGroup};
}

bool MbssfRuntime::release(const std::string &session_id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_sessions.erase(session_id) == 0) return false;
    m_mbssf.unprotectSession(session_id);
    return true;
}

bool MbssfRuntime::isProtected(const std::string &session_id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_sessions.count(session_id) > 0;
}

std::optional<MbssfRuntime::Protection> MbssfRuntime::protection(const std::string &session_id) const
{
    if (!m_config.keyDomain || !isProtected(session_id)) return std::nullopt;
    const auto msk = m_mbssf.currentMsk(session_id);
    if (!msk) return std::nullopt;
    return Protection{*m_config.keyDomain, msk->id.keyGroup};
}

std::optional<Mtk> MbssfRuntime::currentMtk(const std::string &session_id) const { return m_mbssf.currentMtk(session_id); }
std::optional<Msk> MbssfRuntime::currentMsk(const std::string &session_id) const { return m_mbssf.currentMsk(session_id); }

std::optional<Bytes> MbssfRuntime::mtkMessage(const std::string &session_id)
{
    bool streaming = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto it = m_sessions.find(session_id);
        if (it == m_sessions.end()) return std::nullopt;
        streaming = it->second.streaming;
    }
    const auto msk = m_mbssf.currentMsk(session_id);
    const auto mtk = m_mbssf.currentMtk(session_id);
    if (!msk || !mtk) return std::nullopt;
    mikey::MtkMessage message;
    message.csbId = [] {
        const Bytes r = crypto::randomBytes(4);
        return (static_cast<std::uint32_t>(r[0]) << 24) | (static_cast<std::uint32_t>(r[1]) << 16) | (static_cast<std::uint32_t>(r[2]) << 8) | r[3];
    }();
    message.counter = mtk->counter;
    message.domain = msk->domain;
    message.mskId = msk->id;
    message.mtkId = mtk->id;
    message.mtk = mtk->key;
    if (streaming) message.salt = mtk->salt;
    return mikey::buildMtkMessage(message, msk->key, msk->rand);
}

void MbssfRuntime::setKeyListener(KeyListener listener)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_listener = std::move(listener);
}

MBSSF_NAMESPACE_STOP
