/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the 3gpp-Sbi-NF-Peer-Info header of the responses of the Nmbsf APIs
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

/* Case dd7eba51b822 (the 3gpp-Sbi-NF-Peer-Info header of the mandatory HTTP custom headers), the response that the MBSF makes names the MBSF as its source.
 *
 * TS 29.500 V19.7.1 Table 5.2.3.2.1-1: “The HTTP client and server should include this header in every HTTP request and response messages.”
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.21: “The header shall contain the source peer information, and should contain the destination peer information if available.”
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.21: “srcinst (Source NF instance): indicates the Source NF Instance ID, as defined in TS 29.510 [8];”
 *
 * The response is made by NfServer::newResponse(), where the MBSF sets the Server header too, and the test reads the header that it carries: srcinst with the NF Instance ID of
 * the MBSF, as in the examples of the clause. A response of the MBSF has no request at hand there, so it names no destination; the MBSF has none yet (no NF Instance ID) at the
 * start, and then the header is left out, as it has to contain the source. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>

#include "common.hh"
#include "CaseInsensitiveTraits.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "NfServer.hh"
#include "PeerInfoRules.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;

/* Link seam, not test behaviour: libmbsf refers to App (in the executable, not in libmbsf), a singleton that parses a whole mbsf.yaml and opens the SBI sockets,
 * and so is not constructed here. NfServer::newResponse() never reaches App, and if it did, the test would stop with abort(). */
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

static const char *peer_info(const std::shared_ptr<mbsf::Open5GSSBIResponse> &response)
{
    if (!response || !response->ogsSBIResponse()) return nullptr;
    return static_cast<const char *>(ogs_sbi_header_get(response->ogsSBIResponse()->http.headers, mbsf::peerinfo::HEADER));
}

int main(int argc, char *argv[])
{
    const std::string id("3f1e9a42-7b7d-4c25-9a50-2c3d0f1c8e11");
    const std::string other("54804518-4191-46b3-955c-ac631f953ed8");

    /* The value, as the examples of clause 5.2.3.2.21 have it. */
    CHECK(mbsf::peerinfo::value(id) == std::optional<std::string>("srcinst=" + id), "the source is srcinst with the NF Instance ID");
    CHECK(mbsf::peerinfo::value(id, other) == std::optional<std::string>("srcinst=" + id + "; dstinst=" + other), "the destination, when it is known, follows as dstinst");
    CHECK(!mbsf::peerinfo::value(std::nullopt, other), "without the source there is no header");
    CHECK(!mbsf::peerinfo::value(std::string("not-an-id")), "an ID that is not an NF instance ID is not put in");
    CHECK(mbsf::peerinfo::value(id, std::string("x")) == std::optional<std::string>("srcinst=" + id), "nor is a destination that is not");

    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    mbsf::NfServer::AppMetadata app("mbsf", "1.0.0", "MBSF-host.example");
    mbsf::NfServer::InterfaceMetadata interface("Nmbsf_MBSUserService", "1.0.0");

    /* The start: the MBSF has no NF Instance ID yet. */
    std::shared_ptr<mbsf::Open5GSSBIResponse> early = mbsf::NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, interface, app);
    CHECK(early && early->ogsSBIResponse() && peer_info(early) == nullptr, "a response of the MBSF before it has an NF Instance ID has no header");

    char id_text[] = "3f1e9a42-7b7d-4c25-9a50-2c3d0f1c8e11";
    ogs_sbi_nf_instance_set_id(self, id_text);

    std::shared_ptr<mbsf::Open5GSSBIResponse> plain = mbsf::NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, interface, app);
    const char *header = peer_info(plain);
    CHECK(header && ("srcinst=" + id) == header, "a response of the MBSF names the MBSF as its source");

    std::shared_ptr<mbsf::Open5GSSBIResponse> full = mbsf::NfServer::newResponse(std::string("/mbs-user-services/1"), std::string("application/json"), std::nullopt,
                                                                                 std::string("abc"), 30, std::string("GET, PUT"), interface, app);
    header = peer_info(full);
    CHECK(header && ("srcinst=" + id) == header, "also one that has the other headers");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
