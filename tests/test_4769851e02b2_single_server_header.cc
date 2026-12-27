/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: one Server header on a response of the Nmbsf APIs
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

/* Case 4769851e02b2, the response that the MBSF makes carries exactly one Server header, and its value is the pattern of an NF.
 *
 * TS 29.500 V19.7.1 Table 5.2.2.2-2: “When inserted by an NF, an SCP or a SEPP, the pattern of the header should be formatted as follows:”
 *
 * TS 29.500 V19.7.1 Table 5.2.2.2-2: “The value of NF type in the Server header shall comply with the enumeration value (case insensitive) of Table 6.1.6.3.3-1 in TS 29.510 [8].”
 *
 * The response is made by NfServer::newResponse(), the one place where the MBSF sets the header, and this test reads the headers that the response carries, with
 * the names compared without regard to case, as HTTP/2 sends them in lower case: two headers of that name, the one of the MBSF and one that the Open5GS server layer
 * adds below the MBSF (open5gs lib/sbi/nghttp2-server.c adds its own "Open5GS" product to a response that has none), would reach the client as two Server header fields,
 * whose value is a single product list. That server layer is outside this repository, and the test shows what the MBSF hands to it: one header, set once.
 *
 * The same holds for an answer that does not come from NfServer::newResponse(): the error that Open5GSSBIServer::sendError() hands to the library (the library built it,
 * and with it the Server header that the NF cannot set) and the rejection of a request on its stream (streamproblem::send()).
 *
 * TS 29.500 V19.7.1 clause 5.2.2.2: “This header should be inserted by the originator of an HTTP error response (see clause 6.10.8). It may be inserted otherwise.” */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <strings.h>

#include "common.hh"
#include "CaseInsensitiveTraits.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "NfServer.hh"
#include "NfServerHeader.hh"
#include "Open5GSSBIServer.hh"
#include "StreamProblem.hh"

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

