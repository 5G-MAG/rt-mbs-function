#ifndef _MBS_F_OBJ_REPAIR_URI_RULES_HH_
#define _MBS_F_OBJ_REPAIR_URI_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the object repair base URL that an MBS User Data Ingest Session answers with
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

#include <functional>
#include <optional>
#include <string>

#include "common.hh"
#include "openapi/model/CJson.hh"

MBSF_NAMESPACE_START

/** The attribute objRepairUri of the Object Distribution Method Information of a Distribution Session (TS 29.580 table 6.2.6.2.5-1).
 *
 * Pure functions on the JSON of an MBS User Data Ingest Session, so that they can be exercised without a live Open5GS. The attribute is only in responses: the
 * MBSF puts it into the representation it answers with, and takes it out of a body that it is given as a request (an Application Provider that changes a session
 * by sending back what it was answered with does not ask for a repair base URL, and the MBSF holds none in the session).
 */
namespace objrepairuri {

/** Takes objRepairUri out of the objDistrInfo of every Distribution Session of @p session_json, which is a request or a stored representation; changed.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.5.
 */
inline void strip(fiveg_mag_reftools::CJson &session_json)
{
    using fiveg_mag_reftools::CJson;
    CJson infos(session_json.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return;
    for (std::size_t idx = 0; idx < infos.arraySize(); idx++) {
        CJson entry(infos.index(idx));
        if (!entry.isObject()) continue;
        CJson obj_distr_info(entry.getObjectItemCaseSensitive("objDistrInfo"));
        if (!obj_distr_info.isObject() || obj_distr_info.getObjectItemCaseSensitive("objRepairUri").isNull()) continue;
        CJson kept(CJson::newObject());
        for (std::size_t member_idx = 0; member_idx < obj_distr_info.arraySize(); member_idx++) {
            CJson member(obj_distr_info.index(member_idx));
            const char *member_key = member.key();
            if (!member_key || std::string(member_key) == "objRepairUri") continue;
            kept.set(std::string(member_key), member);
        }
        entry.set("objDistrInfo", std::move(kept));
    }
}

/** Puts objRepairUri into the objDistrInfo of every Distribution Session of @p session_json for which @p repair_uri gives one; changed.
 *
 * @p repair_uri is given the key of the Distribution Session in mbsDisSessInfos and answers its object repair base URL, or nothing when object repair is not
 * provisioned for it. A Distribution Session without objDistrInfo is left as it is.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.5.
 */
inline void announce(fiveg_mag_reftools::CJson &session_json, const std::function<std::optional<std::string>(const std::string &)> &repair_uri)
{
    using fiveg_mag_reftools::CJson;
    CJson infos(session_json.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return;
    for (std::size_t idx = 0; idx < infos.arraySize(); idx++) {
        CJson entry(infos.index(idx));
        const char *entry_key = entry.key();
        if (!entry_key || !entry.isObject()) continue;
        CJson obj_distr_info(entry.getObjectItemCaseSensitive("objDistrInfo"));
        if (!obj_distr_info.isObject()) continue;
        const std::optional<std::string> uri = repair_uri(entry_key);
        if (!uri.has_value() || uri->empty()) continue;
        obj_distr_info.set("objRepairUri", CJson::newString(*uri));
    }
}

} // namespace objrepairuri

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_OBJ_REPAIR_URI_RULES_HH_ */
