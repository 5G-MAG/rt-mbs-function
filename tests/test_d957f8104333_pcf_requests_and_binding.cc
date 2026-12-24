/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the requests to the BSF and the PCF, and the SBA binding indication of the BSF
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

/* Case d957f8104333 (the PCF set or instance identifier of the BSF binding is the SBA binding indication of the requests to the PCF), and the requests
 * that carry it: the Nbsf_Management_Discovery of the PCF for an MBS Session and the Npcf_MBSPolicyAuthorization operations that the MBSF sends.
 *
 * TS 29.513 V19.7.0 clause 8.6.2.2: “If the NF received a PCF set ID or a PCF instance ID with a level of SBA binding as result of the Nbsf management service registration or discovery service operations, it should use that information as NF set level or NF instance level SBA Binding Indication to route requests to the PCF.”
 *
 * The indication is the 3gpp-Sbi-Routing-Binding header of the request, whose binding level is the one that the binding names (bindLevel NF_SET or
 * NF_INSTANCE, TS 29.521 V19.7.0 clause 5.6.2.15), written as in TS 29.500 V19.7.1 clause 5.2.3.2.5:
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.5: “nfinst (NF instance): indicates an NF Instance ID, as defined in clause 5.2.2.2.2 in TS 29.510 [8]. This parameter shall be present if the binding level is set to "nf-instance", or if the binding level is set to "nfservice-instance" and the nfserviceset parameter is not included.”
 *
 * The requests are those of the resources of the two services:
 *
 * TS 29.521 V19.7.0 clause 4.2.4.4: “The NF service consumer shall send for this purpose an HTTP GET request targeting the "PCF for an MBS Session Bindings" resource URI, i.e. "{apiRoot}/nbsf-management/<apiVersion>/pcf-mbs-bindings", which shall include the following query parameters:”
 *
 * TS 29.537 V19.4.0 clause 6.2.3.2.2: “Resource URI: {apiRoot}/npcf-mbspolicyauth/<apiVersion>/contexts”
 *
 * TS 29.537 V19.4.0 clause 6.2.3.3.2: “Resource URI: {apiRoot}/npcf-mbspolicyauth/<apiVersion>/contexts/{contextId}”
 *
 * TS 29.537 V19.4.0 clause 6.2.2.2.2: “JSON object used in the HTTP PATCH request shall be encoded according to "JSON Merge Patch" and shall be signalled by the content type "application/merge-patch+json", as defined in IETF RFC 7396 [22].”
 */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "PcfFlow.hh"
#include "PcfRules.hh"

namespace pcfflow = com::fiveg_mag::ref_tools::mbsf::pcfflow;
namespace pcfrules = com::fiveg_mag::ref_tools::mbsf::pcfrules;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static const char *const PCF_ID = "54804518-4191-46b3-955c-ac631f953ed8";
static const char *const SET_ID = "set1.pcfset.5gc.mnc012.mcc345";

static std::string answer(const char *level, bool with_id, bool with_set)
{
    std::string binding("[{\"mbsSessionId\":{\"tmgi\":{\"mbsServiceId\":\"000001\"}},\"pcfFqdn\":\"pcf.example\"");
    if (with_id) binding += std::string(",\"pcfId\":\"") + PCF_ID + "\"";
    if (with_set) binding += std::string(",\"pcfSetId\":\"") + SET_ID + "\"";
    if (level) binding += std::string(",\"bindLevel\":\"") + level + "\"";
    return binding + "}]";
}

class FakeTransport : public pcfflow::Transport {
public:
    std::vector<std::string> calls;
    void tmgiAllocate() override { calls.push_back("tmgi"); }
    void bsfBinding(const std::string &) override { calls.push_back("bsf"); }
    void pcfCreate(const std::optional<std::string> &, const std::string &) override { calls.push_back("create"); }
    void pcfPatch(const std::string &, const std::string &) override { calls.push_back("patch"); }
    void pcfDelete(const std::string &) override { calls.push_back("delete"); }
};

