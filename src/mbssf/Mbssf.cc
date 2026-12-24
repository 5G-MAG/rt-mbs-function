/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the MBS Security Function, key request and key distribution
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Mbssf.hh"

#include <algorithm>
#include <cctype>
#include <format>

#include "KeyManagementXml.hh"

MBSSF_NAMESPACE_START

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

/** Whether the User-Agent field value has the product token \p token (the name before the slash of a product, compared without regard to case), leaving out
 *  the comments (RFC 9110 clause 10.1.5). */
bool hasProductToken(const std::string &user_agent, const std::string &token)
{
    int depth = 0;
    std::string word;
    auto matches = [&]() {
        const std::string name = lower(word.substr(0, word.find('/')));
        word.clear();
        return name == token;
    };
    for (char c : user_agent) {
        if (depth > 0) {
            if (c == '(') depth++;
            else if (c == ')') depth--;
            continue;
        }
        if (c == '(') {
            if (!word.empty() && matches()) return true;
            depth = 1;
        } else if (c == ' ' || c == '\t') {
            if (!word.empty() && matches()) return true;
        } else {
            word += c;
        }
    }
    return !word.empty() && matches();
}

/** The value of the query parameter \p name, or nothing. */
std::optional<std::string> queryParameter(const std::string &query, const std::string &name)
{
    std::size_t pos = 0;
    while (pos <= query.size()) {
        const auto amp = query.find('&', pos);
        const std::string item = query.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
        const auto eq = item.find('=');
        std::string key = eq == std::string::npos ? item : item.substr(0, eq);
        std::string value = eq == std::string::npos ? std::string() : item.substr(eq + 1);
        auto trim = [](std::string &s) {
            while (!s.empty() && s.front() == ' ') s.erase(s.begin());
            while (!s.empty() && s.back() == ' ') s.pop_back();
        };
        trim(key);
        trim(value);   // the examples of TS 33.246 Annex G have a space after the equals sign
        if (key == name) return value;
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return std::nullopt;
}

std::string mediaType(const std::string &content_type)
{
    std::string t = content_type.substr(0, content_type.find(';'));
    while (!t.empty() && t.back() == ' ') t.pop_back();
    while (!t.empty() && t.front() == ' ') t.erase(t.begin());
    return lower(t);
}

/** Whether an If-None-Match field value lists the entity-tag, or is "*" (RFC 9110 clause 13.1.2, compared on the opaque tags). */
bool entityTagListed(const std::string &field, const std::string &etag)
{
    auto opaque = [](std::string t) {
        if (t.rfind("W/", 0) == 0) t.erase(0, 2);
        return t;
    };
    std::size_t pos = 0;
    while (pos <= field.size()) {
        const auto comma = field.find(',', pos);
        std::string item = field.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.erase(item.begin());
        while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.pop_back();
        if (item == "*") return true;
        if (!item.empty() && opaque(item) == etag) return true;
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return false;
}

std::string httpDate(TimePoint when)
{
    return std::format("{:%a, %d %b %Y %H:%M:%S GMT}", std::chrono::floor<std::chrono::seconds>(when));
}

}  // namespace

std::string HttpResponse::header(const std::string &name) const
{
    for (const auto &[n, v] : headers) {
        if (lower(n) == lower(name)) return v;
    }
    return std::string();
}

bool LocalAuthorizer::hasConfigurationFor(const std::string &user_id) const
{
    if (m_all) return true;
    return (!user_id.empty() && m_rules.count(user_id) > 0) || m_rules.count("*") > 0;
}

bool LocalAuthorizer::mayRegister(const std::string &user_id, const std::string &service_id)
{
    if (m_all) return true;
    for (const std::string &who : {user_id, std::string("*")}) {
        if (who.empty()) continue;
        const auto it = m_rules.find(who);
        if (it != m_rules.end() && (it->second.count(service_id) || it->second.count("*"))) return true;
    }
    return false;
}

Mbssf::Mbssf(MbssfConfig config, CredentialProvider &credentials, Authorizer &authorizer, KeyDistributor &distributor)
    : m_config(std::move(config)), m_credentials(credentials), m_authorizer(authorizer), m_distributor(distributor),
      m_digest(m_config.realmPrefix, m_config.nafFqdn, m_config.digestAlgorithms, m_config.nonceLifetime)
{
}

void Mbssf::log(int level, const std::string &message) const
{
    if (m_config.log) m_config.log(level, message);
}

void Mbssf::protectSession(const std::string &session_id, const KeyDomainId &domain, const KeyPolicy &policy, TimePoint now)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_keys.create(session_id, domain, policy, now);
}

