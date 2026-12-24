#ifndef _MBSF_SERVICE_INFO_COMBINATION_HH_
#define _MBSF_SERVICE_INFO_COMBINATION_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Service Information of the members of a multiplex, combined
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

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "common.hh"
#include "ProvisionedBitRateRules.hh"
#include "openapi/model/MbsMediaCompRm.h"
#include "openapi/model/MbsServiceInfo.h"
#include "openapi/model/ReservPriority.h"

/* The MBS Distribution Sessions of a multiplex are put onto one MBS Session, which has one MBS Service Information. The specifications do not say how the information of
 * members that differ is combined: the sentences of TS 26.502 clause 4.5.6 (Multiplexed service flag) and of TS 29.580 clause 6.2.6.2.3 (multiplexedServFlag) name the
 * target service areas as what the members share and say nothing of mbsServInfo. What is done here is the most conservative combination, the one that gives no member less
 * than it asked for and invents nothing, and that is the combination of the members that agree with one another (the same information is the same information):
 *  - the media components of every member are there, a component that two members have in the same form once, and a component whose number a member of another form has taken
 *    gets the next number that is free (the key of the map and mbsMedCompNum follow);
 *  - the session-level reservation priority that members give differently is given to the components of each of them as the component priority, which TS 29.571 says takes
 *    precedence over the one of the parent, so no member's priority is lost; a priority that all members give alike stays as it is;
 *  - the MBS Session-AMBR is the sum of the AMBRs that the different members require, as their flows are carried together, and is left out when a member requires none
 *    (then nothing is required of the whole that a member did not ask for);
 *  - the application identifier is the first one given (members of a multiplex have to give the same one, see MultiplexSignature.hh).
 * The other choice, mbsf.multiplexedServiceInfo "identical", is that only members with the same MBS Service Information share an MBS Session.
 */
MBSF_NAMESPACE_START

namespace serviceinfocombination {

/** What members of a multiplex that give different MBS Service Information do. */
enum class Mode {
    COMBINE,    /**< the members share the MBS Session, with the combination of their information (default) */
    IDENTICAL   /**< only members with the same information share the MBS Session; the others have an MBS Session of their own */
};

/** The setting of the process (mbsf.multiplexedServiceInfo); public so that the test can set it. */
inline Mode &mode()
{
    static Mode current = Mode::COMBINE;
    return current;
}

/** The mode that a value of mbsf.multiplexedServiceInfo says, or nothing when it is neither "combine" nor "identical". */
inline std::optional<Mode> parseMode(const std::string &value)
{
    if (value == "combine") return Mode::COMBINE;
    if (value == "identical") return Mode::IDENTICAL;
    return std::nullopt;
}

namespace detail {

using reftools::mbsf::MbsMediaCompRm;
using reftools::mbsf::MbsServiceInfo;
using reftools::mbsf::ReservPriority;

inline std::string text(const MbsServiceInfo &info)
{
    return info.toJSON(true).serialise();
}

/** What a component is, whatever its number. */
inline std::string contentOf(const MbsMediaCompRm &comp)
{
    MbsMediaCompRm copy(comp);
    copy.setMbsMedCompNum(0);
    return copy.toJSON(true).serialise();
}

inline std::string priorityText(const std::optional<std::shared_ptr<ReservPriority>> &priority)
{
    return (priority.has_value() && priority.value()) ? priority.value()->toJSON(true).serialise() : std::string();
}

} // namespace detail

/** The MBS Service Information of an MBS Session of members that gave \p infos (null for a member that gave none), combined as described above: null when none gave any, the
 * information itself when the members that gave any gave the same.
 *
 * Basis: 3GPP TS 29.571 V19.8.0, clause 5.9.4.16 and 5.9.4.17. */
inline std::shared_ptr<reftools::mbsf::MbsServiceInfo> combine(const std::vector<std::shared_ptr<reftools::mbsf::MbsServiceInfo>> &infos)
{
    using namespace detail;
    std::vector<std::shared_ptr<MbsServiceInfo>> distinct;
    std::set<std::string> seen;
    for (const auto &info : infos) {
        if (info && seen.insert(text(*info)).second) distinct.push_back(info);
    }
    if (distinct.empty()) return nullptr;
    if (distinct.size() == 1) return distinct.front();

    auto combined = std::make_shared<MbsServiceInfo>();

    /* Each member's priority stays with its own components unless every member gives the same one. */
    bool same_priority = true;
    const std::string first_priority = priorityText(distinct.front()->getMbsSdfResPrio());
    for (const auto &info : distinct) {
        if (priorityText(info->getMbsSdfResPrio()) != first_priority) same_priority = false;
    }
    if (same_priority && !first_priority.empty()) combined->setMbsSdfResPrio(distinct.front()->getMbsSdfResPrio());

    MbsServiceInfo::MbsMediaCompsType comps;
    std::set<std::string> contents;
    std::set<int32_t> taken;
    for (const auto &info : distinct) {
        for (const auto &entry : info->getMbsMediaComps()) {
            if (!entry.second.has_value() || !entry.second.value()) continue;
            auto comp = std::make_shared<MbsMediaCompRm>(*entry.second.value());
            if (!same_priority && !comp->getMbsSdfResPrio().has_value() && info->getMbsSdfResPrio().has_value()) {
                comp->setMbsSdfResPrio(info->getMbsSdfResPrio());
            }
            if (!contents.insert(contentOf(*comp)).second) continue;   /* the same component, given by another member */
            int32_t number = comp->getMbsMedCompNum();
            if (taken.count(number)) {
                number = *taken.rbegin() + 1;
                comp->setMbsMedCompNum(number);
            }
            taken.insert(number);
            comps.emplace(std::to_string(number), std::optional<std::shared_ptr<MbsMediaCompRm>>(comp));
        }
    }
    combined->setMbsMediaComps(comps);

    for (const auto &info : distinct) {
        if (info->getAfAppId().has_value()) {
            combined->setAfAppId(info->getAfAppId());
            break;
        }
    }

    /* The AMBR that the different members require is the sum, and none is required when a member requires none. */
    bool all_require = true;
    unsigned __int128 sum = 0;
    for (const auto &info : distinct) {
        const auto &ambr = info->getMbsSessionAmbr();
        const std::optional<uint64_t> bits = ambr.has_value() ? provisionedbitrate::toBitsPerSecond(ambr.value()) : std::nullopt;
        if (!bits) {
            all_require = false;
            break;
        }
        sum += *bits;
    }
    if (all_require) {
        combined->setMbsSessionAmbr(provisionedbitrate::fromBitsPerSecond(sum > UINT64_MAX ? UINT64_MAX : static_cast<uint64_t>(sum)));
    }
    return combined;
}

} // namespace serviceinfocombination

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_SERVICE_INFO_COMBINATION_HH_ */