int main()
{
    /* The binding level and the identifiers it needs give the indication. */
    CHECK(pcfrules::routingBinding(answer("NF_INSTANCE", true, false)) ==
              std::optional<std::string>(std::string("bl=nf-instance; nfinst=") + PCF_ID),
          "an instance level binding is the nf-instance level with the instance identifier");
    CHECK(pcfrules::routingBinding(answer("NF_INSTANCE", true, true)) ==
              std::optional<std::string>(std::string("bl=nf-instance; nfinst=") + PCF_ID + "; nfset=" + SET_ID),
          "an instance level binding with a set names the set too");
    CHECK(pcfrules::routingBinding(answer("NF_SET", true, true)) == std::optional<std::string>(std::string("bl=nf-set; nfset=") + SET_ID),
          "a set level binding is the nf-set level with the set identifier");
    CHECK(!pcfrules::routingBinding(answer("NF_SET", true, false)), "a set level binding with no set identifier gives no indication");
    CHECK(!pcfrules::routingBinding(answer("NF_INSTANCE", false, true)), "an instance level binding with no instance identifier gives no indication");
    CHECK(!pcfrules::routingBinding(answer(nullptr, true, true)), "a binding with no level gives no indication");
    CHECK(!pcfrules::routingBinding(answer("NF_SERVICE_SET", true, true)), "a level that the BSF does not give for an MBS session gives no indication");
    CHECK(!pcfrules::routingBinding("[]"), "no binding gives no indication");
    CHECK(!pcfrules::routingBinding("not json"), "an answer that cannot be read gives no indication");
    CHECK(!pcfrules::routingBinding("[{\"pcfId\":\"a b\",\"bindLevel\":\"NF_INSTANCE\"}]"),
          "an identifier that is not a token of a header value gives no indication");

    /* The BSF is asked by a GET of the bindings with the MBS Session identifier as the query parameter. */
    {
        const pcfrules::Request request(pcfrules::bsfDiscovery("{\"tmgi\":{\"mbsServiceId\":\"000001\"}}"));
        CHECK(request.target == pcfrules::Target::BSF, "the discovery goes to the BSF");
        CHECK(request.method == "GET", "the discovery is a GET");
        CHECK(request.components.size() == 1 && request.components[0] == "pcf-mbs-bindings", "the resource is pcf-mbs-bindings");
        CHECK(request.mbsSessionIdParam == "{\"tmgi\":{\"mbsServiceId\":\"000001\"}}", "the mbs-session-id query parameter is the MBS Session identifier");
        CHECK(request.body.empty() && request.contentType.empty(), "the discovery has no content");
    }

    /* The context is created by a POST of the MbsAppSessionCtxt to the collection, to the PCF the BSF named or to one that the NRF gives. */
    {
        const pcfrules::Request request(pcfrules::createContext("{\"mbsSessionId\":{}}", "bl=nf-set; nfset=s", std::string(PCF_ID)));
        CHECK(request.target == pcfrules::Target::PCF, "the creation goes to the PCF");
        CHECK(request.method == "POST", "the creation is a POST");
        CHECK(request.components.size() == 1 && request.components[0] == "contexts", "the collection is contexts");
        CHECK(request.contentType == "application/json", "the creation is JSON");
        CHECK(request.body == "{\"mbsSessionId\":{}}", "the body is the MbsAppSessionCtxt");
        CHECK(request.routingBinding == "bl=nf-set; nfset=s", "the creation carries the binding indication");
        CHECK(request.targetNfInstanceId == std::optional<std::string>(PCF_ID), "the creation goes to the PCF instance that the BSF named");
    }
    {
        const pcfrules::Request request(pcfrules::createContext("{}", "", std::nullopt));
        CHECK(request.routingBinding.empty() && !request.targetNfInstanceId, "with no binding the creation names neither an indication nor an instance");
    }

    /* The modification is a PATCH of the individual context, a JSON Merge Patch. */
    {
        const pcfrules::Request request(pcfrules::patchContext("ctx-1", "{\"mbsServInfo\":{}}", "bl=nf-instance; nfinst=x"));
        CHECK(request.method == "PATCH", "the modification is a PATCH");
        CHECK(request.components.size() == 2 && request.components[0] == "contexts" && request.components[1] == "ctx-1",
              "the resource is contexts/{contextId}");
        CHECK(request.contentType == "application/merge-patch+json", "the modification is a JSON Merge Patch");
        CHECK(request.routingBinding == "bl=nf-instance; nfinst=x", "the modification carries the binding indication");
    }

    /* The deletion is a DELETE of the individual context with no content. */
    {
        const pcfrules::Request request(pcfrules::deleteContext("ctx-1", ""));
        CHECK(request.method == "DELETE", "the deletion is a DELETE");
        CHECK(request.components.size() == 2 && request.components[1] == "ctx-1", "the deletion names the context");
        CHECK(request.body.empty() && request.contentType.empty(), "the deletion has no content");
        CHECK(request.routingBinding.empty(), "with no binding the deletion carries no indication");
    }

    /* The flow keeps the indication that the BSF gave for every request that follows the discovery. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        pcfflow::CreateInput in;
        in.mbsSessionId = "{\"tmgi\":{\"mbsServiceId\":\"000001\"}}";
        in.locationDependent = true;
        ctx.create(in, [](const pcfflow::CreateResult &) {});
        CHECK(!ctx.routingBinding(), "the indication is not known before the BSF has answered");
        ctx.bindingAnswered(200, answer("NF_INSTANCE", true, true));
        CHECK(ctx.routingBinding() == std::optional<std::string>(std::string("bl=nf-instance; nfinst=") + PCF_ID + "; nfset=" + SET_ID),
              "the indication of the BSF answer is the one of the requests to the PCF");
    }
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        pcfflow::CreateInput in;
        in.mbsSessionId = "{\"tmgi\":{\"mbsServiceId\":\"000001\"}}";
        in.locationDependent = true;
        ctx.create(in, [](const pcfflow::CreateResult &) {});
        ctx.bindingAnswered(0, std::string());
        CHECK(!ctx.routingBinding(), "a BSF that does not answer gives no indication");
    }
    /* Where the operator has no BSF the discovery is left out. */
    {
        FakeTransport tx;
        pcfflow::Context ctx(tx);
        pcfflow::CreateInput in;
        in.mbsSessionId = "{\"tmgi\":{\"mbsServiceId\":\"000001\"}}";
        in.locationDependent = true;
        in.lookupBinding = false;
        ctx.create(in, [](const pcfflow::CreateResult &) {});
        CHECK(tx.calls.size() == 1 && tx.calls[0] == "create", "with the lookup of the binding off the PCF is not asked for at the BSF");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
