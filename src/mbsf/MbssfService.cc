/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the MBSSF module inside the MBSF
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the “License”).  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include "MbssfService.hh"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "ogs-app.h"

#include "Akma.hh"
#include "DistributionSessionDesc.hh"
#include "Gba.hh"
#include "ServerIdentification.hh"

MBSF_NAMESPACE_START

namespace {

/** Without a BSF or an AAnF to ask for the credentials of a UE (none configured), the key management server says it cannot (504, TS 33.246 table G.2.4-1). */
class NoCredentials : public mbssf::CredentialProvider {
public:
    mbssf::CredentialLookup find(const std::string &) override
    {
        mbssf::CredentialLookup lookup;
        lookup.status = mbssf::CredentialLookup::Status::Unavailable;
        return lookup;
    }
};

bool readFile(const std::string &path, std::string &content)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream text;
    text << in.rdbuf();
    content = text.str();
    return true;
}

} // namespace

MbssfService &MbssfService::self()
{
    static MbssfService service;
    return service;
}

void MbssfService::configure(const mbssfconfig::Node &node)
{
    mbssfconfig::Settings settings;
    if (auto problem = mbssfconfig::parse(node, settings)) throw std::out_of_range("Bad configuration at " + *problem);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_settings = std::move(settings);
}

bool MbssfService::configured() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_settings.has_value();
}

void MbssfService::setCredentialProvider(std::unique_ptr<mbssf::CredentialProvider> provider)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_credentials = std::move(provider);
}

bool MbssfService::running() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_runtime && m_runtime->running();
}

mbssf::MbssfRuntime *MbssfService::runtime() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_runtime.get();
}