bool Mbssf::unprotectSession(const std::string &session_id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_services.begin(); it != m_services.end();) {
        if (it->second.sessionId == session_id) {
            for (auto &[key, ue] : m_ues) ue.services.erase(it->first);
            it = m_services.erase(it);
        } else {
            ++it;
        }
    }
    return m_keys.erase(session_id);
}

bool Mbssf::addService(const ProtectedService &service)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (service.serviceId.empty() || !m_keys.find(service.sessionId) || m_services.count(service.serviceId)) return false;
    m_services[service.serviceId] = service;
    return true;
}

bool Mbssf::removeService(const std::string &service_id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto &[key, ue] : m_ues) ue.services.erase(service_id);
    return m_services.erase(service_id) > 0;
}

void Mbssf::setUnavailable(std::optional<std::chrono::seconds> retry_after)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_retryAfter = retry_after;
}

std::size_t Mbssf::registrationCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_ues.size();
}

std::set<std::string> Mbssf::registeredServices(const std::string &user_key) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = m_ues.find(user_key);
    return it == m_ues.end() ? std::set<std::string>() : it->second.services;
}

std::optional<Msk> Mbssf::currentMsk(const std::string &session_id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const KeyContext *ctx = m_keys.find(session_id);
    if (!ctx) return std::nullopt;
    return ctx->currentMsk();
}

std::optional<Mtk> Mbssf::currentMtk(const std::string &session_id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const KeyContext *ctx = m_keys.find(session_id);
    if (!ctx) return std::nullopt;
    return ctx->currentMtk();
}

std::vector<Delivery> Mbssf::updatesOfSession(const std::string &session_id, const Msk &msk) const
{
    std::vector<Delivery> out;
    for (const auto &[key, ue] : m_ues) {
        for (const ProtectedService *service : servicesOfSession(session_id)) {
            if (!ue.services.count(service->serviceId)) continue;
            out.push_back(makeDelivery(ue, *service, msk, Delivery::Reason::Update, false));
            break;
        }
    }
    return out;
}

std::vector<Delivery> Mbssf::rotateMsk(const std::string &session_id, TimePoint now)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    KeyContext *ctx = m_keys.find(session_id);
    if (!ctx) return {};
    return updatesOfSession(session_id, ctx->rotateMsk(now));
}

Mbssf::DueRotation Mbssf::rotateDue(TimePoint now)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    DueRotation result;
    /* A key that has reached the end of its lifetime is replaced, and a new MSK is delivered to the UEs that are registered for the session.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.3.1. */
    m_keys.forEach([&](KeyContext &ctx) {
        bool msk_changed = false;
        if (ctx.mskDue(now)) {
            ctx.rotateMsk(now);
            msk_changed = true;
        } else if (ctx.mtkDue(now)) {
            msk_changed = ctx.rotateMtk(now);
        } else {
            return;
        }
        result.sessions.push_back({ctx.sessionId(), msk_changed});
        if (msk_changed) {
            auto updates = updatesOfSession(ctx.sessionId(), ctx.currentMsk());
            result.deliveries.insert(result.deliveries.end(), updates.begin(), updates.end());
        }
    });
    return result;
}

std::vector<Delivery> Mbssf::rotateMtk(const std::string &session_id, TimePoint now)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    KeyContext *ctx = m_keys.find(session_id);
    if (!ctx) return {};
    if (!ctx->rotateMtk(now)) return {};
    return updatesOfSession(session_id, ctx->currentMsk());
}

