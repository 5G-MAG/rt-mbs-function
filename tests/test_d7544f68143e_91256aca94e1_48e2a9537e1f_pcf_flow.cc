/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the order of the steps with the PCF, the BSF and the MB-SMF for an MBS Session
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

/* Cases d7544f68143e (creation with PCC), 91256aca94e1 (update with PCC), 48e2a9537e1f (modification of the policy association), and the steps of
 * 8eb748cbb1ae and 1eeacae98e22 that follow the decision to interact.
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “If the NEF/MBSF decided to interact with the PCF, steps 11 to 19 are performed, and in step 20 the MBS Service Information is not provided to the MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “[Conditional] If the NEF/MBSF did not receive an MBS Session ID from the AF in step 8, the NEF/MBSF sends an Nmbsmf_TMGI_Allocate Request (1) message to the MB-SMF and the MB-SMF allocates a TMGI and returns the TMGI to the NEF/MBSF via the Nmbsmf_TMGI_Allocate response (TMGI, expiration time).”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “[Conditional] If the NEF/MBSF receives the Request for location-dependent session from the AF and if there is a need to select the same PCF for the location dependent MBS Sessions, the NEF/MBSF first uses the BSF Discovery service to discover whether there is a PCF serving the MBS session with the MBS Session ID by using Nbsf_management_Discovery operation. If there is a PCF registered for the MBS Session ID, the NEF/MBSF interacts with that PCF and skips the following step 13.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “[Conditional] If step 12 was not executed or the interaction with the BSF revealed that no PCF is registered for the MBS Session ID, the NEF/MBSF discovers the PCF candidates by interacting with the NRF and selects a PCF, possibly based on MBS service area.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “For location dependent MBS service, the AF/NEF/MBSF also includes Area Session Policy ID (which is assigned by the PCF in step 18) to the MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “If the AF/NEF/MBSF does not include Area Session policy ID, (i.e. the AF/NEF/MBSF has not interacted with PCF), the MB-SMF uses its assigned Area Session ID as Area Session Policy ID.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.7: “For the interaction with the PCF in this procedure, the NEF/MBSF applies the same decision that was taken in step 10 in Figure 7.1.1.3-1 during the MBS Session Creation with PCC procedure unless the MBS session update only relates to an activation or deactivation of the MBS session and/or an MBS service area update and thus no PCF interactions are required.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.7: “If the NEF/MBSF has decided to interact with the PCF and thus provided the updated MBS Service Information to the PCF in step 4, the updated MBS Service Information is not forwarded. The NEF/MBSF forwards the indication that the PCF has to be contacted, if received from the PCF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.5: “The NEF/MBSF sends an Npcf_MBSPolicyAuthorization_Delete Request to the PCF that handles the MBS Session.”
 *
 * TS 29.513 V19.7.0 clause 5.7.2: “If the AF requests for a location-dependent session and if there is a need to select the same PCF for the location dependent MBS Sessions, the NEF/MBSF checks whether there is already a PCF serving the MBS session by invoking Nbsf_Management_Discovery service by sending an HTTP GET request to the resource "PCF for an MBS Session Bindings" in order to discover whether there is a PCF serving the MBS session with the MBS session ID as described in 3GPP TS 29.521 [22].”
 *
 * TS 29.513 V19.7.0 clause 5.7.3.2: “If no interaction is required, steps 2-4 are skipped.”
 *
 * pcfflow::Context runs these steps against a Transport that the test replaces, so the order of the requests and what each answer leads to are exercised
 * without a PCF, a BSF, an NRF or an MB-SMF. */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "PcfFlow.hh"

namespace pcfflow = com::fiveg_mag::ref_tools::mbsf::pcfflow;
namespace pcfrules = com::fiveg_mag::ref_tools::mbsf::pcfrules;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/** A transport that only records what it was asked to send. */
class FakeTransport : public pcfflow::Transport {
public:
    std::vector<std::string> calls;
    std::optional<std::string> lastPcf;
    std::string lastBody;
    std::string lastContext;
    std::string lastBsfSession;

