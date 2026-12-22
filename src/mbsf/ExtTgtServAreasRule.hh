#ifndef _MBS_F_EXT_TGT_SERV_AREAS_RULE_HH_
#define _MBS_F_EXT_TGT_SERV_AREAS_RULE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the external target service area is not accepted at Nmb10/Nmb5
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

#include <map>
#include <optional>
#include <string>

#include "common.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MBSUserDataIngSession.h"

MBSF_NAMESPACE_START

/** The rule on extTgtServAreas of an MBS Distribution Session, which the MBSF applies to the MBS User Data Ingest Session it is given to create (POST)
 * and to update (PUT and PATCH).
 *
 * Pure functions on the provisioning model, so the rule can be exercised without a live Open5GS.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1 gives tgtServAreas to the Nmb10/Nmb5 interface and extTgtServAreas to the N33 interface. The MBSF is reached at
 * Nmb10 and Nmb5, so its service area arrives as a TAI list and/or a Cell ID list (tgtServAreas) and it never has an external area, a list of
 * geographical areas or civic addresses, to translate. That translation is the NEF's (TS 26.502 V19.6.0 Table 4.5.9-1, NOTE 2). So extTgtServAreas is
 * refused here, and the MBSF never sends one to the MB-SMF.
 */
namespace extservarea {

/** Why @p info is refused for its extTgtServAreas, empty when it is accepted. */
inline std::optional<std::string> refusal(const reftools::mbsf::MBSDistributionSessionInfo &info)
{
    /* The MBSF is reached at Nmb10/Nmb5, where the service area is given as tgtServAreas; extTgtServAreas belongs to N33.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
    if (!info.getExtTgtServAreas().has_value()) return std::nullopt;
    return std::string("extTgtServAreas is only applicable over the N33 interface and is not accepted at Nmb10/Nmb5; "
                       "give the MBS Service Area as tgtServAreas (a TAI list and/or Cell ID list)");
}

/** The invalidParams of an MBS User Data Ingest Session body: each Distribution Session that carries extTgtServAreas, as
 * "mbsDisSessInfos.<key>.extTgtServAreas" and the reason. Empty when every Distribution Session is accepted.
 *
 * For a create the body is the request; for an update it is the PUT body or the stored session with the PATCH merged into it. A Distribution Session
 * entry that is null (a deletion request) has nothing to refuse. */
inline std::map<std::string, std::string> invalidParams(const reftools::mbsf::MBSUserDataIngSession &ing_session)
{
    std::map<std::string, std::string> params;
    for (const auto &[key, dist_sess_info] : ing_session.getMbsDisSessInfos()) {
        if (!dist_sess_info.has_value() || !dist_sess_info.value()) continue;
        const std::optional<std::string> reason(refusal(*dist_sess_info.value()));
        if (reason.has_value()) params["mbsDisSessInfos." + key + ".extTgtServAreas"] = reason.value();
    }
    return params;
}

} // namespace extservarea

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_EXT_TGT_SERV_AREAS_RULE_HH_ */
