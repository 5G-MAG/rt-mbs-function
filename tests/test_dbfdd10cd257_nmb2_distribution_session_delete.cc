/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the deletion of an MBS Distribution Session in the MBSTF is an HTTP DELETE of the session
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

/* Case dbfdd10cd257, the request that the MBSF, as the NF Service Consumer of Nmbstf_DistSession, sends to delete an MBS Distribution Session in the MBSTF.
 *
 * TS 29.581 V19.3.0 clause 5.2.2.4.1: "The NF Service Consumer (e.g. MBSF) shall delete an MBS Distribution session in the MBSTF by using the HTTP DELETE method as shown in Figure 5.2.2.4.1-1."
 * TS 29.581 V19.3.0 clause 5.2.2.4.1: "1. The NF Service Consumer shall send a DELETE request (distSessionRef) to release the MBS distribution session."
 *
 * The request is the one Nmb2Build::buildNmb2DistSessionDelete() makes for the identifier that the MBSF gave the Distribution Session in the MBSTF: the
 * method is DELETE, it targets the Individual MBS Distribution Session resource (service nmbstf-distsession, collection dist-sessions, the identifier),
 * and it has no body. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include "Nmb2Build.hh"
#include "UserDataIngSession.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;

/* Link seam, not test behaviour: see test_9ac1a99d79f7_nmb2_user_agent.cc. The builder that this test calls never reaches the App, and if it did, the
 * test would stop with abort(). */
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

/* The path of a request that the client has not sent yet: the service, the version and the components of the resource. */
static std::string path_of(const ogs_sbi_request_t *request)
{
    if (request->h.uri) return request->h.uri;
    std::string path = std::string("/") + (request->h.service.name ? request->h.service.name : "") + "/" + (request->h.api.version ? request->h.api.version : "");
    for (int i = 0; i < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT && request->h.resource.component[i]; i++) path += std::string("/") + request->h.resource.component[i];
    return path;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    const std::string id("5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11");
    mbsf::UserDataIngSession::SessionIdContainer ids(id, std::make_shared<mbsf::UserDataIngSession::UserDataIngDistSessId>("ing-1", "A"));

    ogs_sbi_request_t *request = mbsf::Nmb2Build::buildNmb2DistSessionDelete(nullptr, &ids);
    CHECK(request != nullptr, "dbfdd10cd257 the request to delete a Distribution Session is built");
    if (request) {
        CHECK(request->h.method && std::strcmp(request->h.method, "DELETE") == 0, "dbfdd10cd257 215955b39629 the MBSF deletes the Distribution Session in the MBSTF with the HTTP DELETE method");
        CHECK(path_of(request) == "/nmbstf-distsession/v1/dist-sessions/" + id,
              "dbfdd10cd257 the DELETE targets the Individual MBS Distribution Session resource of the identifier of the Distribution Session");
        CHECK(request->http.content == nullptr && request->http.content_length == 0, "dbfdd10cd257 the DELETE request has no body");
        ogs_sbi_request_free(request);
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
