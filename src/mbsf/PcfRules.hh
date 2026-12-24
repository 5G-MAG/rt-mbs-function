#ifndef _MBS_F_PCF_RULES_HH_
#define _MBS_F_PCF_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the rules of the interaction with the PCF for an MBS Session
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

MBSF_NAMESPACE_START

/** What the MBSF sends the PCF and reads from it, for the Npcf_MBSPolicyAuthorization and Nbsf_Management services (TS 29.537, TS 29.521).
 *
 * Pure functions, so the rules can be exercised without a live Open5GS. PcfFlow.hh applies them in the order of the procedures of TS 29.513 clause 5.7.
 */
namespace pcfrules {

/** The text of a JSON value (empty when there is none), for the values that go in a body as they are. */
inline std::string text(const cJSON *json)
{
    if (!json) return std::string();
    char *printed = cJSON_PrintUnformatted(json);
    if (!printed) return std::string();
    std::string result(printed);
    cJSON_free(printed);
    return result;
}

/** The "AreaSessPolicy" feature of the Npcf_MBSPolicyAuthorization API: the Area Session Policy ID of a location dependent MBS service.
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 6.2.8.
 */
inline const char *areaSessPolicyFeature() { return "1"; }

/** The MbsAppSessionCtxt that the MBSF sends to create the MBS Application Session Context.
 *
 * It holds the MBS session identifier, the MBS Service Information where there is one, and the supported features; and the DNN, the S-NSSAI, and the
 * request for a location dependent MBS session (with the AreaSessPolicy feature it needs) where there are those.
 * @p mbs_session_id the MbsSessionId as JSON text, @p mbs_serv_info the MbsServiceInfo as JSON text, @p snssai the Snssai as JSON text, each empty for none.
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 5.3.2.2.2.
 */
inline std::string appSessionContext(const std::string &mbs_session_id, const std::string &mbs_serv_info, const std::string &dnn,
                                     const std::string &snssai, bool location_dependent)
{
    cJSON *ctxt = cJSON_CreateObject();
    auto add_parsed = [ctxt](const char *name, const std::string &json_text) {
        if (json_text.empty()) return;
        cJSON *item = cJSON_Parse(json_text.c_str());
        if (item) cJSON_AddItemToObject(ctxt, name, item);
    };
    add_parsed("mbsSessionId", mbs_session_id);
    add_parsed("mbsServInfo", mbs_serv_info);
    if (!dnn.empty()) cJSON_AddStringToObject(ctxt, "dnn", dnn.c_str());
    add_parsed("snssai", snssai);
    if (location_dependent) {
        cJSON_AddBoolToObject(ctxt, "reqForLocDepMbs", true);
        cJSON_AddStringToObject(ctxt, "suppFeat", areaSessPolicyFeature());
    }
    std::string body(text(ctxt));
    cJSON_Delete(ctxt);
    return body;
}

/** The MbsAppSessionCtxtPatch that carries the modified MBS Service Information (as JSON text) to the PCF.
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 5.3.2.3.2.
 */
inline std::string appSessionPatch(const std::string &mbs_serv_info)
{
    cJSON *patch = cJSON_CreateObject();
    cJSON *item = mbs_serv_info.empty() ? nullptr : cJSON_Parse(mbs_serv_info.c_str());
    if (item) cJSON_AddItemToObject(patch, "mbsServInfo", item);
    std::string body(text(patch));
    cJSON_Delete(patch);
    return body;
}

/** The identifier of the PCF that serves the MBS session, from the answer of the BSF to the discovery of the PCF for an MBS Session Binding: the first
 * binding of the array holds the pcfId. A "200 OK" with an empty array says that no PCF serves the session; so does anything that is no such binding.
 *
 * Basis: 3GPP TS 29.513 V19.7.0, clause 5.7.2.
 */
inline std::optional<std::string> bindingPcfId(const std::string &answer)
{
    cJSON *doc = cJSON_Parse(answer.c_str());
    std::optional<std::string> pcf_id;
    if (cJSON_IsArray(doc)) {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(doc, 0), "pcfId");
        if (cJSON_IsString(id) && id->valuestring && id->valuestring[0]) pcf_id = std::string(id->valuestring);
    }
    cJSON_Delete(doc);
    return pcf_id;
}

