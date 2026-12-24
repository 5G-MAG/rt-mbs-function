#ifndef _MBS_F_PCF_GLUE_RULES_HH_
#define _MBS_F_PCF_GLUE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): what the MBSF takes from an MBS Session for its context at the PCF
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
#include <optional>
#include <string>

#include "sbi/openapi/external/cJSON.h"

#include "common.hh"
#include "PcfFlow.hh"
#include "PcfRules.hh"

MBSF_NAMESPACE_START

/** The decisions that the MBSF takes between an MBS Session and the procedures with the PCF, as pure functions: what identifies the MBS Session to the PCF,
 * what is given to the MB-SMF where the MBSF has been to the PCF, and what the MBSF answers when the PCF refuses.
 *
 * pcfflow::Context orders the requests to the PCF, pcfrules builds them; MBSMFMBSSession and UserDataIngSession call these where an MBS Session is created,
 * updated and released.
 */
namespace pcfglue {

/** The TMGI of an MBS Session, as the MB-SMF allocated it. */
struct Tmgi {
    std::string mbsServiceId;
    std::string mcc;
    std::string mnc;
};

/** The MbsSessionId of the MBS Session as JSON text, for the PCF: the identifier that the Application Provider gave (@p provisioned, JSON text, empty for
 * none) with the TMGI that the MB-SMF allocated for the session (@p allocated) as its "tmgi". Empty when there is no identifier at all.
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 5.3.2.2.2.
 */
inline std::string mbsSessionIdText(const std::string &provisioned, const std::optional<Tmgi> &allocated)
{
    cJSON *id = provisioned.empty() ? nullptr : cJSON_Parse(provisioned.c_str());
    if (!cJSON_IsObject(id)) {
        cJSON_Delete(id);
        id = cJSON_CreateObject();
    }
    if (allocated && !allocated->mbsServiceId.empty()) {
        cJSON *tmgi = cJSON_CreateObject();
        cJSON_AddStringToObject(tmgi, "mbsServiceId", allocated->mbsServiceId.c_str());
        cJSON *plmn = cJSON_CreateObject();
        cJSON_AddStringToObject(plmn, "mcc", allocated->mcc.c_str());
        cJSON_AddStringToObject(plmn, "mnc", allocated->mnc.c_str());
        cJSON_AddItemToObject(tmgi, "plmnId", plmn);
        if (cJSON_HasObjectItem(id, "tmgi")) cJSON_DeleteItemFromObject(id, "tmgi");
        cJSON_AddItemToObject(id, "tmgi", tmgi);
    }
    std::string result(cJSON_GetArraySize(id) ? pcfrules::text(id) : std::string());
    cJSON_Delete(id);
    return result;
}

/** What the MBSF knows of the MBS Session when it creates the context at the PCF.
 *
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3.
 */
inline pcfflow::CreateInput createInput(const std::string &provisioned_mbs_session_id, const std::optional<Tmgi> &allocated_tmgi,
                                        const std::string &mbs_serv_info, bool location_dependent, bool lookup_binding,
                                        const std::string &dnn = std::string(), const std::string &snssai_json = std::string())
{
    pcfflow::CreateInput input;
    input.dnn = dnn;
    input.snssai = snssai_json;
    input.mbsSessionId = mbsSessionIdText(provisioned_mbs_session_id, allocated_tmgi);
    input.mbsServInfo = mbs_serv_info;
    input.locationDependent = location_dependent;
    input.lookupBinding = lookup_binding;
    return input;
}

/** Whether the MBS Session needs the TMGI to be allocated before the context is created: the PCF is given the MBS session identifier, which is not known
 * before the allocation where the Application Provider gave none.
 *
 * @p interacts the MBSF interacts with the PCF, @p tmgi_requested the MBS Session has its TMGI allocated for it.
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3.
 */
inline bool tmgiBeforeContext(bool interacts, bool tmgi_requested)
{
    return interacts && tmgi_requested;
}

/** Whether the MBS Service Information goes to the MB-SMF in the creation of the MBS Session: it does not where the MBSF gave it to the PCF.
 *
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3.
 */
inline bool serviceInfoToMbsmf(bool interacts)
{
    return !interacts;
}

/** The Area Session Policy ID that the MB-SMF is given in the creation of the MBS Session: the one that the PCF assigned, for a location dependent MBS
 * service only.
 *
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3.
 */
inline std::optional<uint16_t> areaSessionPolicyForMbsmf(bool location_dependent, const std::optional<uint16_t> &assigned)
{
    if (!location_dependent) return std::nullopt;
    return assigned;
}

/** Whether the update that the MB-SMF is sent carries the indication that the PCF has to be contacted. Where the MBSF interacted with the PCF it is the
 * indication that the PCF gave; where it did not, the MBSF gives it itself with an update of the MBS Service Information, for a deployment that has dynamic
 * PCC (@p pcc_deployed, mbsf.mbsContactPcfIndication), so that the MB-SMF does not decide for itself.
 *
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7.
 */
inline bool contactPcfIndication(bool interacts, bool pcf_indicated, bool pcc_deployed, bool service_info_changed)
{
    if (interacts) return pcf_indicated;
    return pcc_deployed && service_info_changed;
}

/** The ProblemDetails (as JSON text) that stands for the refusal of the PCF in the answer to the Application Provider, with the cause that the PCF gave
 * and the status that it answered with; nothing for a PCF that did not answer or that gave neither.
 */
inline std::optional<std::string> refusalDetails(int status, const std::optional<std::string> &cause)
{
    if (status <= 0 && !cause) return std::nullopt;
    cJSON *details = cJSON_CreateObject();
    cJSON_AddNumberToObject(details, "status", status > 0 ? status : 403);
    if (cause) cJSON_AddStringToObject(details, "cause", cause->c_str());
    std::string text(pcfrules::text(details));
    cJSON_Delete(details);
    return text;
}

} // namespace pcfglue

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PCF_GLUE_RULES_HH_ */