void Mbssf::deliver(const std::vector<Delivery> &deliveries)
{
    for (const Delivery &d : deliveries) m_distributor.deliver(d);
}

HttpResponse Mbssf::plain(int status) const
{
    HttpResponse r;
    r.status = status;
    r.set("Server", m_config.serverHeader);
    return r;
}

HttpResponse Mbssf::challenge(TimePoint now, bool stale, bool akma)
{
    HttpResponse r = plain(401);
    for (const std::string &c : m_digest.challenges(now, stale, akma && m_akma ? m_akmaRealm : 0)) r.set("WWW-Authenticate", c);
    return r;
}

void Mbssf::setAkmaCredentials(CredentialProvider *credentials)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (credentials && !m_akma) m_akmaRealm = m_digest.addRealmPrefix(m_config.akmaRealmPrefix);
    m_akma = credentials;
}

std::vector<const ProtectedService *> Mbssf::servicesOfSession(const std::string &session_id) const
{
    std::vector<const ProtectedService *> out;
    for (const auto &[id, service] : m_services) {
        if (service.sessionId == session_id) out.push_back(&service);
    }
    return out;
}

Delivery Mbssf::makeDelivery(const UeRecord &ue, const ProtectedService &service, const Msk &msk, Delivery::Reason reason, bool with_policy) const
{
    Delivery d;
    d.reason = reason;
    d.ueKey = ue.key;
    d.peerAddress = ue.peerAddress;
    d.muk = ue.muk;
    MskMessage &m = d.message;
    m.domain = msk.domain;
    m.mskId = msk.id;
    m.rand = msk.rand;
    m.idInitiator = m_config.nafFqdn;
    m.idResponder = ue.identity;
    m.msk = msk.key;
    m.seqLower = msk.seqLower;
    m.seqUpper = msk.seqUpper;
    if (service.streaming) {
        m.streaming = service.srtp;
        /* The SP payload is always sent when the delivery follows a registration or an MSK request by the UE, and is optional otherwise.
           Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.1. */
        if (with_policy) m.policy = service.policy.value_or(SrtpPolicy::streamingDefault());
    }
    if (reason == Delivery::Reason::Invalidation) {
        m.seqLower = 1;
        m.seqUpper = 0;
    }
    return d;
}

