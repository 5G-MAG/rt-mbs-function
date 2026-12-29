/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Nmbsf_MBSUserService API, test of the daemon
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

/* Cases 4f9655e40686 6b55d7ec89f3 a018040c1b8e 9fc17bf36abf 6683ff8609eb 1ab2237edd33 2aca8ca857e2 (the creation of an MBS User Service), 28f6f842dee7
 * 6daf9e75a42a e305705b3bf3 (the collection), 6f8e8cbaf961 af7f324addc7 5a991abf47aa 20e9078b3fdd a687505eaf71 (the retrieval), 7e8801018e98 500b53e497d3
 * e6534b575752 9454e317ab2a (the update), 5323227ffb78 3599df63dbcd 968e2cb5c311 a46be1b62d50 (the modification), 167df3890370 67d224c87104 0d1102572fd9
 * 30bd3a802343 (the deletion), 9eff977a9cc0 (the error handling), bc7eef9f66ef 83cf4bcf8f8b 0ae2b28ea1db (the resources) and the attributes extServiceIds
 * (a63596a748d6 b6c2984eaa88), servType (54acbabedc90), servAnnModes (7fd591a832e7 b931a5120f94 114f67fa01bc), servNameDescs (cf15d3713226 278a143d5258),
 * servName (998bf750d247), servDescrip (2d25c5f935f1), the one of the two that has to be present (99ea536a1a1d), the language (06d2e4386ce2) and mainServLang (05fa065832cb 096b715a02b2), and,
 * of the HTTP of the API, the standard headers (ad4d2065a96c) and the error responses (d4fe0da67fbb).
 *
 * Starts the real open5gs-mbsfd (its path is the first argument), with no NRF, MB-SMF or MBSTF, and sends the requests of the Nmbsf_MBSUserService API to it
 * over HTTP/2: the MBS User Service is the one resource that the MBSF holds on its own, so everything of the API is proved without another function.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.1: “Standard HTTP headers shall be used in accordance with clause 5.2.2 of TS 29.500 [15], encoded appropriately for the version of HTTP in use.”
 * TS 29.500 V19.7.1 Table 5.2.2.2-2: "Content-Type | IETF RFC 9110 [11] | This header shall be used to indicate the media type of the associated representation."
 * TS 26.517 V19.3.0 clause 8.3: “Guidelines for error responses to the invocation of APIs of NF services are specified in clause 4.8 of TS 29.501 [16].”
 * TS 26.517 V19.3.0 clause 8.3: “API-specific error responses are specified in the respective technical specifications.”
 * TS 29.580 V19.6.0 clause 5.2.2.2.2: “2. Upon success, the MBSF shall create a new "Individual MBS User Service" resource and respond to the NF service consumer with a "201 Created" status code, including an HTTP Location header field containing the URI of the created resource, and the response body containing a representation of the created "Individual MBS User Service" resource within the MBSUserService data structure.”
 * TS 29.580 V19.6.0 clause 5.2.2.3.2: “2. Upon success, the MBSF shall respond to the NF service consumer with an HTTP "200 OK" status code with the response body containing a representation of the requested "Individual MBS User Service" resource within the MBSUserService data structure.”
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “a) an HTTP "200 OK" status code with the response body containing the updated representation of the resource within the MBSUserService data structure; or”
 * TS 29.580 V19.6.0 clause 5.2.2.5.2: “- respond to the NF service consumer with an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.1-3: "array(MBSUserService) | M | 0..N | 200 OK | Successful case. All the active MBS User Service(s) managed by the MBSF are returned."
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.2-3: “MBSUserService | M | 1 | 201 Created | Successful case. The MBS User Service is successfully created and a representation of the created "Individual MBS User Service" resource is returned. An HTTP "Location" header that contains the URI of the created "Individual MBS User Service" resource shall also be included.”
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.2-4: "Location | string | M | 1 | Contains the URI of the newly created resource, according to the structure: {apiRoot}/nmbsf-mbs-us/<apiVersion>/mbs-user-services/{mbsUserServId}"
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.4-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Service" resource is successfully deleted.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.3-3: “MBSUserService | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Service" resource is successfully modified and a representation of the updated resource is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: "extServiceIds | array(Uri) | M | 1..N | Represents the external service identifier(s) of this MBS User Service. This/these identifier(s) may be used to correlate the MBS User Service with the same service delivered by a different system. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: "servType | MbsServiceType | M | 1 | Indicates the requested MBS service type (i.e. multicast or broadcast). |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: "servAnnModes | array(ServiceAnnouncementMode) | M | 1..N | Represents the MBS User Service Announcement Mode(s), i.e. how the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: "servNameDescs | array(ServiceNameDescription) | M | 1..N | Contains one or several set(s) of per language distinguishing service name and/or service description for this MBS User Service. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: "mainServLang | string | O | 0..1 | Represents the main service language of this MBS User Service. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.3-1: “language | string | M | 1 | Represents the language of the service name and service description for this MBS User Service provided within the "servName" attribute and the "servDescrip" attribute respectively. |”
 * TS 29.580 V19.6.0 Table 6.1.6.2.3-1: “servName | string | C | 0..1 | Represents a distinguishing name for this MBS User Service in the language specified in the "language" attribute. (NOTE) |”
 * TS 29.580 V19.6.0 Table 6.1.6.2.3-1: “servDescrip | string | C | 0..1 | Contains a description of this MBS User Service in the language specified in the "language" attribute. (NOTE) |”
 * TS 29.580 V19.6.0 Table 6.1.6.2.3-1: “NOTE: At least one of the "servName" attribute and the "servDescrip" attribute shall be included.”
 * TS 29.580 V19.6.0 Table 6.1.6.2.4-1: "servNameDescs | array(ServiceNameDescription) | O | 1..N | Contains the updated set(s) of per language distinguishing service name and/or service description for the MBS User Service. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.4-1: "extServiceIds | array(Uri) | O | 1..N | Represents the updated set of external service identifier(s) of the MBS User Service. |"
 * TS 29.580 V19.6.0 Table 6.1.6.2.4-1: "servAnnModes | array(ServiceAnnouncementMode) | O | 1..N | Represents the updated MBS User Service Announcement Mode(s). |"
 */

