#ifndef _MBSSF_MBSSF_HH_
#define _MBSSF_MBSSF_HH_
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

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "common.hh"
#include "Crypto.hh"
#include "Digest.hh"
#include "KeyStore.hh"
#include "Mikey.hh"

MBSSF_NAMESPACE_START

using mikey::MskMessage;
using mikey::SrtpPolicy;
using mikey::SrtpSession;

/** An HTTP request as the transport hands it to the MBSSF. The names of the header fields are in lower case. */
struct HttpRequest {
    std::string method;
    std::string target;                              //!< the request target as received: the path and the query
    std::string version = "HTTP/1.1";
    std::string peerAddress;                         //!< the IP address that the request came from
    std::map<std::string, std::string> headers;
    std::string body;

    std::string header(const std::string &lower_name) const
    {
        const auto it = headers.find(lower_name);
        return it == headers.end() ? std::string() : it->second;
    }
};

struct HttpResponse {
    int status = 500;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;

    void set(const std::string &name, const std::string &value) { headers.push_back({name, value}); }
    std::string header(const std::string &name) const;   //!< the first field of this name, compared without regard to case
};

/** What the key distribution function is asked to deliver to a UE. */
struct Delivery {
    enum class Reason {
        Registration,      //!< the UE has registered for a service (TS 33.246 clause 6.3.2.1A)
        MskRequest,        //!< the UE has asked for the MSK (clause 6.3.2.2.1)
        Update,            //!< a new MSK, or new Key Validity data, for the UEs that are registered (clause 6.3.2.3.1)
        SolicitedPull,     //!< the BM-SC asks the UE to request the current MSK (clause 6.3.2.2.4)
        Invalidation       //!< the UE has deregistered: its MSK is made invalid (clause 6.3.2.1B)
    };

    Reason reason = Reason::Update;
    std::string ueKey;                               //!< the key of the registration of the UE
    std::string peerAddress;                         //!< where the UE was seen when it registered
    Bytes muk;                                       //!< the MUK that protects the message
    MskMessage message;                              //!< the content, without the CSB ID and the counter: the distribution gives those
};

class KeyDistributor {
public:
    virtual ~KeyDistributor() = default;
    virtual void deliver(const Delivery &delivery) = 0;
};

/** What the BSF (GBA) or the AAnF (AKMA) tells the MBSSF about the key of a UE: the MRK for the Digest password, the MUK for MIKEY, and the
 *  identity of the user for the authorization. */
struct UeCredentials {
    Bytes mrk;
    Bytes muk;
    std::string userId;                              //!< IMPI (GBA) or GPSI (AKMA), empty when the BSF or the AAnF gave none
};

struct CredentialLookup {
    enum class Status { Found, Unknown, Unavailable, Forbidden } status = Status::Unknown;   //!< Forbidden: the keys exist but may not be used for this service (a 2G GBA key)
    UeCredentials credentials;
};

class CredentialProvider {
public:
    virtual ~CredentialProvider() = default;
    /** The credentials of the B-TID (or A-KID) \p username. Unavailable when the BSF or the AAnF could not be asked, Forbidden when the keys may not be used.
     *  May be called by several threads at once. */
    virtual CredentialLookup find(const std::string &username) = 0;
};

class Authorizer {
public:
    virtual ~Authorizer() = default;
    /** Whether the user may register to the user service, and receive its keys. */
    virtual bool mayRegister(const std::string &user_id, const std::string &service_id) = 0;
};

/** An authorization by local configuration: the services of each user, the user "*" standing for all. */
class LocalAuthorizer : public Authorizer {
public:
    void allow(const std::string &user_id, const std::string &service_id) { m_rules[user_id].insert(service_id); }
    void allowAll() { m_all = true; }
    bool mayRegister(const std::string &user_id, const std::string &service_id) override;
    /** Whether the local configuration has a rule for the user (or for all users, "*"): then it decides, and the UDM is not asked.
     *  Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
    bool hasConfigurationFor(const std::string &user_id) const;

private:
    std::map<std::string, std::set<std::string>> m_rules;
    bool m_all = false;
};

/** An MBS user service that is protected: its identifier in the User Service Description, and the keys that protect it. */
struct ProtectedService {
    std::string serviceId;                           //!< the serviceID of the registration requests
    std::string sessionId;                           //!< the keys of this session, see Mbssf::protectSession()
    bool streaming = false;                          //!< streaming (SRTP) or download (the MTK for the protection of the objects)
    SrtpSession srtp;                                //!< the crypto session of a streaming service
    std::optional<SrtpPolicy> policy;                //!< the SRTP policy that a streaming service sends with the MSK
};

struct MbssfConfig {
    std::string nafFqdn;                             //!< the FQDN of the key management server: the realm, and the IDi of the MIKEY messages
    std::string realmPrefix = "3GPP-bootstrapping";
    std::string akmaRealmPrefix = "3GPP-bootstrapping-akma";   //!< the realm of a UE that authenticates with AKMA, see setAkmaCredentials()
    std::string basePath;                            //!< the key management resource is at basePath + "/keymanagement"
    std::string serverHeader = "MBSSF";              //!< the value of the Server header field of the responses
    std::vector<digest::Algorithm> digestAlgorithms = {digest::Algorithm::SHA256, digest::Algorithm::MD5};
    std::chrono::seconds nonceLifetime{300};
    std::function<void(int level, const std::string &message)> log;   //!< 0 error, 1 warning, 2 info, 3 debug
};

/** The result of a request: the response, and the deliveries that follow it (to be run by deliver() once the response has been sent). */
struct HttpResult {
    HttpResponse response;
    std::vector<Delivery> deliveries;
};

/** The MBS Security Function: the key request function and the key distribution function of the BM-SC (TS 33.246 clause 4.4), for the MBS user
 *  services that this MBSSF protects. All the methods may be called from several threads. */
class Mbssf {
public:
    Mbssf(MbssfConfig config, CredentialProvider &credentials, Authorizer &authorizer, KeyDistributor &distributor);

