/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the User-Agent header of the requests at Nmb2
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

/* Case 9ac1a99d79f7, the MBSF identifies itself to the MBSTF with a User-Agent header.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.2.2: “When invoking the Nmbstf service at reference point Nmb2, the MBSF identifies itself to the MBSTF using a User-Agent request header as specified in clauses 6.1.2.2.1 and 6.2.2.2.1 of TS 29.580 [17].”
 *
 * TS 29.500 V19.7.1 Table 5.2.2.2-1: “This header shall be mainly used to identify the NF type of the HTTP/2 client. This header should be included in every HTTP/2 request sent over any SBI;”
 *
 * The header is put on a request by the SBI client of Open5GS, from the NF type of the NF instance of the MBSF, which is MBSF. This test builds the requests that the
 * MBSF makes to the MBSTF with its own builders (Nmb2Build), and reads the header that the requests carry, which is what the MBSTF would be given. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "Nmb2Build.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;

/* Link seam, not test behaviour: Nmb2Build.o and UserDataIngSession.o refer to App (in the executable, not in libmbsf), a singleton that parses a
 * whole mbsf.yaml and opens the SBI sockets, and so is not constructed here. The three builders that this test calls never reach App, and if one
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

/* Whether the request has a User-Agent header that starts with the NF type of the MBSF. */
static bool starts_with_nf_type(ogs_sbi_request_t *request)
{
    if (!request) return false;
    const char *user_agent = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, OGS_SBI_USER_AGENT));
    return user_agent && std::strncmp(user_agent, "MBSF", 4) == 0 && (user_agent[4] == '\0' || user_agent[4] == '-');
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    /* ogs_sbi_build_request() reads the message duration, which Open5GS gives its default when it parses the local section of the configuration. */
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    mbsf::Nmb2Build::AsideArgs args;
    args.distSessionId = "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11";
    args.subscriptionId = "sub-1";
    args.expiryTime = "2099-01-01T00:00:00Z";

    ogs_sbi_request_t *retrieve = mbsf::Nmb2Build::buildNmb2DistSessionRetrieve(nullptr, &args);
    CHECK(retrieve != nullptr, "the Retrieve of a Distribution Session is built");
    CHECK(starts_with_nf_type(retrieve), "the Retrieve carries a User-Agent that starts with the NF type MBSF");

    ogs_sbi_request_t *update = mbsf::Nmb2Build::buildNmb2DistSessionStatusUpdate(nullptr, &args);
    CHECK(update != nullptr, "the update of a subscription is built");
    CHECK(starts_with_nf_type(update), "the update of a subscription carries it");

    ogs_sbi_request_t *unsubscribe = mbsf::Nmb2Build::buildNmb2DistSessionStatusUnsubscribe(nullptr, &args);
    CHECK(unsubscribe != nullptr, "the StatusUnsubscribe is built");
    CHECK(starts_with_nf_type(unsubscribe), "the StatusUnsubscribe carries it");

    if (retrieve) ogs_sbi_request_free(retrieve);
    if (update) ogs_sbi_request_free(update);
    if (unsubscribe) ogs_sbi_request_free(unsubscribe);

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
