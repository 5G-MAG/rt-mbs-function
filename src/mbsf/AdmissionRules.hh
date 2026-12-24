#ifndef _MBS_F_ADMISSION_RULES_HH_
#define _MBS_F_ADMISSION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the limits that turn requests of the Nmbsf APIs away, and the checks of a request that are of the HTTP layer
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/ProblemCause.hh"

MBSF_NAMESPACE_START

/** Overload control of the Nmbsf_MBSUserService and the Nmbsf_MBSUserDataIngestSession APIs, and two checks of a request that belong to the HTTP layer,
 * pure functions and one class on the values given.
 *
 * The specifications leave the choice of when an NF is overloaded to the NF, so none of the limits is set unless the configuration (mbsf.overloadControl) sets it,
 * and a deployment that sets none behaves as before. A request that arrives over the number of requests of a second that a limit gives is answered with 429, and a
 * request that would create a resource when as many are held as a limit gives is answered with 503; each with the cause of the level of the limit, the NF
 * instance or the NF service instance, and with a Retry-After header field when mbsf.overloadControl.retryAfter is set.
 *
 * The keys of mbsf.overloadControl, each a whole number of one or more and each unset by default:
 *  - maxRequestRate: the requests of a second to the two services together, over which the answer is 429 NF_CONGESTION_RISK;
 *  - maxServiceRequestRate: the requests of a second to each of the two services, over which the answer is 429 NF_SERVICE_CONGESTION_RISK;
 *  - maxResources: the MBS User Services, Ingest Sessions and Status Subscriptions held together, at which a POST that creates one is answered with 503 NF_CONGESTION;
 *  - maxUserServices, maxIngestSessions, maxStatusSubscriptions: the number held of the kind, at which a POST that creates one is answered with 503 NF_SERVICE_CONGESTION;
 *  - retryAfter: the seconds of the Retry-After header field.
 * A request with a query parameter, which the two APIs do not support, is rejected with 400 INVALID_QUERY_PARAM when its method is not safe (POST, PUT, PATCH, DELETE),
 * and for a safe method (GET and the like) mbsf.unsupportedQueryParameters says whether it is ignored (the default) or rejected, as the specification lets the producer
 * choose.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.9.
 */