#include "DaemonHarness.hh"

using namespace daemonharness;

static const char *const BASE = "/nmbsf-mbs-us/v1/mbs-user-services";

static std::string quoted(const std::string &text) { return "\"" + text + "\""; }

/* The body of a MBSUserService: \p ext_ids, \p ann_modes and \p name_descs are the JSON of the attributes, \p extra further members. */
static std::string service(const std::string &ext_ids = R"(["urn:example:service"])", const std::string &ann_modes = R"(["PASSED_BACK"])",
                           const std::string &name_descs = R"([{"language":"en","servName":"Service"}])", const std::string &extra = std::string(),
                           const std::string &type = "BROADCAST")
{
    std::string json = "{";
    if (!ext_ids.empty()) json += "\"extServiceIds\":" + ext_ids + ",";
    json += "\"servClass\":\"https://www.example.org/service-class\",";
    if (!type.empty()) json += "\"servType\":" + quoted(type) + ",";
    if (!ann_modes.empty()) json += "\"servAnnModes\":" + ann_modes + ",";
    if (!name_descs.empty()) json += "\"servNameDescs\":" + name_descs + ",";
    if (!extra.empty()) json += extra + ",";
    json.back() = '}';
    return json;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-user-service");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    const unsigned port = freePort();
    {
        Daemon d;
        const bool up = start(d, argv[1], port, 30);
        check(up, "the daemon starts with the Nmbsf_MBSUserService API on its server");
        if (up) {
            /* No MBS User Service yet: the collection is an array of 0..N. */
            const Reply none = request(port, "GET", BASE);
            check(none.answered && none.status == 200 && std::regex_search(none.body, std::regex("^\\s*\\[\\s*\\]\\s*$")),
                  "6daf9e75a42a e305705b3bf3 the GET of the collection answers 200 with an empty array when there is no MBS User Service (got " + std::to_string(none.status) +
                  ", " + none.body.substr(0, 80) + ")");

            /* The creation. */
            const Reply created = request(port, "POST", BASE, service());
            check(created.answered && created.status == 201, "4f9655e40686 6b55d7ec89f3 a018040c1b8e the POST of an MBS User Service is answered 201 Created (got " + std::to_string(created.status) + ")");
            const std::string location = created.header("location");
            check(std::regex_match(location, std::regex("^https?://[^/]+/nmbsf-mbs-us/v1/mbs-user-services/[^/]+$")),
                  "6b55d7ec89f3 9fc17bf36abf the Location header is {apiRoot}/nmbsf-mbs-us/<apiVersion>/mbs-user-services/{mbsUserServId} (got " + location + ")");
            const std::string path = pathOf(location);
            const std::string identifier = path.substr(path.rfind('/') + 1);
            check(!identifier.empty() && identifier.find_first_of(" ?#") == std::string::npos, "6683ff8609eb the MBSF assigned an identifier, which is the last part of the Location");
            check(created.member("servType", "\"BROADCAST\"") && created.member("servClass", "\"https://www.example.org/service-class\"") &&
                  std::regex_search(created.body, std::regex("\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:service\"\\s*\\]")),
                  "a018040c1b8e 6b55d7ec89f3 the 201 has the representation of the created MBS User Service in the body");
            check(!created.member("mainServLang", ".*"), "05fa065832cb 096b715a02b2 mainServLang is optional, the MBS User Service is created without it and has none");

            /* The retrieval of the one resource and of the collection. */
            const Reply got = request(port, "GET", path);
            check(got.answered && got.status == 200 && got.member("servType", "\"BROADCAST\"") && got.member("servName", "\"Service\""),
                  "af7f324addc7 5a991abf47aa 20e9078b3fdd a687505eaf71 the GET of the Individual MBS User Service is answered 200 with its MBSUserService (got " + std::to_string(got.status) + ")");
            check(got.header("content-type") == "application/json" && got.has("cache-control") && !got.has("Content-Type"),
                  "ad4d2065a96c the standard headers are in the form that HTTP/2 has them, and Content-Type gives the media type of the representation (got " + got.header("content-type") + ")");
            check(request(port, "GET", path).status == 200, "6f8e8cbaf961 0ae2b28ea1db the resource is found by its mbsUserServId under the apiRoot and stays there");
            const Reply all = request(port, "GET", BASE);
            check(all.answered && all.status == 200 && std::regex_search(all.body, std::regex("^\\s*\\[")) && all.member("servName", "\"Service\""),
                  "6daf9e75a42a e305705b3bf3 the GET of the collection answers 200 with an array that holds the MBS User Service (got " + std::to_string(all.status) + ")");

            /* The update (PUT): a representation with another name; servType does not change. */
            const Reply put = request(port, "PUT", path, service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en","servName":"Renamed"}])"));
            check(put.answered && put.status == 200 && put.member("servName", "\"Renamed\""),
                  "7e8801018e98 500b53e497d3 e6534b575752 9454e317ab2a the PUT of the updated MBS User Service is answered 200 with the updated representation (got " + std::to_string(put.status) + ")");
            check(request(port, "GET", path).member("servName", "\"Renamed\""), "7e8801018e98 the update is the state of the resource that a later GET returns");

            /* The modification (PATCH). */
            const Reply patch = request(port, "PATCH", path, R"({"mainServLang":"fr"})", "application/merge-patch+json");
            check(patch.answered && patch.status == 200 && patch.member("mainServLang", "\"fr\"") && patch.member("servName", "\"Renamed\""),
                  "5323227ffb78 3599df63dbcd 968e2cb5c311 a46be1b62d50 05fa065832cb the PATCH of MBSUserServicePatch is answered 200, mainServLang is set and the rest is as it was (got " +
                  std::to_string(patch.status) + ")");
            const Reply patch_names = request(port, "PATCH", path, R"({"servNameDescs":[{"language":"de","servName":"Dienst"}]})", "application/merge-patch+json");
            check(patch_names.answered && patch_names.status == 200 && patch_names.member("servName", "\"Dienst\"") && !patch_names.member("servName", "\"Renamed\""),
                  "278a143d5258 cf15d3713226 the updated servNameDescs of a PATCH replace the set of the service (got " + std::to_string(patch_names.status) + ")");
            const Reply patch_ids = request(port, "PATCH", path, R"({"extServiceIds":["urn:example:other"]})", "application/merge-patch+json");
            check(patch_ids.answered && patch_ids.status == 200 && std::regex_search(patch_ids.body, std::regex("\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:other\"\\s*\\]")),
                  "b6c2984eaa88 the updated extServiceIds of a PATCH are the set of the service (got " + std::to_string(patch_ids.status) + ")");
            const Reply patch_nothing = request(port, "PATCH", path, "{}", "application/merge-patch+json");
            check(patch_nothing.answered && patch_nothing.status == 200 && patch_nothing.member("servType", "\"BROADCAST\""),
                  "b6c2984eaa88 b931a5120f94 every attribute of the MBSUserServicePatch is optional, a body that names none changes nothing (got " + std::to_string(patch_nothing.status) + ")");
            const Reply patch_empty_ids = request(port, "PATCH", path, R"({"extServiceIds":[]})", "application/merge-patch+json");
            check(patch_empty_ids.answered && patch_empty_ids.status == 400, "b6c2984eaa88 an empty set of extServiceIds in a PATCH is refused, the cardinality is 1..N (got " +
                                                                              std::to_string(patch_empty_ids.status) + ")");

            /* The attributes that the MBSUserService has to have. */
            struct { const char *ids; std::string body; int status; } refused[] = {
                {"a63596a748d6 1ab2237edd33", service("", R"(["PASSED_BACK"])"), 400},
                {"54acbabedc90", service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en","servName":"Service"}])", std::string(), ""), 400},
                {"7fd591a832e7", service(R"(["urn:example:service"])", ""), 400},
                {"114f67fa01bc", service(R"(["urn:example:service"])", "[]"), 400},
                {"cf15d3713226", service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", ""), 400},
                {"cf15d3713226", service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", "[]"), 400},
                {"99ea536a1a1d", service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en"}])"), 400},
                {"06d2e4386ce2", service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"servName":"Service"}])"), 400},
                {"1ab2237edd33", R"({"padding":"a"})", 400},
            };
            for (const auto &one : refused) {
                const Reply reply = request(port, "POST", BASE, one.body);
                check(reply.answered && reply.status == one.status, std::string(one.ids) + " a POST with " + one.body.substr(0, 90) + " is refused with " + std::to_string(one.status) +
                                                                      " (got " + std::to_string(reply.status) + ")");
            }
            const Reply name_only = request(port, "POST", BASE, service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en","servName":"Only a name"}])"));
            check(name_only.answered && name_only.status == 201, "998bf750d247 99ea536a1a1d a servNameDescs entry with the servName only is enough (got " + std::to_string(name_only.status) + ")");
            const Reply descrip_only = request(port, "POST", BASE, service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en","servDescrip":"Only a description"}])"));
            check(descrip_only.answered && descrip_only.status == 201 && descrip_only.member("servDescrip", "\"Only a description\""),
                  "2d25c5f935f1 99ea536a1a1d a servNameDescs entry with the servDescrip only is enough (got " + std::to_string(descrip_only.status) + ")");
            const Reply with_language = request(port, "POST", BASE, service(R"(["urn:example:service"])", R"(["PASSED_BACK"])", R"([{"language":"en","servName":"Service"}])", R"("mainServLang":"en")"));
            check(with_language.answered && with_language.status == 201 && with_language.member("mainServLang", "\"en\""),
                  "05fa065832cb 096b715a02b2 the main service language that is given is the one of the created MBS User Service (got " + std::to_string(with_language.status) + ")");

            /* The errors of the API. */
            const Reply wrong_type = request(port, "POST", BASE, service(), "text/plain");
            check(wrong_type.answered && wrong_type.status == 415, "2aca8ca857e2 9eff977a9cc0 a body that is not JSON is refused with 415 (got " + std::to_string(wrong_type.status) + ")");
            const Reply put_collection = request(port, "PUT", BASE, service());
            check(put_collection.answered && put_collection.status == 405 && put_collection.has("allow"),
                  "28f6f842dee7 9eff977a9cc0 a method that the collection does not have is refused with 405 and the Allow header (got " + std::to_string(put_collection.status) + ")");
            check(request(port, "DELETE", BASE).status == 405, "28f6f842dee7 the collection of the MBS User Services cannot be deleted, 405");
            const Reply unknown = request(port, "GET", std::string(BASE) + "/00000000-0000-0000-0000-000000000000");
            check(unknown.answered && unknown.status == 404, "9eff977a9cc0 bc7eef9f66ef an identifier that the MBSF did not assign is not found, 404 (got " + std::to_string(unknown.status) + ")");
            check(unknown.header("content-type").rfind("application/problem+json", 0) == 0 && unknown.member("status", "404"),
                  "d4fe0da67fbb the error response of the API is a ProblemDetails with the status of the response, as clause 4.8 of TS 29.501 has it (got " + unknown.header("content-type") + ", " + unknown.body.substr(0, 80) + ")");
            check(request(port, "PUT", std::string(BASE) + "/00000000-0000-0000-0000-000000000000", service()).status == 404, "9eff977a9cc0 a PUT of an unknown MBS User Service is 404");
            check(request(port, "PATCH", std::string(BASE) + "/00000000-0000-0000-0000-000000000000", "{}", "application/merge-patch+json").status == 404,
                  "9eff977a9cc0 a PATCH of an unknown MBS User Service is 404");

            /* The deletion. */
            const Reply deleted = request(port, "DELETE", path);
            check(deleted.answered && deleted.status == 204 && deleted.body.empty(),
                  "167df3890370 67d224c87104 0d1102572fd9 30bd3a802343 the DELETE of the Individual MBS User Service is answered 204 No Content with no body (got " + std::to_string(deleted.status) + ")");
            check(request(port, "GET", path).status == 404, "67d224c87104 the resource is gone, a GET answers 404");
            check(request(port, "DELETE", path).status == 404, "9eff977a9cc0 a DELETE of the resource that is gone is 404");
        }
    }

    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
