#ifndef _MBS_F_AVAILABILITY_RULES_HH_
#define _MBS_F_AVAILABILITY_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the NF and the NF services that are not available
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

#include <cctype>
#include <optional>
#include <set>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The two causes of TS 29.500 table 5.2.7.2-1 that tell a consumer that the NF, or one of its services, is not available, so that it can select another. The specifications
 * do not say when an NF that still answers is unavailable; the MBSF takes it from the operator: mbsf.unavailable names "nf" for the whole NF, or the names of the services that are
 * out of service (nmbsf-mbs-us, nmbsf-mbs-ud-ingest). Pure functions on the values given.
 */
namespace availability {

inline const char *const CAUSE_NF_FAILOVER = "NF_FAILOVER";
inline const char *const CAUSE_NF_SERVICE_FAILOVER = "NF_SERVICE_FAILOVER";

/** The services of the MBSF that the operator may name. */
inline const char *const SERVICES[] = {"nmbsf-mbs-us", "nmbsf-mbs-ud-ingest"};

struct Settings {
    bool nfUnavailable = false;                   /**< the whole NF is out of service */
    std::set<std::string> unavailableServices;    /**< the services that are out of service */
};

/** The settings of the value of mbsf.unavailable, a list of "nf" and service names separated by commas or blanks, or nothing, with the problem in \p problem, when a name is
 * not one of the NF or of a service of the MBSF. */
inline std::optional<Settings> parse(const std::string &value, std::string &problem)
{
    Settings settings;
    std::string word;
    auto flush = [&]() -> bool {
        if (word.empty()) return true;
        bool known = false;
        if (word == "nf") {
            settings.nfUnavailable = true;
            known = true;
        }
        for (const char *service : SERVICES) {
            if (word == service) {
                settings.unavailableServices.insert(word);
                known = true;
            }
        }
        if (!known) problem = "\"" + word + "\" is neither nf nor a service of the MBSF (nmbsf-mbs-us, nmbsf-mbs-ud-ingest)";
        word.clear();
        return known;
    };
    for (char c : value) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c))) {
            if (!flush()) return std::nullopt;
        } else {
            word.push_back(c);
        }
    }
    if (!flush()) return std::nullopt;
    return settings;
}

/** The cause that answers a request to the service \p service (the first segment of its path), or nothing when the request is to be served. The NF being unavailable comes
 * before the service.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, Table 5.2.7.2-1. */
inline const char *causeFor(const Settings &settings, const std::string &service)
{
    if (settings.nfUnavailable) return CAUSE_NF_FAILOVER;
    if (settings.unavailableServices.count(service)) return CAUSE_NF_SERVICE_FAILOVER;
    return nullptr;
}

/** The first segment of the path of the URI of a request ("/nmbsf-mbs-us/v1/..." or a full URI), or an empty string. */
inline std::string serviceOf(const std::string &uri)
{
    size_t start = 0;
    if (uri.empty()) return std::string();
    if (uri[0] != '/') {
        const size_t scheme = uri.find("://");
        if (scheme == std::string::npos) return std::string();
        start = uri.find('/', scheme + 3);
        if (start == std::string::npos) return std::string();
    }
    start++;
    const size_t end = uri.find_first_of("/?#", start);
    return uri.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

} // namespace availability

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_AVAILABILITY_RULES_HH_ */
