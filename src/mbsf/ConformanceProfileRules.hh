#ifndef _MBS_F_CONFORMANCE_PROFILE_RULES_HH_
#define _MBS_F_CONFORMANCE_PROFILE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the conformance profiles of a Distribution Session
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

#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The conformance profiles that a Distribution Session Description states (TS 26.517 clause 5.2.4), and the Baseline profile that stands for a description
 * which states none.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS. The discovery of User Service Descriptions by profile applies them.
 */
namespace conformanceprofile {

/** The URI of the Baseline MBS Distribution Session Profile.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause C.2.
 */
inline const std::string &baseline()
{
    static const std::string uri("urn:3GPP:26517:17:baseline");
    return uri;
}

/** Whether a Distribution Session Description whose conformanceProfiles are @p profiles conforms to the profile @p wanted: it conforms to every profile that it
 * lists, and a description that lists none (the property absent, or an empty list) conforms to the Baseline profile.
 *
 * @p Profiles is the optional list of optional URIs that the generated model gives, or any other container of them.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.4.
 */
template <typename Profiles>
inline bool conforms(const Profiles &profiles, const std::string &wanted)
{
    if (!profiles.has_value() || profiles.value().empty()) return wanted == baseline();
    for (const auto &profile : profiles.value()) {
        if (profile.has_value() && profile.value() == wanted) return true;
    }
    return false;
}

} // namespace conformanceprofile

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_CONFORMANCE_PROFILE_RULES_HH_ */
