#ifndef _MBSSF_UDM_HH_
#define _MBSSF_UDM_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the authorization of a UE to a user service by the UDM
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
#include <memory>
#include <optional>
#include <string>

#include "common.hh"
#include "Mbssf.hh"

MBSSF_NAMESPACE_START

/** The answer to a GET. */
struct GetResult {
    bool transport = true;               //!< false when no response came (connection, TLS or timeout)
    long status = 0;
    std::string body;
    std::string error;
};

/** The GET of a JSON resource, so that the exchange with the UDM can be replaced in a test. */
class JsonGetter {
public:
    virtual ~JsonGetter() = default;
    virtual GetResult get(const std::string &url) = 0;
};

/** libcurl. A response of 307 or 308 is followed (TS 29.500 clause 6.10.9). */
class CurlGetter : public JsonGetter {
public:
    struct Options {
        std::chrono::seconds timeout{5};
        bool http2PriorKnowledge = false;    //!< HTTP/2 without an upgrade, as the service based interface of the 5GC is used over cleartext
        std::string caFile;                  //!< the certificates that are trusted for an https URL, libcurl's own when empty
    };
    explicit CurlGetter(Options options) : m_options(std::move(options)) {}
    CurlGetter() : CurlGetter(Options{}) {}
    GetResult get(const std::string &url) override;

private:
    Options m_options;
};

struct UdmConfig {
    std::string udmUrl;                              //!< the apiRoot of the UDM, such as https://udm.example.org:7777
};

/** The authorization of a UE to the MBS user services of the MBSSF: by the local configuration where it has a rule for the user, and otherwise by the UDM.
 *
 * The MBSSF authorizes the UE by local configuration if that is available, and if it is not it should send a verification request with the user id (the IMPI of GBA or the GPSI
 * of AKMA) and the identifiers of the user services to the UDM, to get the result. The request is the Nudm_SDM retrieval of the 5MBS subscription data of the user
 * (TS 29.503 clause 5.2.2.2.23), the one operation of the UDM that gives the MBS subscription data of a UE, which TS 23.247 names for the SMF. The user id is the
 * {supi} of the resource, and the result is read from mbsAllowed.
 *
 * Assumption, as the specifications are silent: TS 33.501 clause W.4.1.3 has the identifiers of the MBS user services in the MBS subscription data of the UE in the UDM, and
 * TS 29.503 MbsSubscriptionData has no attribute for them (mbsAllowed, mbsSessionIdList of MBS Session IDs, ueMbsAssistanceInfo), nor does the GET have a place to give them.
 * The MBSSF therefore takes mbsAllowed set to true as the authorization of the UE to the MBS user services, for every identifier, and an absent mbsAllowed (its default is
 * false), a UE that the UDM does not know, an answer that is none, or no answer as the refusal.
 */
class UdmAuthorizer : public Authorizer {
public:
    UdmAuthorizer(LocalAuthorizer &local, UdmConfig config, std::unique_ptr<JsonGetter> getter);

    bool mayRegister(const std::string &user_id, const std::string &service_id) override;

    /** The URL of the 5MBS subscription data of @p user_id: {apiRoot}/nudm-sdm/v2/{supi}/mbs-data, with the user id percent-encoded as a path segment. */
    static std::string subscriptionDataUrl(const UdmConfig &config, const std::string &user_id);
    /** What the UDM answered to the GET of the 5MBS subscription data: true when the UE is authorized (200 and mbsAllowed true), false when it is not or the answer is none. */
    static bool readMbsAllowed(const GetResult &result, std::string *why = nullptr);

    /** The number of requests made to the UDM, for the tests and the statistics. */
    std::size_t udmRequests() const { return m_requests; }

    std::function<void(int, const std::string &)> logger;

private:
    LocalAuthorizer &m_local;
    UdmConfig m_config;
    std::unique_ptr<JsonGetter> m_getter;
    std::size_t m_requests = 0;
};

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_UDM_HH_ */
