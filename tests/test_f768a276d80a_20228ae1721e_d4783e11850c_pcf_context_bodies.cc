/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the requests to the PCF for the MBS Application Session Context of an MBS Session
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

/* Cases f768a276d80a (POST), 20228ae1721e (PATCH) and d4783e11850c (DELETE), what the MBSF sends the PCF and reads from it.
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “In order to request the creation of a new MBS Application Session Context, the NF service consumer (e.g. AF, NEF, MBSF) shall send an HTTP POST request to the PCF, targeting the URI of the "MBS Application Session Contexts" collection resource, with the request body containing the MbsAppSessionCtxt data structure that shall contain:”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the MBS session identifier, within the "mbsSessionId" attribute;”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the MBS Service Information, if available, within the "mbsServInfo" attribute; and”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the list of supported features, if feature negotiation needs to take place, within the "suppFeat" attribute;”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the "request for location-dependent MBS session" indication within the "reqForLocDepMbs" attribute, if the "AreaSessPolicy" feature is supported and the request corresponds to an MBS Session that is an instance of a location-dependent MBS service.”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the PCF shall create a new "Individual MBS Application Session Context" resource and respond to the NF service consumer with an HTTP "201 Created" status code, including an HTTP Location header field containing the URI of the created "Individual MBS Application Session Context" resource and the response body containing a representation of the created resource within the MbsAppSessionCtxt data structure; and”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.3.2: “In order to request the modification of an existing MBS Application Session Context, the NF service consumer (e.g., AF, NEF, MBSF) shall send an HTTP PATCH request to the PCF, targeting the URI of the corresponding "Individual MBS Application Session Context" resource, with the request body containing the MbsAppSessionCtxtPatch data structure that may contain:”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.3.2: “if the authorized MBS policies have been changed, the PCF shall include the "contactPcfInd" attribute set to "true" within the returned MbsAppSessionCtxt data structure to indicate that the PCF shall be contacted, i.e. to indicate to the NF service consumer (e.g., MB-SMF) that it needs to trigger the MBS Policy Association Update procedure, as defined in clause 5.2.2.3, to receive updated MBS policies from the PCF;”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.4.2: “Upon success, the PCF shall respond with an HTTP "204 No Content" status code.”
 *
 * TS 29.521 V19.7.0 is read for the BSF: the answer of the discovery of the PCF for an MBS Session Binding is an array of bindings, an empty one for none (TS 29.513
 * V19.7.0 clause 5.7.2: “otherwise, the BSF returns an HTTP "200 OK" with empty array (i.e. "[ ]" in JSON).”)
 *
 * pcfrules builds the bodies of the three requests and reads the answers, so that they can be exercised without a PCF. */

#include <cstdio>
#include <optional>
#include <string>

#include "PcfRules.hh"

namespace pcfrules = com::fiveg_mag::ref_tools::mbsf::pcfrules;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* The text of one attribute of a JSON body, empty when the body has none. */
static std::string member(const std::string &body, const char *name)
{
    cJSON *doc = cJSON_Parse(body.c_str());
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(doc, name);
    std::string result(pcfrules::text(item));
    cJSON_Delete(doc);
    return result;
}