    void tmgiAllocate() override { calls.push_back("tmgi"); }
    void bsfBinding(const std::string &id) override { calls.push_back("bsf"); lastBsfSession = id; }
    void pcfCreate(const std::optional<std::string> &pcf, const std::string &body) override
    {
        calls.push_back("create");
        lastPcf = pcf;
        lastBody = body;
    }
    void pcfPatch(const std::string &context_id, const std::string &body) override
    {
        calls.push_back("patch");
        lastContext = context_id;
        lastBody = body;
    }
    void pcfDelete(const std::string &context_id) override
    {
        calls.push_back("delete");
        lastContext = context_id;
    }
    std::string trace() const
    {
        std::string out;
        for (const std::string &call : calls) out += (out.empty() ? "" : ",") + call;
        return out;
    }
};

static const char *const SESSION_ID = "{\"tmgi\":{\"mbsServiceId\":\"000001\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}}";
static const char *const ALLOCATED_ID = "{\"tmgi\":{\"mbsServiceId\":\"000002\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}}";
static const char *const SERV_INFO = "{\"mbsSessionAmbr\":\"2 Mbps\"}";
static const char *const LOCATION = "http://pcf.example/npcf-mbspolicyauth/v1/contexts/ctx-1";

static pcfflow::CreateInput input(const std::string &session_id, bool location_dependent)
{
    pcfflow::CreateInput in;
    in.mbsSessionId = session_id;
    in.mbsServInfo = SERV_INFO;
    in.locationDependent = location_dependent;
    return in;
}