namespace admission {

/** The services of the MBSF that the limits are applied to. */
enum class Service {
    USER_SERVICES,     ///< Nmbsf_MBSUserService
    USER_DATA_INGEST   ///< Nmbsf_MBSUserDataIngestSession (the Ingest Sessions and the Status Subscriptions)
};

/** What a request creates. */
enum class Creation {
    NONE,
    USER_SERVICE,
    INGEST_SESSION,
    STATUS_SUBSCRIPTION
};

/** The causes that an overload gives rise to, table 5.2.7.2-1 of TS 29.500. */
enum class Cause {
    NF_CONGESTION_RISK,           ///< 429, the rate of the requests to the NF instance
    NF_SERVICE_CONGESTION_RISK,   ///< 429, the rate of the requests to the NF service instance
    NF_CONGESTION,                ///< 503, the resources held by the NF instance
    NF_SERVICE_CONGESTION         ///< 503, the resources of the kind that the NF service instance holds
};

/** The ProblemDetails cause, with the status code and the reason that go with it. */
inline const fiveg_mag_reftools::ProblemCause &problemCause(Cause cause)
{
    switch (cause) {
    case Cause::NF_CONGESTION_RISK: return fiveg_mag_reftools::ProblemCause::NF_CONGESTION_RISK;
    case Cause::NF_SERVICE_CONGESTION_RISK: return fiveg_mag_reftools::ProblemCause::NF_SERVICE_CONGESTION_RISK;
    case Cause::NF_CONGESTION: return fiveg_mag_reftools::ProblemCause::NF_CONGESTION;
    case Cause::NF_SERVICE_CONGESTION: return fiveg_mag_reftools::ProblemCause::NF_SERVICE_CONGESTION;
    }
    return fiveg_mag_reftools::ProblemCause::NF_CONGESTION;
}

/** What a request to one of the services creates: a POST to the collection of MBS User Services, of Ingest Sessions or of Status Subscriptions.
 *
 * \param service_name the service of the request URI ("nmbsf-mbs-us" or "nmbsf-mbs-ud-ingest").
 * \param method       the HTTP method.
 * \param resource0    the first component of the resource, empty when absent.
 * \param has_resource1 a second component follows, which names a resource of the collection.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 6.1.3.2.3.2 (and 6.2.3.2.3.2, 6.2.3.4.3.2). */
inline Creation creationOf(const std::string &service_name, const std::string &method, const std::string &resource0, bool has_resource1)
{
    if (method != "POST" || has_resource1) return Creation::NONE;
    if (service_name == "nmbsf-mbs-us" && resource0 == "mbs-user-services") return Creation::USER_SERVICE;
    if (service_name == "nmbsf-mbs-ud-ingest" && resource0 == "sessions") return Creation::INGEST_SESSION;
    if (service_name == "nmbsf-mbs-ud-ingest" && resource0 == "status-subscriptions") return Creation::STATUS_SUBSCRIPTION;
    return Creation::NONE;
}

/** The service of a request, nothing for a service that the limits are not applied to. */
inline std::optional<Service> serviceOf(const std::string &service_name)
{
    if (service_name == "nmbsf-mbs-us") return Service::USER_SERVICES;
    if (service_name == "nmbsf-mbs-ud-ingest") return Service::USER_DATA_INGEST;
    return std::nullopt;
}

/** A limit of the configuration: a whole number of one or more, written in decimal digits only. */
inline std::optional<unsigned> parseLimit(const std::string &value)
{
    if (value.empty() || value.size() > 9) return std::nullopt;
    unsigned long result = 0;
    for (const char ch : value) {
        if (ch < '0' || ch > '9') return std::nullopt;
        result = result * 10 + static_cast<unsigned long>(ch - '0');
    }
    if (result == 0) return std::nullopt;
    return static_cast<unsigned>(result);
}

/** The limits. */
struct Limits {
    std::optional<unsigned> requestRate;            ///< requests of a second to the two services together
    std::optional<unsigned> serviceRequestRate;     ///< requests of a second to each of the two services
    std::optional<std::size_t> resources;           ///< MBS User Services, Ingest Sessions and Status Subscriptions held together
    std::optional<std::size_t> userServices;        ///< MBS User Services held
    std::optional<std::size_t> ingestSessions;      ///< Ingest Sessions held
    std::optional<std::size_t> statusSubscriptions; ///< Status Subscriptions held
    std::optional<unsigned> retryAfter;             ///< seconds for the Retry-After header field of a rejection

    /** One of the limits on the number of resources is set. */
    bool hasCountLimit() const { return resources || userServices || ingestSessions || statusSubscriptions; }
};

/** The resources held. */
struct Counts {
    std::size_t userServices = 0;
    std::size_t ingestSessions = 0;
    std::size_t statusSubscriptions = 0;

    std::size_t total() const { return userServices + ingestSessions + statusSubscriptions; }
};

/** A request that is turned away. */
struct Rejection {
    Cause cause;
    std::optional<unsigned> retryAfter;   ///< seconds, for the Retry-After header field
};

/** The limits and the count of the requests of the current second. */
class Controller {
public:
    using clock = std::chrono::steady_clock;

    void configure(const Limits &limits)
    {
        m_limits = limits;
        m_windows[0] = Window();
        m_windows[1] = Window();
        m_windows[2] = Window();
    }
    const Limits &limits() const { return m_limits; }

    /** Whether a request with a query parameter is refused when its method is safe: the Nmbsf APIs define none, so every one is unsupported (mbsf.unsupportedQueryParameters).
     * A request with a method that is not safe is refused whatever this says, see rejectsQueryParameters(). */
    void rejectUnsupportedQueryParameters(bool reject) { m_rejectQueryParameters = reject; }
    bool rejectUnsupportedQueryParameters() const { return m_rejectQueryParameters; }

    /** Counts a request that arrives at @p now, to the NF and to its service.
     *
     * The requests are counted in windows of a second, each starting with the first request after the one before has ended, and a rejected request is counted too.
     *
     * @return the rejection when the request is over a limit of the window, the NF instance first.
     *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.4.2.3. */
    std::optional<Rejection> admitRequest(Service service, const clock::time_point &now)
    {
        const unsigned nf_count = count(m_windows[0], now);
        const unsigned service_count = count(m_windows[service == Service::USER_SERVICES ? 1 : 2], now);
        if (m_limits.requestRate && nf_count > *m_limits.requestRate) return Rejection{Cause::NF_CONGESTION_RISK, m_limits.retryAfter};
        if (m_limits.serviceRequestRate && service_count > *m_limits.serviceRequestRate) return Rejection{Cause::NF_SERVICE_CONGESTION_RISK, m_limits.retryAfter};
        return std::nullopt;
    }