HttpResult Mbssf::handle(const HttpRequest &request, TimePoint now)
{
    HttpResult result;
    auto finish = [&](HttpResponse response) {
        result.response = std::move(response);
        return result;
    };

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_retryAfter) {
            HttpResponse r = plain(503);
            r.set("Retry-After", std::to_string(m_retryAfter->count()));
            return finish(r);
        }
    }

    /* The resource, and the version of HTTP and the method that Annex G of TS 33.246 gives it. */
    const auto qmark = request.target.find('?');
    const std::string path = request.target.substr(0, qmark);
    const std::string query = qmark == std::string::npos ? std::string() : request.target.substr(qmark + 1);
    if (path != m_config.basePath + "/keymanagement") return finish(plain(404));
    if (request.version != "HTTP/1.1") return finish(plain(505));
    if (request.method != "POST") {
        HttpResponse r = plain(405);
        r.set("Allow", "POST");
        return finish(r);
    }

    enum class Kind { Register, Deregister, MskRequest } kind;
    const auto type = queryParameter(query, "requesttype");
    if (!type || type->empty()) return finish(plain(400));
    if (*type == "register") kind = Kind::Register;
    else if (*type == "deregister") kind = Kind::Deregister;
    else if (*type == "msk-request") kind = Kind::MskRequest;
    else return finish(plain(501));

    /* The UE is authenticated with HTTP Digest, the B-TID as the username and the MRK as the password. The key comes from the BSF (or the AAnF),
       which may be slow, so no lock is held while it is asked for.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.2.1.3. */
    const auto fields = digest::parseAuthorization(request.header("authorization"));
    /* A UE that says it supports AKMA gets the realm of AKMA, which the AF selects over the other methods; the realm of the credentials then says where the key is
       asked for.
       Basis: 3GPP TS 33.535 V19.0.0, clause B.1.2.2. */
    bool wants_akma = false, akma_realm = false;
    CredentialProvider *provider = &m_credentials;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_akma) {
            wants_akma = hasProductToken(request.header("user-agent"), "3gpp-akma");
            if (fields) {
                const auto index = m_digest.realmIndex(*fields);
                akma_realm = index && *index == m_akmaRealm;
            }
            if (akma_realm) provider = m_akma;
        }
    }
    if (!fields || !digest::Server::username(*fields)) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return finish(challenge(now, false, wants_akma));
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_digest.realmIndex(*fields)) return finish(challenge(now, false, wants_akma));
    }
    const std::string username = *digest::Server::username(*fields);
    const CredentialLookup found = provider->find(username);
    if (found.status == CredentialLookup::Status::Unavailable) {
        log(1, "The BSF or the AAnF could not be asked for the key of a UE");
        return finish(plain(504));
    }
    if (found.status == CredentialLookup::Status::Forbidden) {
        /* The keys of a 2G GBA run are not accepted when the SecurityDescription does not permit them.
           Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.10. */
        log(2, "The key of a UE may not be used for this service");
        return finish(plain(403));
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (found.status == CredentialLookup::Status::Unknown) return finish(challenge(now, false, akma_realm));
    const std::string password = crypto::base64Encode(found.credentials.mrk);
    const digest::Verdict verdict = m_digest.verify(*fields, request.method, request.target, request.body, password, now);
    if (verdict.outcome == digest::Verdict::Stale) return finish(challenge(now, true, akma_realm));
    if (verdict.outcome != digest::Verdict::Accepted) {
        log(2, "A request failed the authentication: " + verdict.why);
        return finish(challenge(now, false, akma_realm));
    }

    const char *expected_type = kind == Kind::Register ? keyxml::kRegisterType : kind == Kind::Deregister ? keyxml::kDeregisterType : keyxml::kMskRequestType;
    if (mediaType(request.header("content-type")) != expected_type) return finish(plain(400));

    const std::string user_key = found.credentials.userId.empty() ? username : found.credentials.userId;
    std::string body;
    std::vector<Delivery> deliveries;

    /* The record of the UE as it will be once the request has been applied; the key is the user when the BSF or the AAnF gave one. */
    UeRecord ue;
    {
        const auto existing = m_ues.find(user_key);
        if (existing != m_ues.end()) ue = existing->second;
    }
    ue.key = user_key;
    ue.identity = username;
    ue.muk = found.credentials.muk;
    ue.userId = found.credentials.userId;
    ue.peerAddress = request.peerAddress;

    std::string why;
    if (kind == Kind::Register || kind == Kind::Deregister) {
        const auto ids = keyxml::parseServiceIds(request.body, kind == Kind::Deregister, &why);
        if (!ids) {
            log(2, "A request that is not understood: " + why);
            return finish(plain(400));
        }
        std::vector<std::pair<std::string, keyxml::Status>> statuses;
        std::set<std::string> accepted_sessions, removed_sessions;
        for (const std::string &id : *ids) {
            const auto service = m_services.find(id);
            if (service == m_services.end()) {
                /* A user service that this MBSSF does not protect is one the UE may not register to. */
                statuses.push_back({id, {403}});
                continue;
            }
            if (kind == Kind::Register) {
                /* The UE is authorized by local configuration, or else by the UDM, before it is registered.
                   Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
                if (!m_authorizer.mayRegister(ue.userId.empty() ? ue.identity : ue.userId, id)) {
                    statuses.push_back({id, {403}});
                    continue;
                }
                ue.services.insert(id);
                accepted_sessions.insert(service->second.sessionId);
            } else {
                if (ue.services.erase(id)) removed_sessions.insert(service->second.sessionId);
            }
            statuses.push_back({id, {200}});
        }
        body = keyxml::buildRegistrationResponse(statuses);

        if (kind == Kind::Register) {
            for (const std::string &session : accepted_sessions) {
                const KeyContext *ctx = m_keys.find(session);
                if (!ctx) continue;
                for (const ProtectedService *service : servicesOfSession(session)) {
                    if (!ue.services.count(service->serviceId)) continue;
                    deliveries.push_back(makeDelivery(ue, *service, ctx->currentMsk(), Delivery::Reason::Registration, true));
                    break;
                }
            }
        } else {
            /* The MSKs that no other service of the UE uses are made invalid at the UE.
               Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.1B. */
            for (const std::string &session : removed_sessions) {
                bool still_used = false;
                for (const std::string &other : ue.services) {
                    const auto it = m_services.find(other);
                    if (it != m_services.end() && it->second.sessionId == session) still_used = true;
                }
                const KeyContext *ctx = m_keys.find(session);
                if (still_used || !ctx) continue;
                for (const auto &[id, service] : m_services) {
                    if (service.sessionId != session) continue;
                    deliveries.push_back(makeDelivery(ue, service, ctx->currentMsk(), Delivery::Reason::Invalidation, false));
                    break;
                }
            }
        }
    } else {
        const auto refs = keyxml::parseMskRequest(request.body, &why);
        if (!refs) {
            log(2, "A request that is not understood: " + why);
            return finish(plain(400));
        }
        std::vector<std::pair<keyxml::MskReference, keyxml::Status>> statuses;
        for (const keyxml::MskReference &ref : *refs) {
            KeyContext *ctx = m_keys.findByMsk(ref.domain, ref.id.keyGroup);
            const ProtectedService *service = nullptr;
            if (ctx) {
                /* The UE has to be registered to a service that uses the MSK.
                   Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.2.1. */
                for (const ProtectedService *candidate : servicesOfSession(ctx->sessionId())) {
                    if (ue.services.count(candidate->serviceId)) { service = candidate; break; }
                }
            }
            if (!ctx || !service) {
                statuses.push_back({ref, {403}});
                continue;
            }
            const Msk *msk = ctx->findMsk(ref.id);
            if (!msk) {
                statuses.push_back({ref, {404}});
                continue;
            }
            statuses.push_back({ref, {200}});
            deliveries.push_back(makeDelivery(ue, *service, *msk, Delivery::Reason::MskRequest, true));
        }
        body = keyxml::buildMskResponse(statuses);
    }

    /* The response. A response with a body has a strong entity tag and a modification time, and a request that offers the entity tag of this
       response in If-None-Match is not carried out, which RFC 9110 clause 13.1.2 makes a failed precondition for a method that is not safe.
       If-Modified-Since is for GET and HEAD alone (clause 13.1.3), and this resource takes POST only.
       Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.1.6. */
    HttpResponse response = plain(200);
    const std::string content_type = kind == Kind::MskRequest ? keyxml::kMskResponseType : keyxml::kRegisterResponseType;
    const std::string etag = "\"" + crypto::toHex(crypto::sha256(crypto::view(body))).substr(0, 32) + "\"";
    const std::string if_none_match = request.header("if-none-match");
    if (!if_none_match.empty() && entityTagListed(if_none_match, etag)) {
        HttpResponse failed = plain(412);
        return finish(failed);
    }
    response.set("Content-Type", content_type);
    response.set("ETag", etag);
    response.set("Last-Modified", httpDate(now));
    response.set("Cache-Control", "no-store");
    response.set("Authentication-Info", m_digest.authenticationInfo(*fields, body, password));
    response.body = body;

    /* The registration of the UE is kept once the request is carried out. A UE that deregistered from all its services has none. */
    if (ue.services.empty()) m_ues.erase(user_key);
    else m_ues[user_key] = ue;
    result.deliveries = std::move(deliveries);
    return finish(response);
}

MBSSF_NAMESPACE_STOP
