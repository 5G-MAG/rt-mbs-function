#ifndef _MBS_F_STAT_SUBSC_COLLECTION_RULES_HH_
#define _MBS_F_STAT_SUBSC_COLLECTION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the collection of the MBS User Data Ingest Session Status Subscriptions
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

#include <memory>
#include <string>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

namespace statsubsccollection {

/** The identifiers of the subscriptions of @p subscriptions (the map of the identifier to the subscription) that are no longer active, the ones whose
 * Ingest Session @p has_ingest_session says is gone. The caller takes these out of the collection and does not list them.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.3.4.3.1.
 */
template<typename SubscriptionMap, typename HasIngestSession>
inline std::vector<std::string> inactive(const SubscriptionMap &subscriptions, HasIngestSession &&has_ingest_session)
{
    std::vector<std::string> result;
    for (const auto &entry : subscriptions) {
        if (!entry.second) continue;
        if (!has_ingest_session(*entry.second)) result.push_back(entry.first);
    }
    return result;
}

} // namespace statsubsccollection

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_STAT_SUBSC_COLLECTION_RULES_HH_ */