int main()
{
    const std::string session_id = "{\"tmgi\":{\"mbsServiceId\":\"000001\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}}";
    const std::string serv_info = "{\"mbsSessionAmbr\":\"2 Mbps\"}";
    const std::string snssai = "{\"sst\":1}";

    /* POST: the context of an MBS session that is not location dependent */
    {
        const std::string body = pcfrules::appSessionContext(session_id, serv_info, "", "", false);
        CHECK(member(body, "mbsSessionId") == session_id, "POST: the MBS session identifier is in the mbsSessionId attribute");
        CHECK(member(body, "mbsServInfo") == serv_info, "POST: the MBS Service Information is in the mbsServInfo attribute");
        CHECK(member(body, "dnn").empty(), "POST: no DNN is sent where there is none");
        CHECK(member(body, "snssai").empty(), "POST: no S-NSSAI is sent where there is none");
        CHECK(member(body, "reqForLocDepMbs").empty(), "POST: no request for a location dependent MBS session for one that is not");
        CHECK(member(body, "suppFeat") == "\"1\"", "POST: the feature that the MBSF supports is negotiated in suppFeat for one that is not location dependent as well");
    }

    /* POST: the context of an MBS session that is an instance of a location dependent MBS service, with the DNN and the S-NSSAI */
    {
        const std::string body = pcfrules::appSessionContext(session_id, serv_info, "mbs.example", snssai, true);
        CHECK(member(body, "dnn") == "\"mbs.example\"", "POST: the DNN is in the dnn attribute");
        CHECK(member(body, "snssai") == snssai, "POST: the S-NSSAI is in the snssai attribute");
        CHECK(member(body, "reqForLocDepMbs") == "true", "POST: a location dependent MBS session is requested with reqForLocDepMbs set to true");
        CHECK(member(body, "suppFeat") == "\"1\"", "POST: the AreaSessPolicy feature (number 1) is negotiated in suppFeat, which the request for a location dependent MBS session needs");
    }

    /* POST: an MBS session without MBS Service Information (it is optional, "if available") */
    {
        const std::string body = pcfrules::appSessionContext(session_id, "", "", "", false);
        CHECK(member(body, "mbsServInfo").empty(), "POST: no mbsServInfo where there is no MBS Service Information");
        CHECK(member(body, "mbsSessionId") == session_id, "POST: the MBS session identifier is still given");
    }

    /* The answer to the POST */
    {
        const pcfrules::CreateAnswer ok = pcfrules::createAnswer(201, std::string("http://pcf.example:7777/npcf-mbspolicyauth/v1/contexts/ctx-17"),
                                                                 "{\"mbsSessionId\":{},\"areaSessPolId\":42}");
        CHECK(ok.ok, "answer 201: the context was created");
        CHECK(ok.contextId == "ctx-17", "answer 201: the identifier of the context is the last segment of the Location header");
        CHECK(ok.areaSessionPolicyId.has_value() && *ok.areaSessionPolicyId == 42, "answer 201: the Area Session Policy ID is areaSessPolId");

        const pcfrules::CreateAnswer plain = pcfrules::createAnswer(201, std::string("/npcf-mbspolicyauth/v1/contexts/ctx-18/"), "{\"mbsSessionId\":{}}");
        CHECK(plain.ok && plain.contextId == "ctx-18", "answer 201: a trailing slash of the Location header is not part of the identifier");
        CHECK(!plain.areaSessionPolicyId.has_value(), "answer 201: no Area Session Policy ID where the PCF assigned none");

        const pcfrules::CreateAnswer no_location = pcfrules::createAnswer(201, std::nullopt, "{}");
        CHECK(!no_location.ok, "answer 201: a context without the Location header cannot be modified or deleted later, so it is no success");

        const pcfrules::CreateAnswer bad = pcfrules::createAnswer(400, std::nullopt, "{\"status\":400,\"cause\":\"INVALID_MBS_SERVICE_INFO\"}");
        CHECK(!bad.ok && bad.status == 400, "answer 400: the creation failed");
        CHECK(bad.cause.has_value() && *bad.cause == "INVALID_MBS_SERVICE_INFO", "answer 400: the cause is INVALID_MBS_SERVICE_INFO");

        const pcfrules::CreateAnswer forbidden = pcfrules::createAnswer(403, std::nullopt,
            "{\"problemDetails\":{\"cause\":\"MBS_SERVICE_INFO_NOT_AUTHORIZED\"}}");
        CHECK(!forbidden.ok && forbidden.status == 403, "answer 403: the creation failed");

        const pcfrules::CreateAnswer none = pcfrules::createAnswer(0, std::nullopt, "");
        CHECK(!none.ok && none.status == 0, "no answer: the creation failed");
    }

    /* PATCH: the modified MBS Service Information */
    {
        const std::string body = pcfrules::appSessionPatch(serv_info);
        CHECK(member(body, "mbsServInfo") == serv_info, "PATCH: the modified MBS Service Information is in the mbsServInfo attribute");
        CHECK(member(body, "mbsSessionId").empty(), "PATCH: nothing else of the context is sent");
        CHECK(pcfrules::appSessionPatch("") == "{}", "PATCH: a patch without modifications is empty");
    }

    /* The answer to the PATCH */
    {
        const pcfrules::PatchAnswer changed = pcfrules::patchAnswer(200, "{\"mbsSessionId\":{},\"contactPcfInd\":true}");
        CHECK(changed.ok, "answer 200: the modification was accepted");
        CHECK(changed.contactPcfInd, "answer 200: contactPcfInd set to true says that the MB-SMF has to contact the PCF");

        const pcfrules::PatchAnswer unchanged = pcfrules::patchAnswer(200, "{\"mbsSessionId\":{}}");
        CHECK(unchanged.ok && !unchanged.contactPcfInd, "answer 200: without contactPcfInd the PCF does not have to be contacted");

        const pcfrules::PatchAnswer explicit_false = pcfrules::patchAnswer(200, "{\"contactPcfInd\":false}");
        CHECK(explicit_false.ok && !explicit_false.contactPcfInd, "answer 200: contactPcfInd set to false says that the PCF does not have to be contacted");

        const pcfrules::PatchAnswer no_content = pcfrules::patchAnswer(204, "");
        CHECK(no_content.ok && !no_content.contactPcfInd, "answer 204: the modification was accepted and the PCF does not have to be contacted");

        const pcfrules::PatchAnswer not_found = pcfrules::patchAnswer(404, "{\"cause\":\"MBS_SESSION_POL_AUTH_CTXT_NOT_FOUND\"}");
        CHECK(!not_found.ok && not_found.status == 404, "answer 404: the context is not there");
        CHECK(not_found.cause.has_value() && *not_found.cause == "MBS_SESSION_POL_AUTH_CTXT_NOT_FOUND", "answer 404: the cause is MBS_SESSION_POL_AUTH_CTXT_NOT_FOUND");

        const pcfrules::PatchAnswer none = pcfrules::patchAnswer(0, "");
        CHECK(!none.ok, "no answer: the modification failed");
    }

    /* The BSF: the PCF of the binding that the BSF returns */
    {
        const std::optional<std::string> pcf = pcfrules::bindingPcfId("[{\"mbsSessionId\":{},\"pcfId\":\"4947a69a-f61b-4bc1-b9da-47c9c5d12345\"}]");
        CHECK(pcf.has_value() && *pcf == "4947a69a-f61b-4bc1-b9da-47c9c5d12345", "BSF: the PCF is the pcfId of the binding");
        CHECK(!pcfrules::bindingPcfId("[]").has_value(), "BSF: an empty array says that no PCF serves the MBS session");
        CHECK(!pcfrules::bindingPcfId("").has_value(), "BSF: no body says that no PCF serves the MBS session");
        CHECK(!pcfrules::bindingPcfId("{\"pcfId\":\"x\"}").has_value(), "BSF: what is no array of bindings names no PCF");
        CHECK(!pcfrules::bindingPcfId("[{\"mbsSessionId\":{}}]").has_value(), "BSF: a binding without the pcfId names no PCF");
    }

    /* The Location of the created resource */
    CHECK(pcfrules::lastSegment("http://pcf.example/npcf-mbspolicyauth/v1/contexts/abc?x=1") == "abc", "Location: the query is not part of the identifier");
    CHECK(pcfrules::lastSegment("") == "", "Location: none names no identifier");

    std::printf("Test: PCF context bodies Pass: %zu Fail: %zu\n", total - failed, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
