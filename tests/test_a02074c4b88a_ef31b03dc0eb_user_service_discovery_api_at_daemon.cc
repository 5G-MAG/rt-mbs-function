/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the User Service Description retrieval API of the MBS AF (MBS-5), test of the daemon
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

/* Cases ef31b03dc0eb ({apiVersion} is "v1") and a02074c4b88a ({apiSpecificResourceUriPart} is as the clause of the API gives it): the resource URI of the User
 * Service Description retrieval API that the MBS AF of the MBSF serves is {apiRoot}/3gpp-mbs-user-service-discovery/v1/ followed by user-service-descriptions
 * or user-service-descriptions/{externalServiceId}. The test starts the real open5gs-mbsfd (its path is the first argument), whose MBS AF is an HTTP/1.1 server,
 * with no MBS User Service, and asks it with libcurl: what the structure names is served and what it does not name is not.
 *
 * TS 26.517 V19.3.0 clause 8.1: “The resource URI used in each HTTP request to the API provider shall have the structure defined in clause 4.4.1 of TS 29.501 [16], i.e.:”
 * TS 26.517 V19.3.0 clause 8.1: “with the following components:”
 * TS 26.517 V19.3.0 clause 8.1: “- {apiVersion} shall be set to "v1" in this release.”
 * TS 26.517 V19.3.0 clause 8.1: “- {apiSpecificResourceUriPart} shall be set as described in the following clauses.”
 * TS 26.517 V19.3.0 clause 9.2.2: "{apiRoot}/3gpp-mbs-user-service-discovery/{apiVersion}/"
 * TS 26.517 V19.3.0 Table 9.2.2-1: "Operation | Sub-resource path | Allowed HTTP method(s) | Description"
 */

#include "DaemonHarness.hh"

using namespace daemonharness;

static const char *const API = "/3gpp-mbs-user-service-discovery";

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-discovery");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30);
    check(up, "the daemon starts with the MBS AF server on a port of its own");
    if (up) {
        const unsigned af = g_mbsafPort;
        const std::string root = std::string(API) + "/v1/user-service-descriptions";

        /* The path of the collection with the query parameters of the discovery is {apiRoot}/3gpp-mbs-user-service-discovery/v1/user-service-descriptions. */
        const Reply discover = request(af, "GET", root + "?service-class=https%3A%2F%2Fwww.example.org%2Fclass", std::string(), "application/json", {}, true);
        check(discover.answered && discover.status == 204,
              "ef31b03dc0eb a02074c4b88a the discovery at the v1 path of the collection is served: no MBS User Service matches, which is a 204 (got " + std::to_string(discover.status) + ")");
        const Reply none = request(af, "GET", root, std::string(), "application/json", {}, true);
        check(none.answered && none.status == 400, "a02074c4b88a the collection without a query parameter is served and refuses the request (got " + std::to_string(none.status) + ")");

        /* The sub-resource path of one User Service Description is user-service-descriptions/{externalServiceId}. */
        const Reply unknown = request(af, "GET", root + "/urn%3Aexample%3Aunknown", std::string(), "application/json", {}, true);
        check(unknown.answered && unknown.status == 404, "a02074c4b88a user-service-descriptions/{externalServiceId} is served and has no description for an unknown identifier (got " + std::to_string(unknown.status) + ")");

        /* Neither another version nor another sub-resource path is the API of this release. */
        const Reply v2 = request(af, "GET", std::string(API) + "/v2/user-service-descriptions?service-class=x", std::string(), "application/json", {}, true);
        check(v2.answered && v2.status == 404, "ef31b03dc0eb the apiVersion is v1 in this release: a v2 path is not served (got " + std::to_string(v2.status) + ")");
        const Reply other = request(af, "GET", std::string(API) + "/v1/user-service-descriptors?service-class=x", std::string(), "application/json", {}, true);
        check(other.answered && other.status == 404, "a02074c4b88a a sub-resource path that the clause does not name is not served (got " + std::to_string(other.status) + ")");
        const Reply base = request(af, "GET", std::string(API) + "/v1/", std::string(), "application/json", {}, true);
        check(base.answered && base.status == 404, "a02074c4b88a the base path itself holds no resource (got " + std::to_string(base.status) + ")");
    }
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