void MbssfService::start()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_settings || m_runtime) return;

    mbssf::RuntimeConfig config = m_settings->runtime;
    /* The Server field names the server by its type and host name, with the release (TS 26.517 clause 8.2.3.3.1), and the type of this one is MBSSF.
       Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.3.3.6. */
    config.mbssf.serverHeader = serverident::headerValue("MBSSF", serverident::localHostName(), "libmbssf");
    config.mbssf.log = [](int level, const std::string &message) {
        switch (level) {
        case 0: ogs_error("MBSSF: %s", message.c_str()); break;
        case 1: ogs_warn("MBSSF: %s", message.c_str()); break;
        case 2: ogs_info("MBSSF: %s", message.c_str()); break;
        default: ogs_debug("MBSSF: %s", message.c_str()); break;
        }
    };
    if (!m_settings->tlsPrivateKeyFile.empty()) {
        if (!readFile(m_settings->tlsPrivateKeyFile, config.http.tlsKeyPem)) throw std::runtime_error("mbssf.server.tls.privateKey cannot be read: " + m_settings->tlsPrivateKeyFile);
        if (!readFile(m_settings->tlsCertificateFile, config.http.tlsCertPem)) throw std::runtime_error("mbssf.server.tls.certificate cannot be read: " + m_settings->tlsCertificateFile);
    } else {
        /* The clause has TLS supported on the content interfaces, and a server that has no key and certificate to give serves cleartext only. */
        ogs_warn("mbssf.server has no tls: the key management endpoint is served over cleartext HTTP");
    }
    /* A provider that was set is used; otherwise the keys of the UEs come from the BSF that the configuration names, or nowhere. */
    mbssf::CredentialProvider *provider = m_credentials.get();
    if (!provider && m_settings->gba.enabled) {
        /* The keys of the UEs come from the BSF over Nbsp_GBA; UICC key management and 2G GBA follow what the SecurityDescription announces.
           Basis: 3GPP TS 33.246 V19.0.0, clause 6.1. */
        mbssf::GbaConfig gba;
        gba.bsfUrl = m_settings->gba.bsfUrl;
        gba.nafFqdn = config.mbssf.nafFqdn;
        gba.uaSecurityProtocolId = m_settings->gba.uaSecurityProtocolId;
        gba.uiccKeyManagement = m_settings->description.uiccKeyManagement;
        gba.allow2gGba = m_settings->description.gba2gAllowed;
        gba.maxCacheAge = std::chrono::seconds(m_settings->gba.maxCacheAge);
        mbssf::CurlPoster::Options poster;
        poster.timeout = std::chrono::seconds(m_settings->gba.timeout);
        poster.http2PriorKnowledge = m_settings->gba.http2PriorKnowledge;
        poster.caFile = m_settings->gba.caFile;
        auto gba_provider = std::make_unique<mbssf::GbaCredentialProvider>(gba, std::make_unique<mbssf::CurlPoster>(poster));
        gba_provider->logger = config.mbssf.log;
        m_configured_credentials = std::move(gba_provider);
        provider = m_configured_credentials.get();
    }
    if (!provider) {
        m_configured_credentials = std::make_unique<NoCredentials>();
        provider = m_configured_credentials.get();
    }
    if (m_settings->akma.enabled) {
        /* The keys of the UEs that authenticate with AKMA come from the AAnF over Naanf_AKMA.
           Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
        mbssf::AkmaConfig akma;
        akma.aanfUrl = m_settings->akma.aanfUrl;
        akma.afFqdn = config.mbssf.nafFqdn;
        akma.uaSecurityProtocolId = m_settings->akma.uaSecurityProtocolId;
        akma.maxCacheAge = std::chrono::seconds(m_settings->akma.maxCacheAge);
        mbssf::CurlPoster::Options poster;
        poster.timeout = std::chrono::seconds(m_settings->akma.timeout);
        poster.http2PriorKnowledge = m_settings->akma.http2PriorKnowledge;
        poster.caFile = m_settings->akma.caFile;
        auto akma_provider = std::make_unique<mbssf::AkmaCredentialProvider>(akma, std::make_unique<mbssf::CurlPoster>(poster));
        akma_provider->logger = config.mbssf.log;
        m_akma_credentials = std::move(akma_provider);
        config.akmaCredentials = m_akma_credentials.get();
    }
    if (m_settings->udm.enabled) {
        /* Where the local configuration has no rule for a user, the UDM is asked whether the UE may register to the user service.
           Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
        config.udm.enabled = true;
        config.udm.url = m_settings->udm.udmUrl;
        config.udm.timeout = std::chrono::seconds(m_settings->udm.timeout);
        config.udm.http2PriorKnowledge = m_settings->udm.http2PriorKnowledge;
        config.udm.caFile = m_settings->udm.caFile;
    }
    auto runtime = std::make_unique<mbssf::MbssfRuntime>(config, *provider);
    if (!runtime->start()) throw std::runtime_error("the MBSSF key management server cannot start (the key and certificate, the HTTP port or the MIKEY port)");
    ogs_info("MBSSF key management server running (HTTP%s port %u, MIKEY port %u)", config.http.tlsKeyPem.empty() ? "" : "S", static_cast<unsigned>(runtime->httpPort()),
             static_cast<unsigned>(runtime->mikeyPort()));
    m_runtime = std::move(runtime);
    /* The description of the service protection is to say which of GBA and AKMA is supported, and the SecurityDescription has no property for it.
       Basis: 3GPP TS 33.501 V19.7.0, clause W.4.2. */
    const std::string indication = securitydesc::authenticationIndication(m_settings->description);
    if (indication.empty()) {
        ogs_warn("MBSSF: neither GBA nor AKMA is offered, so no UE can authenticate to the key management server; the SecurityDescription has no property to say so");
    } else {
        ogs_info("MBSSF: the user-plane procedure authenticates a UE with %s; the SecurityDescription has no property to announce it", indication.c_str());
    }
}

void MbssfService::stop()
{
    std::unique_ptr<mbssf::MbssfRuntime> runtime;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        runtime = std::move(m_runtime);
        m_sessions.clear();
    }
    if (runtime) runtime->stop();
    runtime.reset();
    std::lock_guard<std::mutex> lock(m_mutex);
    m_configured_credentials.reset();
    m_akma_credentials.reset();
}

