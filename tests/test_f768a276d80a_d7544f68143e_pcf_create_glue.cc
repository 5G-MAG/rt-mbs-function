/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the creation of the MBS Application Session Context at the PCF for an MBS Session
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

/* Cases f768a276d80a (the POST of the MBS Application Session Context with the MbsAppSessionCtxt), d7544f68143e (the MBSF decides, from its configuration, to
 * interact with the PCF at the creation of an MBS Session), d957f8104333 (the creation uses the BSF and the binding it gives) and d743edf18cff (a refusal of
 * the PCF is the policy control failure of the Distribution Session).
 *
 * TS 29.537 V19.4.0 clause 5.3.2.2.2: “the MBS session identifier, within the "mbsSessionId" attribute;”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “The NEF/MBSF may optionally, based on local configuration, decide to interact with the PCF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “If the NEF/MBSF decided to interact with the PCF, steps 11 to 19 are performed, and in step 20 the MBS Service Information is not provided to the MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “For location dependent MBS service, the AF/NEF/MBSF also includes Area Session Policy ID (which is assigned by the PCF in step 18) to the MB-SMF.”
 *
 * TS 29.580 V19.6.0 clause 6.2.6.3.4: “Indicates that the MBS Distribution Session could not be started because of a policy authorization/control failure or rejection.”
 *
 * Cases 20228ae1721e, 48e2a9537e1f and 91256aca94e1 (the modification of the context) and d4783e11850c (its deletion):
 *
 * TS 29.537 V19.4.0 clause 5.3.2.3.2: “In order to request the modification of an existing MBS Application Session Context, the NF service consumer (e.g., AF, NEF, MBSF) shall send an HTTP PATCH request to the PCF, targeting the URI of the corresponding "Individual MBS Application Session Context" resource”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.7: “If the NEF/MBSF decided to interact with the PCF, steps 4 to 6 are performed and in step 7 an indication that the PCF has to be contacted is provided, and MBS Service Information is not provided to the MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.7: “If the NEF/MBSF has decided not to interact with the PCF, the NEF/MBSF send the indication that the PCF has to be contacted, in addition.”
 *
 * TS 29.537 V19.4.0 clause 5.3.2.4.2: “In order to request the deletion of an existing MBS Application Session Context, the NF service consumer (e.g. AF, NEF, MBSF) shall send an HTTP DELETE request to the PCF targeting the URI of the corresponding "Individual MBS Application Session Context" resource.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.5: “If the NEF/MBSF decided to interact with the PCF, steps 4 to 5 are performed.”
 *
 * The decisions of this file are the ones that MBSMFMBSSession and UserDataIngSession take between an MBS Session and pcfflow::Context, which orders the requests
 * (the test of the context, test_d7544f68143e_91256aca94e1_48e2a9537e1f_pcf_flow, covers the order).
 */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "PcfFlow.hh"
#include "PcfGlueRules.hh"
#include "PcfRules.hh"

namespace pcfflow = com::fiveg_mag::ref_tools::mbsf::pcfflow;
namespace pcfglue = com::fiveg_mag::ref_tools::mbsf::pcfglue;
namespace pcfrules = com::fiveg_mag::ref_tools::mbsf::pcfrules;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string member(const std::string &json, const char *name)
{
    cJSON *doc = cJSON_Parse(json.c_str());
    std::string result(pcfrules::text(cJSON_GetObjectItemCaseSensitive(doc, name)));
    cJSON_Delete(doc);
    return result;
}

/** A Transport that records what the context asks, and answers nothing: the test answers by hand. */
class RecordingTransport : public pcfflow::Transport {
public:
    std::vector<std::string> calls;
    std::string bsfSessionId, createBody;
    void tmgiAllocate() override { calls.push_back("tmgi"); }
    void bsfBinding(const std::string &id) override { calls.push_back("bsf"); bsfSessionId = id; }
    void pcfCreate(const std::optional<std::string> &pcf, const std::string &body) override
    {
        calls.push_back(pcf ? "create@" + *pcf : "create");
        createBody = body;
    }
    void pcfPatch(const std::string &, const std::string &) override { calls.push_back("patch"); }
    void pcfDelete(const std::string &) override { calls.push_back("delete"); }
};