/** The cause of a ProblemDetails body, none for a body that has none. */
inline std::optional<std::string> problemCause(const std::string &body)
{
    cJSON *doc = body.empty() ? nullptr : cJSON_Parse(body.c_str());
    std::optional<std::string> cause;
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(doc, "cause");
    if (cJSON_IsString(item) && item->valuestring) cause = std::string(item->valuestring);
    cJSON_Delete(doc);
    return cause;
}

/** The last path segment of a URI (the identifier of the resource it names), empty when there is none. */
inline std::string lastSegment(const std::string &uri)
{
    std::string path(uri.substr(0, uri.find_first_of("?#")));
    while (!path.empty() && path.back() == '/') path.pop_back();
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

/** What the PCF answered to the creation of the MBS Application Session Context. */
struct CreateAnswer {
    bool ok = false;                              /**< 201 Created with the Location of the context */
    int status = 0;                               /**< the status the PCF answered with */
    std::string contextId;                        /**< the identifier of the Individual MBS Application Session Context, from the Location header */
    std::optional<uint16_t> areaSessionPolicyId;  /**< the Area Session Policy ID that the PCF assigned (areaSessPolId) */
    std::optional<std::string> cause;             /**< the cause of the ProblemDetails of an error answer */
};

/** Reads the answer of the PCF to the creation of the context: a "201 Created" with the Location header of the resource and the context in the body.
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 5.3.2.2.2.
 */
inline CreateAnswer createAnswer(int status, const std::optional<std::string> &location, const std::string &body)
{
    CreateAnswer answer;
    answer.status = status;
    if (status != 201) {
        answer.cause = problemCause(body);
        return answer;
    }
    if (location.has_value()) answer.contextId = lastSegment(*location);
    answer.ok = !answer.contextId.empty();
    cJSON *doc = body.empty() ? nullptr : cJSON_Parse(body.c_str());
    const cJSON *policy_id = cJSON_GetObjectItemCaseSensitive(doc, "areaSessPolId");
    if (cJSON_IsNumber(policy_id) && policy_id->valuedouble >= 0 && policy_id->valuedouble <= 65535) {
        answer.areaSessionPolicyId = static_cast<uint16_t>(policy_id->valuedouble);
    }
    cJSON_Delete(doc);
    return answer;
}

/** What the PCF answered to the modification of the context. */
struct PatchAnswer {
    bool ok = false;                  /**< 200 OK or 204 No Content */
    int status = 0;                   /**< the status the PCF answered with */
    bool contactPcfInd = false;       /**< the PCF has to be contacted by the MB-SMF: the policy information was changed */
    std::optional<std::string> cause; /**< the cause of the ProblemDetails of an error answer */
};

/** Reads the answer of the PCF to the modification of the context: "200 OK" with the context, which carries contactPcfInd when the authorized policies
 * changed, or "204 No Content".
 *
 * Basis: 3GPP TS 29.537 V19.4.0, clause 5.3.2.3.2.
 */
inline PatchAnswer patchAnswer(int status, const std::string &body)
{
    PatchAnswer answer;
    answer.status = status;
    if (status != 200 && status != 204) {
        answer.cause = problemCause(body);
        return answer;
    }
    answer.ok = true;
    cJSON *doc = (status == 200 && !body.empty()) ? cJSON_Parse(body.c_str()) : nullptr;
    answer.contactPcfInd = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(doc, "contactPcfInd"));
    cJSON_Delete(doc);
    return answer;
}

/** Whether an update of the MBS Session is one for the PCF: the decision taken at the creation applies to every update, except one that only
 * activates or deactivates the MBS session, or only updates the MBS service area, which has no PCF interaction. What the PCF holds of the session is its
 * MBS Service Information, so an update that does not change that is one of those (an assumption of this reading of the sentence).
 *
 * @p interacts the decision of the creation, @p service_info_changed the MBS Service Information is different in the update.
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7.
 */
inline bool updateGoesToPcf(bool interacts, bool service_info_changed)
{
    return interacts && service_info_changed;
}

} // namespace pcfrules

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PCF_RULES_HH_ */