std::shared_ptr<reftools::mbsf::SecurityDescription> MbssfService::securityDescription(const std::string &session_key,
                                                                                      const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, bool packet_method)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    /* Whether a Distribution Session is protected is the configuration's choice: the flag that the Application Provider would set has no attribute in the
       Nmbsf_MBSUserDataIngestSession OpenAPI.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.2. */
    if (!m_settings || !m_settings->protectAll || !m_runtime) return nullptr;
    std::vector<std::string> ids;
    for (const auto &id : service_ids) if (id && !id->empty()) ids.push_back(*id);
    const auto protection = m_runtime->protect(session_key, ids, packet_method);
    if (!protection) {
        ogs_error("MBSSF: the keys of the Distribution Session %s cannot be made", session_key.c_str());
        return nullptr;
    }
    m_sessions.insert(session_key);
    return securitydesc::model(m_settings->description, protection->domain, protection->keyGroup);
}

std::optional<mbssecuritycontext::KeyInfo> MbssfService::securityKeys(const std::string &session_key,
                                                                      const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, bool packet_method)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    /* Whether a Distribution Session is protected is the configuration's choice, as for the announcement of it. The MBSF is the MBS security function for the multicast
       sessions, and the MSK and the MTK of the user service are the ones that the MBSSF module makes.
       Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
    if (!m_settings || !m_settings->protectAll || !m_runtime) return std::nullopt;
    std::vector<std::string> ids;
    for (const auto &id : service_ids) if (id && !id->empty()) ids.push_back(*id);
    if (!m_runtime->protect(session_key, ids, packet_method)) {
        ogs_error("MBSSF: the keys of the Distribution Session %s cannot be made", session_key.c_str());
        return std::nullopt;
    }
    m_sessions.insert(session_key);
    const auto msk = m_runtime->currentMsk(session_key);
    if (!msk) return std::nullopt;
    return mbssecuritycontext::makeKeyInfo(*msk, m_runtime->currentMtk(session_key));
}

std::optional<std::string> MbssfService::mikeyMessage(const std::string &session_key)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_runtime || m_sessions.find(session_key) == m_sessions.end()) return std::nullopt;
    const auto message = m_runtime->mtkMessage(session_key);
    if (!message) return std::nullopt;
    return std::string(message->begin(), message->end());
}

std::optional<mbssecuritycontext::KeyInfo> MbssfService::currentSecurityKeys(const std::string &session_key) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_runtime || m_sessions.find(session_key) == m_sessions.end()) return std::nullopt;
    const auto msk = m_runtime->currentMsk(session_key);
    if (!msk) return std::nullopt;
    return mbssecuritycontext::makeKeyInfo(*msk, m_runtime->currentMtk(session_key));
}

std::optional<std::chrono::system_clock::time_point> MbssfService::nextKeyChange(const std::string &session_key) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_settings || !m_runtime || m_sessions.find(session_key) == m_sessions.end()) return std::nullopt;
    const auto msk = m_runtime->currentMsk(session_key);
    if (!msk) return std::nullopt;
    return mbssecuritycontext::nextChange(*msk, m_runtime->currentMtk(session_key), m_settings->runtime.keyPolicy);
}

std::chrono::milliseconds MbssfService::keyTickInterval() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_settings ? m_settings->runtime.tickInterval : std::chrono::milliseconds(1000);
}

void MbssfService::announce(const std::string &session_key, const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, DistributionSessionDesc *desc)
{
    if (!desc) return;
    const auto &method = desc->distributionMethod();
    if (auto security = securityDescription(session_key, service_ids, method && method->getValue() == reftools::mbsf::DistributionMethod::VAL_PACKET)) {
        desc->distributionSessionDescription()->setSecurityDescription(security);
    }
}

void MbssfService::release(const std::string &session_key)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_runtime || m_sessions.erase(session_key) == 0) return;
    m_runtime->release(session_key);
}

MBSF_NAMESPACE_STOP