int main()
{
    /* The identifier that the Application Provider gave, with the TMGI that the MB-SMF allocated for the session. */
    const std::string ssm_only("{\"ssm\":{\"sourceIpAddr\":{\"ipv4Addr\":\"10.0.0.1\"},\"destIpAddr\":{\"ipv4Addr\":\"232.1.1.1\"}}}");
    const pcfglue::Tmgi tmgi{"00000a", "001", "01"};

    CHECK(pcfglue::mbsSessionIdText("", std::nullopt).empty(), "no identifier and no TMGI is no MbsSessionId");

    const std::string only_tmgi(pcfglue::mbsSessionIdText("", tmgi));
    CHECK(member(only_tmgi, "tmgi") == "{\"mbsServiceId\":\"00000a\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}",
          "a TMGI that the MB-SMF allocated is the tmgi of the MbsSessionId, with its PLMN");
    CHECK(member(only_tmgi, "ssm").empty(), "the MbsSessionId of an allocated TMGI has no ssm");

    const std::string both(pcfglue::mbsSessionIdText(ssm_only, tmgi));
    CHECK(member(both, "ssm") == member(ssm_only, "ssm"), "the ssm that the Application Provider gave stays in the MbsSessionId");
    CHECK(!member(both, "tmgi").empty(), "the allocated TMGI is added to the ssm of a location dependent session");

    CHECK(pcfglue::mbsSessionIdText(ssm_only, std::nullopt) == pcfrules::text(cJSON_Parse(ssm_only.c_str())),
          "an identifier without an allocation is given as it was");

    const std::string given_tmgi("{\"tmgi\":{\"mbsServiceId\":\"00000b\",\"plmnId\":{\"mcc\":\"310\",\"mnc\":\"260\"}}}");
    CHECK(member(pcfglue::mbsSessionIdText(given_tmgi, std::nullopt), "tmgi") == member(given_tmgi, "tmgi"),
          "a TMGI that the Application Provider gave is given as it was");

    CHECK(pcfglue::mbsSessionIdText("not json", std::nullopt).empty(), "text that is not an object is no identifier");

    /* What the context is created with. */
    const pcfflow::CreateInput input(pcfglue::createInput(ssm_only, tmgi, "{\"mbsSessionAmbr\":\"10 Mbps\"}", true, false));
    CHECK(member(input.mbsSessionId, "tmgi") != "" && member(input.mbsSessionId, "ssm") != "", "the context is created for the identifier with the TMGI");
    CHECK(input.mbsServInfo == "{\"mbsSessionAmbr\":\"10 Mbps\"}", "the MBS Service Information is the one of the Distribution Session");
    CHECK(input.locationDependent, "a location dependent session says so");
    CHECK(!input.lookupBinding, "a deployment with a single PCF does not ask the BSF");

    /* The creation of the context through pcfflow::Context, as it is for a location dependent session whose BSF gives a PCF. */
    {
        RecordingTransport transport;
        pcfflow::Context context(transport);
        pcfflow::CreateResult outcome;
        bool done = false;
        context.create(pcfglue::createInput(ssm_only, tmgi, "{\"mbsSessionAmbr\":\"10 Mbps\"}", true, true),
                       [&](const pcfflow::CreateResult &r) { outcome = r; done = true; });
        CHECK(transport.calls == std::vector<std::string>{"bsf"}, "a location dependent session asks the BSF first");
        CHECK(member(transport.bsfSessionId, "tmgi") != "", "the BSF is asked for the MBS session with the allocated TMGI");
        context.bindingAnswered(200, "[{\"pcfId\":\"54804518-4191-46b3-955c-ac631f953ed8\",\"bindLevel\":\"NF_INSTANCE\"}]");
        CHECK(transport.calls.back() == "create@54804518-4191-46b3-955c-ac631f953ed8", "the context is created at the PCF that the BSF names");
        CHECK(context.routingBinding().has_value() && *context.routingBinding() == "bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed8",
              "the requests to that PCF carry the binding indication of the BSF");
        CHECK(member(transport.createBody, "reqForLocDepMbs") == "true", "the context asks for an Area Session Policy ID");
        context.createAnswered(201, "http://pcf/npcf-mbspolicyauth/v1/contexts/ctx1", "{\"areaSessPolId\":7}");
        CHECK(done && outcome.ok && outcome.areaSessionPolicyId == std::optional<uint16_t>(7), "the Area Session Policy ID of the PCF is the outcome");
    }

    /* The modification and the deletion of the context that the creation made. */
    {
        RecordingTransport transport;
        pcfflow::Context context(transport);
        pcfflow::UpdateResult modified;
        bool deleted = false, deletion_done = false;
        context.update("{\"mbsSessionAmbr\":\"20 Mbps\"}", [&](const pcfflow::UpdateResult &r) { modified = r; });
        CHECK(transport.calls.empty() && !modified.ok, "a session that has no context at the PCF has nothing to modify there");

        context.create(pcfglue::createInput(ssm_only, tmgi, "{\"mbsSessionAmbr\":\"10 Mbps\"}", false, true), [&](const pcfflow::CreateResult &) {});
        CHECK(transport.calls == std::vector<std::string>{"create"}, "a session that is not location dependent does not ask the BSF");
        context.createAnswered(201, "http://pcf/npcf-mbspolicyauth/v1/contexts/ctx7", "{}");
        CHECK(context.contextId() == "ctx7", "the context is known by the identifier of the Location of the PCF");

        context.update("{\"mbsSessionAmbr\":\"20 Mbps\"}", [&](const pcfflow::UpdateResult &r) { modified = r; });
        CHECK(transport.calls.back() == "patch", "the modified MBS Service Information goes to the PCF in a PATCH of the context");
        context.patchAnswered(200, "{\"contactPcfInd\":true}");
        CHECK(modified.ok && modified.contactPcfInd, "the PCF's indication that it has to be contacted is the outcome, for the MB-SMF to be told");

        context.update("{\"mbsSessionAmbr\":\"30 Mbps\"}", [&](const pcfflow::UpdateResult &r) { modified = r; });
        context.patchAnswered(403, "{\"cause\":\"MBS_SERVICE_INFO_NOT_AUTHORIZED\"}");
        CHECK(!modified.ok && modified.status == 403 && modified.cause == std::optional<std::string>("MBS_SERVICE_INFO_NOT_AUTHORIZED"),
              "a modification that the PCF refuses is refused with its cause");

        context.release([&](bool d) { deleted = d; deletion_done = true; });
        CHECK(transport.calls.back() == "delete", "the release of the session deletes the context at the PCF");
        context.deleteAnswered(204);
        CHECK(deletion_done && deleted && !context.established(), "the context is gone once the PCF has answered 204");

        RecordingTransport none;
        pcfflow::Context never(none);
        bool none_done = false;
        never.release([&](bool d) { none_done = d; });
        CHECK(none.calls.empty() && none_done, "a session whose context was never created has nothing to delete");
    }

    /* The MB-SMF is given what the PCF is not given in its place. */
    CHECK(pcfglue::tmgiBeforeContext(true, true), "interacting with the PCF, the TMGI is allocated before the context");
    CHECK(!pcfglue::tmgiBeforeContext(true, false), "no TMGI is allocated where none is wanted");
    CHECK(!pcfglue::tmgiBeforeContext(false, true), "not interacting with the PCF leaves the allocation as it is configured");
    CHECK(!pcfglue::serviceInfoToMbsmf(true), "after the PCF the MB-SMF is not given the MBS Service Information");
    CHECK(pcfglue::serviceInfoToMbsmf(false), "without the PCF the MB-SMF is given the MBS Service Information");
    CHECK(pcfglue::areaSessionPolicyForMbsmf(true, 7) == std::optional<uint16_t>(7), "a location dependent session gives the MB-SMF the Area Session Policy ID");
    CHECK(!pcfglue::areaSessionPolicyForMbsmf(false, 7).has_value(), "a session that is not location dependent gives it none");
    CHECK(!pcfglue::areaSessionPolicyForMbsmf(true, std::nullopt).has_value(), "no ID assigned is none given, the MB-SMF uses its Area Session ID");

    /* The indication that the PCF has to be contacted, which the update to the MB-SMF carries. */
    CHECK(pcfglue::contactPcfIndication(true, true, false, true), "after the PCF the MB-SMF is told to contact it where the PCF said so");
    CHECK(!pcfglue::contactPcfIndication(true, false, true, true), "and not where the PCF did not, whatever the MBSF's own configuration is");
    CHECK(pcfglue::contactPcfIndication(false, false, true, true), "without the PCF the MBSF gives the indication with an update of the MBS Service Information");
    CHECK(!pcfglue::contactPcfIndication(false, false, true, false), "not with an update that leaves the MBS Service Information as it was");
    CHECK(!pcfglue::contactPcfIndication(false, false, false, true), "not where no dynamic PCC is deployed, which is how the MBSF has always behaved");

    /* The refusal of the PCF. */
    const auto refused = pcfglue::refusalDetails(403, std::string("MBS_SERVICE_INFO_NOT_AUTHORIZED"));
    CHECK(refused && member(*refused, "cause") == "\"MBS_SERVICE_INFO_NOT_AUTHORIZED\"" && member(*refused, "status") == "403",
          "the cause and the status of the PCF are kept");
    CHECK(!pcfglue::refusalDetails(0, std::nullopt).has_value(), "a PCF that did not answer gives no details");
    const auto no_cause = pcfglue::refusalDetails(500, std::nullopt);
    CHECK(no_cause && member(*no_cause, "cause").empty() && member(*no_cause, "status") == "500", "a status without a cause is kept without one");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