    const MbssfConfig &config() const { return m_config; }

    /** Offer AKMA too: a UE whose User-Agent has the product token 3gpp-akma is challenged with the realm of AKMA, and the credentials of a request that is
     *  answered in that realm come from \p credentials (the AAnF) and not from the BSF. Before the first request; \p credentials outlives this object. */
    void setAkmaCredentials(CredentialProvider *credentials);

    /** Create the keys of an MBS session (an MSK and an MTK), see KeyStore::create(). */
    void protectSession(const std::string &session_id, const KeyDomainId &domain, const KeyPolicy &policy, TimePoint now);
    /** Forget the keys of the session and the services that use them. */
    bool unprotectSession(const std::string &session_id);
    /** Make a user service one that registers and gets keys; false when its session has no keys, or the service identifier is in use. */
    bool addService(const ProtectedService &service);
    bool removeService(const std::string &service_id);

    /** Answer one request of the MBS-10 reference point (TS 33.246 Annex G). */
    HttpResult handle(const HttpRequest &request, TimePoint now);

    /** Hand the deliveries of a result to the key distribution function. */
    void deliver(const std::vector<Delivery> &deliveries);

    /** All requests are answered 503 with this Retry-After, until it is cleared with nothing. */
    void setUnavailable(std::optional<std::chrono::seconds> retry_after);

    /** The current MSK and MTK of a session, copied; nothing for a session that has no keys. */
    std::optional<Msk> currentMsk(const std::string &session_id) const;
    std::optional<Mtk> currentMtk(const std::string &session_id) const;

    /** Take a new MSK into use for the session, and so a new MTK under it. The result is the deliveries of the new MSK to the UEs that are
     *  registered to a service of the session (TS 33.246 clause 6.3.2.3.1); run them with deliver(). */
    std::vector<Delivery> rotateMsk(const std::string &session_id, TimePoint now);

    /** Take a new MTK into use. When the MTK IDs of the MSK are used up the MSK is rotated, and the result is as for rotateMsk(). */
    std::vector<Delivery> rotateMtk(const std::string &session_id, TimePoint now);

    /** The keys that are due at \p now are rotated: an MTK whose lifetime has ended, an MSK whose lifetime has ended (and with it the MTK). Run the deliveries of
     *  the result with deliver(); \p sessions are the sessions whose MTK changed, and whether the MSK changed with it. */
    struct DueRotation {
        std::vector<Delivery> deliveries;
        std::vector<std::pair<std::string, bool>> sessions;
    };
    DueRotation rotateDue(TimePoint now);

    /** The number of UEs that are registered, and the services of a registration (for the tests and the statistics). */
    std::size_t registrationCount() const;
    std::set<std::string> registeredServices(const std::string &user_key) const;

private:
    struct UeRecord {
        std::string key;
        std::string identity;                        //!< the B-TID or the A-KID: IDr of the MIKEY messages
        Bytes muk;
        std::string userId;
        std::string peerAddress;
        std::set<std::string> services;
    };

    HttpResponse challenge(TimePoint now, bool stale, bool akma = false);
    HttpResponse plain(int status) const;
    void log(int level, const std::string &message) const;
    Delivery makeDelivery(const UeRecord &ue, const ProtectedService &service, const Msk &msk, Delivery::Reason reason, bool with_policy) const;
    std::vector<Delivery> updatesOfSession(const std::string &session_id, const Msk &msk) const;
    std::vector<const ProtectedService *> servicesOfSession(const std::string &session_id) const;

    MbssfConfig m_config;
    CredentialProvider &m_credentials;
    Authorizer &m_authorizer;
    KeyDistributor &m_distributor;

    mutable std::mutex m_mutex;
    KeyStore m_keys;
    std::map<std::string, ProtectedService> m_services;
    std::map<std::string, UeRecord> m_ues;
    digest::Server m_digest;
    CredentialProvider *m_akma = nullptr;
    std::size_t m_akmaRealm = 0;                     //!< the index of the realm of AKMA in m_digest, when m_akma is set
    std::optional<std::chrono::seconds> m_retryAfter;
};

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_MBSSF_HH_ */
