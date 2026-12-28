/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Binding Indication of the MBSTF is sent back as a Routing Binding Indication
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

/* Case dd7eba51b822, the mandatory HTTP custom headers of TS 29.500 that the MBSF supports. The part that is left after the headers are built and parsed is the Binding
 * Indication of the NF Service Producer, which the MBSF did store and send back for the PCF only.
 *
 * TS 29.580 V19.6.0 clause 6.1.2.3: the mandatory HTTP custom header fields specified in clause 5.2.3.2 of TS 29.500 shall be supported, which has the 3gpp-Sbi-Binding and the
 * 3gpp-Sbi-Routing-Binding headers, and of the two it is this that the MBSF as NF Service Consumer of the MBSTF has to do:
 *
 * TS 29.500 V19.7.1 clause 6.12.2: “The NF Service Consumer shall store the Binding Indication received from the NF Service Producer and include it in a 3gpp-Sbi-Routing-Binding header in subsequent related service requests targeting the NF Service Resource.”
 *
 * TS 29.500 V19.7.1 clause 6.12.2: “The Binding Indication can be part of an HTTP response with or without content, e.g. in a 204 No Content.”
 *
 * The test checks the reading of the header (the binding level and the parameters that the Routing Binding Indication has are kept, the ones that only the Binding Indication has
 * are not), what is kept for which resource, and that the requests that the MBSF builds for the MBSTF carry the header, built with the Nmb2Build builders of the daemon. It does not
 * start the daemon, which needs a live Open5GS; the call that keeps the Binding Indication of an answer is the one that the handler of the answers of the MBSTF makes. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Nmb2Build.hh"
#include "BindingIndicationRules.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace bi = com::fiveg_mag::ref_tools::mbsf::bindingindication;

/* Link seam, not test behaviour: Nmb2Build.o and UserDataIngSession.o refer to App (in the executable, not in libmbsf), a singleton that parses a
 * whole mbsf.yaml and opens the SBI sockets, and so is not constructed here. The builders that this test calls never reach App, and if one
 * did, the test would stop with abort(). */
#include "App.hh"
MBSF_NAMESPACE_START
const App &App::self() { std::fprintf(stderr, "App::self() reached\n"); std::abort(); }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { std::abort(); }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::abort(); }
MBSF_NAMESPACE_STOP

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string routing_binding_of(ogs_sbi_request_t *request)
{
    if (!request) return "<no request>";
    const char *value = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, OGS_SBI_CUSTOM_ROUTING_BINDING));
    return value ? std::string(value) : std::string();
}

