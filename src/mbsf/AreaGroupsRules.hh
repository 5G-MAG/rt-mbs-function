#ifndef _MBS_F_AREA_GROUPS_RULES_HH_
#define _MBS_F_AREA_GROUPS_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the groups of an MBS Service Area that no single MB-SMF covers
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

#include <memory>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/ReducedMbsServArea.h"

MBSF_NAMESPACE_START

/** When no single MB-SMF covers the MBS Service Area of a request, the MBSF refuses it with the cause MBS_SERVICE_AREA_TOO_LARGE, and may divide the area into
 * groups that one MB-SMF serves each and return them. The service consumer library divides the area; this is how the groups go to the Application Provider.
 *
 * The only attribute of the Nmbsf APIs that holds them is redMbsServArea of MbsDistSessFailure, which is where the failure of one MBS Distribution Session is
 * given (failedDistSessions of a partly successful request, and the causes of a failure whose causes differ). The first group is the reducedMbsServArea of the
 * ReducedMbsServArea and the others are its reducedMbsServAreas, each an area that a single MB-SMF can support. The error answer of a request in which every
 * Distribution Session fails with the same cause has no place for them, and carries the cause alone.
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.2. */
namespace areagroups {

/** The cause for which redMbsServArea is given */
inline const char *tooLargeCause() { return "MBS_SERVICE_AREA_TOO_LARGE"; }

/** Whether the failure with @p cause carries the groups of the area */
inline bool carriesGroups(const std::string &cause)
{
    return cause == tooLargeCause();
}

/** The ReducedMbsServArea of the groups, `nullptr` when there is none */
inline std::shared_ptr<reftools::mbsf::ReducedMbsServArea> reducedAreaOf(const std::vector<std::shared_ptr<reftools::mbsf::MbsServiceArea> > &groups)
{
    if (groups.empty() || !groups.front()) return nullptr;

    auto reduced = std::make_shared<reftools::mbsf::ReducedMbsServArea>();
    reduced->setReducedMbsServArea(groups.front());
    for (size_t i = 1; i < groups.size(); i++) {
        if (groups[i]) reduced->addReducedMbsServAreas(groups[i]);
    }
    return reduced;
}

} // namespace areagroups

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_AREA_GROUPS_RULES_HH_ */