/* How many headers of the response are named Server, without regard to case, and the value of the last one. */
static size_t server_headers(ogs_sbi_response_t *response, std::string &value)
{
    size_t count = 0;
    for (ogs_hash_index_t *hi = ogs_hash_first(response->http.headers); hi; hi = ogs_hash_next(hi)) {
        const char *key = static_cast<const char *>(ogs_hash_this_key(hi));
        int key_len = ogs_hash_this_key_len(hi);
        if (key && key_len == 6 && strncasecmp(key, "server", 6) == 0) {
            count++;
            value = static_cast<const char *>(ogs_hash_this_val(hi));
        }
    }
    return count;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    char id[] = "3f1e9a42-7b7d-4c25-9a50-2c3d0f1c8e11";
    ogs_sbi_nf_instance_set_id(self, id);
    ogs_sbi_self()->nf_instance = self;

    mbsf::NfServer::AppMetadata app("mbsf", "1.0.0", "MBSF-host.example");
    mbsf::NfServer::InterfaceMetadata interface("Nmbsf_MBSUserService", "1.0.0");

    std::shared_ptr<mbsf::Open5GSSBIResponse> plain = mbsf::NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, interface, app);
    std::string value;
    CHECK(plain && plain->ogsSBIResponse() && server_headers(plain->ogsSBIResponse(), value) == 1, "a response has exactly one Server header");
    CHECK(value == "MBSF-3f1e9a42-7b7d-4c25-9a50-2c3d0f1c8e11", "its value is the NF type and the NF Instance ID, the pattern of an NF");
    CHECK(value.find("Open5GS") == std::string::npos, "the MBSF does not put the product of the Open5GS server layer in it");

    std::shared_ptr<mbsf::Open5GSSBIResponse> full = mbsf::NfServer::newResponse(std::string("/mbs-user-services/1"), std::string("application/json"), std::nullopt,
                                                                                 std::string("abc"), 30, std::string("GET, PUT"), interface, app);
    std::string value2;
    CHECK(full && full->ogsSBIResponse() && server_headers(full->ogsSBIResponse(), value2) == 1, "a response with a Location, an ETag and the other headers has one too");
    CHECK(value2 == value, "and the same value");

    /* The answers that are not made by NfServer::newResponse(): the error that the MBSF hands to the Open5GS library, and the rejection of a request on its stream. */
    ogs_sbi_response_t *library_error = mbsf::Open5GSSBIServer::problemResponse(OGS_SBI_HTTP_STATUS_NOT_FOUND, std::nullopt, "Not Found", "no such resource", "RESOURCE_URI_STRUCTURE_NOT_FOUND");
    std::string value3;
    CHECK(library_error && library_error->status == OGS_SBI_HTTP_STATUS_NOT_FOUND && server_headers(library_error, value3) == 1, "an error of the Open5GS library layer has exactly one Server header");
    CHECK(value3 == value, "its value is the one of the other responses of the MBSF, not the Open5GS product");
    CHECK(library_error && library_error->http.content && std::string(library_error->http.content).find("\"cause\":\"RESOURCE_URI_STRUCTURE_NOT_FOUND\"") != std::string::npos &&
          std::string(library_error->http.content).find("\"status\":404") != std::string::npos, "and still carries the ProblemDetails with the status and the cause");

    ogs_sbi_message_t *request = new ogs_sbi_message_t({});
    request->h.service.name = ogs_strdup("nmbsf-mbs-ud-ingest");
    request->h.api.version = ogs_strdup("v1");
    request->h.resource.component[0] = ogs_strdup("mbs-user-data-ing-sessions");
    mbsf::Open5GSSBIMessage message(request, true);
    ogs_sbi_response_t *with_request = mbsf::Open5GSSBIServer::problemResponse(OGS_SBI_HTTP_STATUS_BAD_REQUEST, message, "Bad Request", "bad body", "INVALID_MSG_FORMAT");
    std::string value4;
    CHECK(with_request && server_headers(with_request, value4) == 1 && value4 == value, "so does the error of a request that names its API");
    CHECK(with_request && with_request->http.content && std::string(with_request->http.content).find("\"type\":\"/nmbsf-mbs-ud-ingest/v1\"") != std::string::npos &&
          std::string(with_request->http.content).find("\"instance\":\"/mbs-user-data-ing-sessions\"") != std::string::npos, "with the type and the instance that the library gives it");

    ogs_sbi_response_t *rejection = mbsf::streamproblem::build(OGS_SBI_HTTP_STATUS_FORBIDDEN, "Forbidden", "ACCESS_DENIED", "the access token is missing");
    std::string value5;
    CHECK(rejection && rejection->status == OGS_SBI_HTTP_STATUS_FORBIDDEN && server_headers(rejection, value5) == 1, "the rejection of a request on its stream has exactly one Server header");
    CHECK(value5 == value, "with the value of the other responses of the MBSF");

    /* A response that has a Server header of its own keeps it, whatever the case of the name, and gets no second one. */
    ogs_sbi_response_t *own = ogs_sbi_response_new();
    ogs_sbi_header_set(own->http.headers, "server", "other-product");
    mbsf::nfserverheader::setOn(own);
    std::string value6;
    CHECK(server_headers(own, value6) == 1 && value6 == "other-product", "a Server header that is there is kept and no second one is added");
    ogs_sbi_response_t *none = ogs_sbi_response_new();
    mbsf::nfserverheader::setOn(none);
    std::string value7;
    CHECK(server_headers(none, value7) == 1 && value7 == value, "a response without one gets that of the MBSF");

    /* In the extended form, the answers of the layers below the API handlers name the product of the server: the type and the host name. */
    mbsf::nfserverheader::product("MBSF-host.example");
    mbsf::nfserverheader::mode(mbsf::nfserverheader::Mode::EXTENDED);
    ogs_sbi_response_t *extended = mbsf::Open5GSSBIServer::problemResponse(OGS_SBI_HTTP_STATUS_NOT_FOUND, std::nullopt, "Not Found", "no such resource", "RESOURCE_URI_STRUCTURE_NOT_FOUND");
    std::string value8;
    CHECK(extended && server_headers(extended, value8) == 1 && value8 == "MBSF-host.example", "in the extended form the error names the type and the host name of the server");
    mbsf::nfserverheader::mode(mbsf::nfserverheader::Mode::NF_INSTANCE_ID);

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