    /** A request that creates a resource when as many are held as a limit gives, the NF instance first.
     *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.4.2.2. */
    std::optional<Rejection> admitCreation(Creation creation, const Counts &held) const
    {
        if (creation == Creation::NONE) return std::nullopt;
        if (m_limits.resources && held.total() >= *m_limits.resources) return Rejection{Cause::NF_CONGESTION, m_limits.retryAfter};
        const std::optional<std::size_t> &limit(creation == Creation::USER_SERVICE ? m_limits.userServices :
                                                creation == Creation::INGEST_SESSION ? m_limits.ingestSessions : m_limits.statusSubscriptions);
        const std::size_t count_held(creation == Creation::USER_SERVICE ? held.userServices :
                                     creation == Creation::INGEST_SESSION ? held.ingestSessions : held.statusSubscriptions);
        if (limit && count_held >= *limit) return Rejection{Cause::NF_SERVICE_CONGESTION, m_limits.retryAfter};
        return std::nullopt;
    }

private:
    struct Window {
        std::optional<clock::time_point> start;
        unsigned count = 0;
    };

    static unsigned count(Window &window, const clock::time_point &now)
    {
        if (!window.start || now - *window.start >= std::chrono::seconds(1) || now < *window.start) {
            window.start = now;
            window.count = 0;
        }
        return ++window.count;
    }

    Limits m_limits;
    bool m_rejectQueryParameters = false;
    Window m_windows[3];   ///< the NF, then the two services
};

/** The one controller of the MBSF. The configuration is read before the first request, and the requests are served by one thread. */
inline Controller &controller()
{
    static Controller instance;
    return instance;
}

/** The value of mbsf.unsupportedQueryParameters: "ignore", the default, or "reject". */
inline std::optional<bool> parseQueryParameterMode(const std::string &value)
{
    if (value == "ignore") return false;
    if (value == "reject") return true;
    return std::nullopt;
}

/** Whether the method is a safe one (RFC 9110 clause 9.2.1: GET, HEAD, OPTIONS and TRACE). */
inline bool safeMethod(const std::string &method)
{
    return method == "GET" || method == "HEAD" || method == "OPTIONS" || method == "TRACE";
}

/** Whether a request with an unsupported query parameter is rejected: always for a method that is not safe, and for a safe method as @p reject_for_safe_methods says,
 * the producer being free to ignore the parameter then.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.9. */
inline bool rejectsQueryParameters(const std::string &method, bool reject_for_safe_methods)
{
    return !safeMethod(method) || reject_for_safe_methods;
}

/** The supportedFeatures attribute of the ProblemDetails of the rejection: the features the service supports (a hexadecimal string, TS 29.571 SupportedFeatures), nothing
 * when it supports none ("if any").
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.9. */
inline std::optional<std::string> listedFeatures(const char *supported_features)
{
    if (!supported_features) return std::nullopt;
    const std::string features(supported_features);
    for (const char ch : features) {
        if (ch != '0') return features;
    }
    return std::nullopt;
}

/** The query parameters of a request that the API does not support, which are all of them: no table of URI query parameters of the Nmbsf_MBSUserService and the
 * Nmbsf_MBSUserDataIngestSession APIs has an entry.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 6.1.3.2.3.1. */
inline std::vector<std::string> unsupportedQueryParameters(const std::vector<std::string> &names)
{
    return names;
}

/** Whether the value of a Content-Length header field is not the number of octets of the content that the request carries. A request with no such header field
 * has no incorrect value of it, and a value that is not a whole number of decimal digits is incorrect.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.7.2. */
inline bool contentLengthIncorrect(const std::optional<std::string> &declared, std::size_t received)
{
    if (!declared) return false;
    std::string text;
    std::size_t first = 0, last = declared->size();
    while (first < last && ((*declared)[first] == ' ' || (*declared)[first] == '\t')) first++;
    while (last > first && ((*declared)[last - 1] == ' ' || (*declared)[last - 1] == '\t')) last--;
    text = declared->substr(first, last - first);
    if (text.empty() || text.size() > 18) return true;
    unsigned long long value = 0;
    for (const char ch : text) {
        if (ch < '0' || ch > '9') return true;
        value = value * 10 + static_cast<unsigned long long>(ch - '0');
    }
    return value != static_cast<unsigned long long>(received);
}

} /* namespace admission */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ADMISSION_RULES_HH_ */