static bool same(const std::optional<std::string> &value, const char *expected)
{
    return expected ? (value && *value == expected) : !value;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    /* the reading of the header of the answer */
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfset=set1.smfset.5gc.mnc012.mcc345"),
               "bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfset=set1.smfset.5gc.mnc012.mcc345"),
          "a binding to an NF instance, with its NF set, is given as it is");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=set1.mbstfset.5gc.mnc012.mcc345"), "bl=nf-set; nfset=set1.mbstfset.5gc.mnc012.mcc345"), "a binding to an NF set");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=set1; recoverytime=2026-12-28T10:00:00Z; group=g1; no-redundancy=true"), "bl=nf-set; nfset=set1"),
          "what only the Binding Indication has (recovery time, group, redundancy) is not in the Routing Binding Indication");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=other; scope=callback, bl=nf-instance; nfinst=i1"), "bl=nf-instance; nfinst=i1"),
          "an indication for callbacks is not the one for the resource, the next one is");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=s1; nfserviceset=ss1"), "bl=nfservice-instance; nfservinst=s1; nfserviceset=ss1"), "a binding to an NF service instance with its service set");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=s1"), nullptr), "an NF service instance with neither a service set nor an NF instance does not identify it");
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfset=set1"), nullptr), "the level nf-instance without nfinst is not used");
    CHECK(same(bi::routingBindingFrom("bl=somewhere; nfinst=i1"), nullptr), "an unknown binding level is not used");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=a b"), nullptr), "a value that is no token is not used");
    CHECK(same(bi::routingBindingFrom(""), nullptr), "an empty header gives nothing");

    /* what is kept for which resource */
    const std::string session("5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11"), other("0c3c1d0e-6a9b-4b61-9d0e-6b7a86a7d5f4");
    bi::Store &store = bi::mbstf();
    const std::string binding("bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfset=set1.mbstfset.5gc.mnc012.mcc345");
    store.noteAnswer("POST", {"dist-sessions"}, "http://127.0.0.1:7777/nmbstf-distsession/v1/dist-sessions/" + session, 201, binding.c_str());
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>(binding), "the binding of the answer to the creation is kept for the resource that the Location header names");
    CHECK(!store.routingBindingFor("dist-sessions/" + other), "and not for another");
    store.noteAnswer("PATCH", {"dist-sessions", other}, "", 400, binding.c_str());
    CHECK(!store.routingBindingFor("dist-sessions/" + other), "the binding of an answer that is an error is not kept");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 204, "bl=nf-set; nfset=set2");
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>("bl=nf-set; nfset=set2"), "the binding of an answer with no content (204) replaces the one that was kept");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 200, nullptr);
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>("bl=nf-set; nfset=set2"), "an answer with no binding leaves it");
    store.noteAnswer("POST", {"dist-sessions", session, "subscriptions"}, "/nmbstf-distsession/v1/dist-sessions/" + session + "/subscriptions/sub-1", 201, "bl=nf-set; nfset=set3");
    CHECK(store.routingBindingFor("dist-sessions/" + session + "/subscriptions/sub-1") == std::optional<std::string>("bl=nf-set; nfset=set3"), "the binding of the answer that creates a subscription is the one of the subscription");

    /* the requests that the MBSF builds for the MBSTF */
    mbsf::Nmb2Build::AsideArgs args;
    args.distSessionId = session;
    args.subscriptionId = "sub-1";
    args.expiryTime = "2099-01-01T00:00:00Z";
    ogs_sbi_request_t *retrieve = mbsf::Nmb2Build::buildNmb2DistSessionRetrieve(nullptr, &args);
    CHECK(routing_binding_of(retrieve) == "bl=nf-set; nfset=set2", "the Retrieve of the Distribution Session carries the binding that was kept for it, in a 3gpp-Sbi-Routing-Binding header");
    ogs_sbi_request_t *update = mbsf::Nmb2Build::buildNmb2DistSessionStatusUpdate(nullptr, &args);
    CHECK(routing_binding_of(update) == "bl=nf-set; nfset=set3", "the update of a subscription carries the one of the subscription");
    ogs_sbi_request_t *unsubscribe = mbsf::Nmb2Build::buildNmb2DistSessionStatusUnsubscribe(nullptr, &args);
    CHECK(routing_binding_of(unsubscribe) == "bl=nf-set; nfset=set3", "so does the StatusUnsubscribe");
    mbsf::Nmb2Build::AsideArgs unbound(args);
    unbound.distSessionId = other;
    ogs_sbi_request_t *retrieve_other = mbsf::Nmb2Build::buildNmb2DistSessionRetrieve(nullptr, &unbound);
    CHECK(routing_binding_of(retrieve_other).empty(), "a request about a resource that the MBSTF gave no binding for carries none");

    /* the resource is gone: the DELETE that answers 204 ends what was kept for it and for what is below it */
    store.noteAnswer("DELETE", {"dist-sessions", session}, "", 204, nullptr);
    ogs_sbi_request_t *after = mbsf::Nmb2Build::buildNmb2DistSessionRetrieve(nullptr, &args);
    CHECK(routing_binding_of(after).empty(), "after the Distribution Session is deleted a request carries none");
    CHECK(!store.routingBindingFor("dist-sessions/" + session + "/subscriptions/sub-1"), "and nothing is kept for its subscriptions");
    CHECK(store.size() == 0, "the store is empty");

    for (ogs_sbi_request_t *request : {retrieve, update, unsubscribe, retrieve_other, after}) if (request) ogs_sbi_request_free(request);

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