int main()
{
    /* The context is created with the MBS session identifier and the MBS Service Information, and the PCF is the one that the NRF gives. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, false), [&](const pcfflow::CreateResult &r) { result = r; });
        CHECK(tx.trace() == "create", "an MBS session of a service that is not location dependent, with an identifier, goes straight to the PCF");
        CHECK(!tx.lastPcf.has_value(), "the PCF is discovered at the NRF where no BSF named it");
        CHECK(pcfrules::text(cJSON_Parse(tx.lastBody.c_str())).find("mbsServInfo") != std::string::npos, "the MBS Service Information goes to the PCF");
        CHECK(ctx.busy() && !result.has_value(), "the creation waits for the answer of the PCF");
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        CHECK(result.has_value() && result->ok, "the creation succeeded");
        CHECK(result.has_value() && result->mbsSessionId == SESSION_ID, "the MBS session identifier is the one of the Application Provider");
        CHECK(result.has_value() && !result->areaSessionPolicyId.has_value(), "no Area Session Policy ID for a session that is not location dependent");
        CHECK(ctx.established() && !ctx.busy(), "the context exists at the PCF and nothing waits");
    }

    /* The Application Provider gave no MBS session identifier: the TMGI is allocated first. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input("", false), [&](const pcfflow::CreateResult &r) { result = r; });
        CHECK(tx.trace() == "tmgi", "without an MBS session identifier the TMGI is allocated before the PCF is contacted");
        ctx.tmgiAllocated(std::string(ALLOCATED_ID));
        CHECK(tx.trace() == "tmgi,create", "the PCF is contacted once the TMGI is allocated");
        CHECK(tx.lastBody.find("000002") != std::string::npos, "the context is created for the TMGI that was allocated");
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        CHECK(result.has_value() && result->ok && result->mbsSessionId == ALLOCATED_ID, "the result carries the TMGI that was allocated");
    }

    /* The TMGI cannot be allocated: nothing goes to the PCF. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input("", true), [&](const pcfflow::CreateResult &r) { result = r; });
        ctx.tmgiAllocated(std::nullopt);
        CHECK(tx.trace() == "tmgi", "a TMGI that is not allocated stops the creation before the BSF and the PCF");
        CHECK(result.has_value() && !result->ok && result->tmgiAllocationFailed, "the creation failed for the TMGI");
        CHECK(!ctx.busy() && !ctx.established(), "nothing waits and no context exists");
    }

    /* A location dependent MBS session: the BSF is asked first, and the PCF that it names serves the session. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, true), [&](const pcfflow::CreateResult &r) { result = r; });
        CHECK(tx.trace() == "bsf", "a location dependent MBS session asks the BSF for the PCF of the MBS session first");
        CHECK(tx.lastBsfSession == SESSION_ID, "the BSF is asked for the MBS session identifier");
        ctx.bindingAnswered(200, "[{\"mbsSessionId\":{},\"pcfId\":\"pcf-1\"}]");
        CHECK(tx.trace() == "bsf,create", "the PCF is contacted after the BSF answered");
        CHECK(tx.lastPcf.has_value() && *tx.lastPcf == "pcf-1", "the PCF is the one that the BSF named");
        CHECK(tx.lastBody.find("\"reqForLocDepMbs\":true") != std::string::npos, "the request says that the MBS session is location dependent");
        ctx.createAnswered(201, std::string(LOCATION), "{\"areaSessPolId\":7}");
        CHECK(result.has_value() && result->ok, "the creation succeeded");
        CHECK(result.has_value() && result->areaSessionPolicyId.has_value() && *result->areaSessionPolicyId == 7,
              "the Area Session Policy ID of the PCF goes to the MB-SMF");
    }

    /* A location dependent MBS session that no PCF serves yet: the NRF gives the PCF. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, true), [&](const pcfflow::CreateResult &r) { result = r; });
        ctx.bindingAnswered(200, "[]");
        CHECK(tx.trace() == "bsf,create" && !tx.lastPcf.has_value(), "an empty array from the BSF leaves the choice of the PCF to the NRF");
        ctx.createAnswered(201, std::string(LOCATION), "{\"areaSessPolId\":9}");
        CHECK(result.has_value() && result->ok && result->areaSessionPolicyId.value_or(0) == 9, "the creation succeeded with the Area Session Policy ID");
    }

    /* A BSF that does not answer does not stop the MBS session: the PCF is discovered as for a session that no PCF serves yet (an assumption: the text
       gives no case for a BSF that fails). */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, true), [&](const pcfflow::CreateResult &r) { result = r; });
        ctx.bindingAnswered(0, "");
        CHECK(tx.trace() == "bsf,create" && !tx.lastPcf.has_value(), "a BSF that does not answer leaves the choice of the PCF to the NRF");
    }

    /* A location dependent session whose PCF assigned no Area Session Policy ID: the MB-SMF uses its own. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, true), [&](const pcfflow::CreateResult &r) { result = r; });
        ctx.bindingAnswered(200, "[]");
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        CHECK(result.has_value() && result->ok && !result->areaSessionPolicyId.has_value(), "no Area Session Policy ID is passed on where the PCF assigned none");
    }

    /* The PCF refuses the creation: the cause is passed on and no context exists. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::CreateResult> result;
        ctx.create(input(SESSION_ID, false), [&](const pcfflow::CreateResult &r) { result = r; });
        ctx.createAnswered(403, std::nullopt, "{\"cause\":\"MBS_SERVICE_INFO_NOT_AUTHORIZED\"}");
        CHECK(result.has_value() && !result->ok && result->status == 403, "a refusal of the PCF fails the creation");
        CHECK(result.has_value() && result->cause.value_or("") == "MBS_SERVICE_INFO_NOT_AUTHORIZED", "the cause of the PCF is passed on");
        CHECK(!ctx.established(), "a refused creation leaves no context");
    }

    /* The modification: PATCH of the context that the creation made. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        ctx.create(input(SESSION_ID, false), [](const pcfflow::CreateResult &) {});
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        tx.calls.clear();

        std::optional<pcfflow::UpdateResult> result;
        ctx.update("{\"mbsSessionAmbr\":\"4 Mbps\"}", [&](const pcfflow::UpdateResult &r) { result = r; });
        CHECK(tx.trace() == "patch" && tx.lastContext == "ctx-1", "the modified MBS Service Information is patched into the context that was created");
        CHECK(tx.lastBody == "{\"mbsServInfo\":{\"mbsSessionAmbr\":\"4 Mbps\"}}", "the patch carries the modified MBS Service Information");
        ctx.patchAnswered(200, "{\"contactPcfInd\":true}");
        CHECK(result.has_value() && result->ok && result->contactPcfInd, "the indication that the PCF has to be contacted comes from the PCF");

        result.reset();
        ctx.update("{\"mbsSessionAmbr\":\"6 Mbps\"}", [&](const pcfflow::UpdateResult &r) { result = r; });
        ctx.patchAnswered(204, "");
        CHECK(result.has_value() && result->ok && !result->contactPcfInd, "a 204 says that the PCF does not have to be contacted");

        result.reset();
        ctx.update("{\"mbsSessionAmbr\":\"8 Mbps\"}", [&](const pcfflow::UpdateResult &r) { result = r; });
        ctx.patchAnswered(404, "{\"cause\":\"MBS_SESSION_POL_AUTH_CTXT_NOT_FOUND\"}");
        CHECK(result.has_value() && !result->ok && result->status == 404, "a context that the PCF does not know fails the modification");
        CHECK(result.has_value() && result->cause.value_or("") == "MBS_SESSION_POL_AUTH_CTXT_NOT_FOUND", "the cause of the PCF is passed on");
    }

    /* There is no context to modify where the creation did not interact with the PCF. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<pcfflow::UpdateResult> result;
        ctx.update(SERV_INFO, [&](const pcfflow::UpdateResult &r) { result = r; });
        CHECK(tx.calls.empty(), "nothing is sent where no context exists");
        CHECK(result.has_value() && !result->ok, "the modification of a context that does not exist fails");
    }

    /* The deletion: DELETE of the context at the PCF that holds it. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        ctx.create(input(SESSION_ID, false), [](const pcfflow::CreateResult &) {});
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        tx.calls.clear();

        std::optional<bool> deleted;
        ctx.release([&](bool ok) { deleted = ok; });
        CHECK(tx.trace() == "delete" && tx.lastContext == "ctx-1", "the context is deleted at the PCF");
        ctx.deleteAnswered(500);
        CHECK(deleted.has_value() && !*deleted && ctx.established(), "a PCF that fails the deletion leaves the context for another attempt");

        deleted.reset();
        ctx.release([&](bool ok) { deleted = ok; });
        ctx.deleteAnswered(204);
        CHECK(deleted.has_value() && *deleted && !ctx.established(), "a 204 deletes the context");

        FakeTransport tx2;
        pcfflow::Context gone(tx2);
        gone.create(input(SESSION_ID, false), [](const pcfflow::CreateResult &) {});
        gone.createAnswered(201, std::string(LOCATION), "{}");
        deleted.reset();
        gone.release([&](bool ok) { deleted = ok; });
        gone.deleteAnswered(404);
        CHECK(deleted.has_value() && *deleted && !gone.established(), "a context that the PCF no longer has is as good as deleted");
    }

    /* There is no context to delete where the creation did not interact with the PCF. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        std::optional<bool> deleted;
        ctx.release([&](bool ok) { deleted = ok; });
        CHECK(tx.calls.empty() && deleted.has_value() && *deleted, "an MBS session without a context deletes nothing and is done");
    }

    /* An answer that nothing waits for is ignored. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        ctx.createAnswered(201, std::string(LOCATION), "{}");
        ctx.patchAnswered(200, "{}");
        ctx.deleteAnswered(204);
        CHECK(!ctx.established() && !ctx.busy(), "answers that nothing waits for change nothing");
    }

    /* Which updates go to the PCF. */
    CHECK(pcfrules::updateGoesToPcf(true, true), "an update that changes the MBS Service Information goes to the PCF where the creation interacted with it");
    CHECK(!pcfrules::updateGoesToPcf(true, false), "an update of the activation or of the MBS service area only needs no PCF interaction");
    CHECK(!pcfrules::updateGoesToPcf(false, true), "an update goes to no PCF where the creation did not interact with it");

    std::printf("Test: PCF flow Pass: %zu Fail: %zu\n", total - failed, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
