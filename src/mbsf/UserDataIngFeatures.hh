#ifndef _MBS_F_USER_DATA_ING_FEATURES_HH_
#define _MBS_F_USER_DATA_ING_FEATURES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: feature negotiation of the Nmbsf_MBSUserDataIngestSession API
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

#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

namespace userdataingfeat {

/** The features of the Nmbsf_MBSUserDataIngestSession API, as bits of the last hexadecimal digit of suppFeat (feature n is the bit of value 1 << (n - 1)). */
constexpr unsigned FEATURE_5MBS2 = 0x1;           /**< 1: the associated session identifier, the NR RedCap UE information and the active periods as a repetition rule */
constexpr unsigned FEATURE_MBS_EVENTS_EXT = 0x2;  /**< 2: MBSEventsExt */
constexpr unsigned FEATURE_MBS_ERROR_HANDLING = 0x4; /**< 3: MBSErrorHandling */
constexpr unsigned FEATURE_MBS_PATCH_ENH = 0x8;   /**< 4: MBSPatchEnh */

/** The features that the MBSF supports. Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.8. */
constexpr unsigned SUPPORTED = FEATURE_5MBS2 | FEATURE_MBS_EVENTS_EXT | FEATURE_MBS_ERROR_HANDLING | FEATURE_MBS_PATCH_ENH;

/** The suppFeat that the response to a create or a replace of an MBS User Data Ingest Session carries, from the one that the consumer offered: the features
 * that both support, as the one hexadecimal digit this API's four features need. No offer is no negotiation, and nothing is answered. */
inline std::optional<std::string> negotiate(const std::optional<std::string> &offered)
{
    /* Features that are supported both by the client and the server are supported for that resource.
       Basis: 3GPP TS 29.500 V19.7.1, clause 6.6.2. */
    if (!offered.has_value()) return std::nullopt;

    unsigned offered_mask = 0;
    if (!offered->empty()) {
        const char last = offered->back();
        if (last >= '0' && last <= '9') offered_mask = (unsigned)(last - '0');
        else if (last >= 'a' && last <= 'f') offered_mask = (unsigned)(last - 'a' + 10);
        else if (last >= 'A' && last <= 'F') offered_mask = (unsigned)(last - 'A' + 10);
    }
    static const char hex_digits[] = "0123456789abcdef";
    return std::string(1, hex_digits[offered_mask & SUPPORTED & 0xf]);
}

} /* namespace userdataingfeat */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_USER_DATA_ING_FEATURES_HH_ */
