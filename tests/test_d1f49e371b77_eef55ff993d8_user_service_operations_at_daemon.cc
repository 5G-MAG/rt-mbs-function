/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the operations of the Nmbsf_MBSUserService API, test of the daemon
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

/* Cases d1f49e371b77 eef55ff993d8 (the PUT request and response bodies), d3da6430cfd3 7ec4e74038af c9a8451f4386 1f35b1360121 2641908edfd4 (the success of a PATCH),
 * ac75cc30ae73 fb177141f1c2 a0d41069a6f4 f3dfedfda8c3 61c6cf334220 d721570a84d8 (the PUT), 18d37510f79c (the PATCH), 9469cf67151a 1d7b46ce5b2c 5164b378dad7
 * (the DELETE), d461936db0ff fac09f934962 9f5c2b1ea84c e2e588ce343a 3932176080ad (the retrieval), 1b46c0bedf03 17f4212784a0 b840c8fda586 (the creation),
 * 602735e8375a (the update), 7bdf6059cad0 (User Service Identifier), 14a4564ad413 (External service identifiers), 7e6320078693 (Service class),
 * e48fcab34fe1 (Service type), 6e852edff3e3 (Main service language), aa2128c65b7c (the entity of table 4.5.3-1), 0ab235a572ef 7a0c7462c5ba (no custom
 * operations) and bcf8ee46a24c d17b8261ebbe (no optional feature) of the Nmbsf_MBSUserService API.
 *
 * Starts the real open5gs-mbsfd (its path is the first argument) with no NRF, MB-SMF or MBSTF and sends the requests of the API to it over HTTP/2: the MBS User
 * Service is the one resource that the MBSF holds on its own, so each operation is proved by what the daemon answers and what it answers afterwards.
 *
 * TS 29.580 V19.6.0 clause 5.2.2.2.2: “1. In order to request the creation of a new MBS User Service, the NF service consumer (e.g. AF, NEF) shall send an HTTP POST request message to the MBSF targeting the "MBS User Services" collection resource, with the request body containing the MBSUserService data structure which shall include:”
 * TS 29.580 V19.6.0 clause 5.2.2.2.2: “2. Upon success, the MBSF shall create a new "Individual MBS User Service" resource and respond to the NF service consumer with a "201 Created" status code, including an HTTP Location header field containing the URI of the created resource, and the response body containing a representation of the created "Individual MBS User Service" resource within the MBSUserService data structure.”
 * TS 29.580 V19.6.0 clause 5.2.2.2.1: "- MBS User Service Creation."
 * TS 29.580 V19.6.0 clause 5.2.2.3.1: "- MBS User Service Retrieval."
 * TS 29.580 V19.6.0 clause 5.2.2.3.2: “2. Upon success, the MBSF shall respond to the NF service consumer with an HTTP "200 OK" status code with the response body containing a representation of the requested "Individual MBS User Service" resource within the MBSUserService data structure.”
 * TS 29.580 V19.6.0 clause 5.2.2.4.1: "- MBS User Service Update."
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “1. In order to request the update or modification of an existing MBS User Service, the NF service consumer (e.g. AF, NEF) shall send an HTTP PUT or PATCH request message targeting the corresponding "Individual MBS User Service" resource, with the request body containing the MBSUserService data structure (when HTTP PUT is used) or the MBSUserServicePatch data structure (when HTTP PATCH is used). Only the "servType" attribute shall not be updated.”
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “a) an HTTP "200 OK" status code with the response body containing the updated representation of the resource within the MBSUserService data structure; or”
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “b) an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 clause 5.2.2.5.1: "- MBS User Service Deletion."
 * TS 29.580 V19.6.0 clause 5.2.2.5.2: “- respond to the NF service consumer with an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.2-2: “MBSUserService | M | 1 | Contains the updated representation of the existing "Individual MBS User Service" resource that is to be updated.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.2-3: “MBSUserService | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Service" resource is successfully updated and a representation of the updated resource is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.3-3: “MBSUserService | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Service" resource is successfully modified and a representation of the updated resource is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.3-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Service" resource is successfully modified and no content is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.1-3: “MBSUserService | M | 1 | 200 OK | Successful case. The requested "Individual MBS User Service" resource is returned.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.4-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Service" resource is successfully deleted.”
 * TS 29.580 V19.6.0 Table 6.1.3.3.2-1: “mbsUserServId | string | Represents the unique identifier of the "Individual MBS User Service" resource, assigned by the MBSF.”
 * TS 29.580 V19.6.0 clause 6.1.4: "There are no custom operations without associated resources defined for this API in this release of the specification."
 * TS 29.580 V19.6.0 clause 6.1.8: "The optional features listed in table 6.1.8-1 are defined for the Nmbsf_MBSUserService API. They shall be negotiated using the extensibility mechanism defined in clause 6.6 of 3GPP TS 29.500 [4]."
 * TS 29.580 V19.6.0 clause A.2: "summary: Retrieve an existing Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "summary: Request the update of an existing Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "summary: Request the modification of an existing Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "summary: Request the deletion of an existing Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "description: Identifier of the Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "created Individual MBS User Service resource is returned."
 * TS 29.580 V19.6.0 clause A.2: "Contains the URI of the newly created resource, according to the structure"
 * TS 29.580 V19.6.0 clause A.2: "OK. The requested Individual MBS User Service resource is successfully returned."
 * TS 29.580 V19.6.0 clause A.2: "Contains the updated representation of the Individual MBS User Service resource."
 * TS 29.580 V19.6.0 clause A.2: "OK. The concerned Individual MBS User Service resource is successfully updated and a"
 * TS 29.580 V19.6.0 clause A.2: "OK. The concerned Individual MBS User Service resource is successfully modified and a"
 * TS 29.580 V19.6.0 clause A.2: "No Content. The concerned Individual MBS User Service resource is successfully modified"
 * TS 29.580 V19.6.0 clause A.2: "No Content. The concerned Individual MBS User Service resource is successfully deleted."
 * TS 26.502 V19.6.0 Table 4.5.3-1: "User Service Identifier | 1..1 | MBSF | A unique identifier for this MBS User Service in the MBSF."
 * TS 26.502 V19.6.0 Table 4.5.3-1: "External service identifiers | 1..* | MBS Application Provider | A unique identifier for this MBS User Service that is also present in the MBS User Service Announcement. If assigned in a globally unique manner, this identifier may be useful in correlating this MBS User Service with the same service delivered by a different system."
 * TS 26.502 V19.6.0 Table 4.5.3-1: "Service type | 1..1 | | Indicates whether this MBS User Service is distributed via Multicast MBS Session(s) or Broadcast MBS Session(s)"
 * TS 26.502 V19.6.0 Table 4.5.3-1: "Service class | 1..1 | | The class of this MBS User Service, expressed as a fully-qualified term identifier from a controlled vocabulary such as the OMNA BCAST Service Class [16], e.g. urn:oma:bcast:oma_bsc:st:1.0."
 * TS 26.502 V19.6.0 Table 4.5.3-1: "Main service language | 0..1 | | The main language of this MBS User Service."
 * TS 26.502 V19.6.0 clause 4.5.3: "With the exception of Service type, which is an immutable property of an MBS User Service, any of the parameters assigned by the MBS Application Provider may be updated by the MBS Application Provider at any time."
 * TS 26.502 V19.6.0 clause 7.2.2.2: "Output parameters: Result indication. MBS User Service resource entity, including parameters in table 4.5.3-1."
 * TS 26.502 V19.6.0 clause 7.2.2.3: "Output parameters (Optional): MBS User Service resource entity, including parameters in table 4.5.3-1."
 */

#include "DaemonHarness.hh"

using namespace daemonharness;

static const char *const BASE = "/nmbsf-mbs-us/v1/mbs-user-services";

/* The text has a match for the regular expression \p expression. */
static bool matches(const std::string &text, const std::string &expression) { return std::regex_search(text, std::regex(expression)); }

/* The body of a MBSUserService with the identifiers \p ext_id, the name \p name and the members \p extra (the text of JSON members, none by default). */
static std::string service(const std::string &ext_id, const std::string &name, const std::string &extra = std::string(), const std::string &type = "BROADCAST")
{
    return "{\"extServiceIds\":[\"" + ext_id + "\"],\"servClass\":\"https://www.example.org/service-class\",\"servType\":\"" + type + "\","
           "\"servAnnModes\":[\"PASSED_BACK\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"" + name + "\"}]" + (extra.empty() ? std::string() : "," + extra) + "}";
}

/* The identifier that the MBSF gave to the MBS User Service created by \p reply: the last part of its Location. */
static std::string identifierOf(const Reply &reply)
{
    const std::string path = pathOf(reply.header("location"));
    return path.empty() ? std::string() : path.substr(path.rfind('/') + 1);
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-us-operations");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    const unsigned port = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30);
    check(up, "the daemon starts with the Nmbsf_MBSUserService API on its server");
    if (up) {
        /* The creation: 201 Created, the Location of the new Individual MBS User Service and its representation. */
        const Reply created = request(port, "POST", BASE, service("urn:example:one", "First", "\"mainServLang\":\"eng\""));
        check(created.answered && created.status == 201, "1b46c0bedf03 the POST to the MBS User Services collection creates an MBS User Service: 201 (got " + std::to_string(created.status) + ")");
        const std::string id = identifierOf(created);
        const std::string path = pathOf(created.header("location"));
        check(std::regex_match(created.header("location"), std::regex("^http://127\\.0\\.0\\.1:" + std::to_string(port) + "/nmbsf-mbs-us/v1/mbs-user-services/[^/]+$")),
              "b840c8fda586 the Location is the absolute URI {apiRoot}/nmbsf-mbs-us/<apiVersion>/mbs-user-services/{mbsUserServId} (got " + created.header("location") + ")");
        check(created.member("servName", "\"First\"") && created.member("servType", "\"BROADCAST\"") && created.member("servClass", "\"https://www.example.org/service-class\"") &&
              matches(created.body, "\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:one\"\\s*\\]"),
              "17f4212784a0 the 201 carries the representation of the created Individual MBS User Service");
        check(!id.empty() && request(port, "GET", path).status == 200, "3932176080ad the Individual MBS User Service is the resource that its identifier names in the path (got " + id + ")");

        /* The User Service Identifier is assigned by the MBSF and is unique: the same body, created again, is another service. */
        const Reply again = request(port, "POST", BASE, service("urn:example:one", "First", "\"mainServLang\":\"eng\""));
        check(again.status == 201 && !identifierOf(again).empty() && identifierOf(again) != id, "7bdf6059cad0 the MBSF assigns a User Service Identifier of its own to each MBS User Service, the same body gets another (" + identifierOf(again) + ")");
        check(request(port, "GET", std::string(BASE) + "/" + identifierOf(again)).status == 200 && request(port, "GET", path).status == 200,
              "7bdf6059cad0 both identifiers name an MBS User Service of the MBSF");
        check(request(port, "GET", std::string(BASE) + "/no-such-identifier").status == 404, "3932176080ad an identifier that the MBSF did not assign names no resource: 404");

        /* The retrieval of the properties of the existing MBS User Service: 200 and the MBSUserService with the parameters of the entity. */
        const Reply got = request(port, "GET", path);
        check(got.answered && got.status == 200, "9f5c2b1ea84c d461936db0ff fac09f934962 the GET of the Individual MBS User Service is answered 200 (got " + std::to_string(got.status) + ")");
        check(got.member("servName", "\"First\"") && got.member("servType", "\"BROADCAST\"") && got.member("servClass", "\"https://www.example.org/service-class\"") &&
              got.member("mainServLang", "\"eng\"") && matches(got.body, "\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:one\"\\s*\\]") && matches(got.body, "\"servAnnModes\"\\s*:\\s*\\[\\s*\"PASSED_BACK\"\\s*\\]"),
              "e2e588ce343a aa2128c65b7c the MBS User Service entity has the parameters of table 4.5.3-1: the external service identifiers, the service type, the service class, the announcement modes, the names and the main service language");
        check(matches(got.body, "\"servNameDescs\"\\s*:\\s*\\[\\s*\\{[^}]*\"language\"\\s*:\\s*\"eng\""), "aa2128c65b7c the service names are one per language");

        /* The parameters that the entity has to have, and the one that is optional. */
        const std::string no_class = "{\"extServiceIds\":[\"urn:example:x\"],\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"X\"}]}";
        const Reply refused_class = request(port, "POST", BASE, no_class);
        check(refused_class.answered && refused_class.status == 400 && refused_class.member("cause", "\"MANDATORY_IE_MISSING\""),
              "7e6320078693 an MBS User Service has exactly one service class, a body without it is refused: 400 MANDATORY_IE_MISSING (got " + std::to_string(refused_class.status) + ")");
        const std::string no_type = "{\"extServiceIds\":[\"urn:example:x\"],\"servClass\":\"c\",\"servAnnModes\":[\"PASSED_BACK\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"X\"}]}";
        const Reply refused_type = request(port, "POST", BASE, no_type);
        check(refused_type.answered && refused_type.status == 400 && refused_type.member("cause", "\"MANDATORY_IE_MISSING\""),
              "e48fcab34fe1 an MBS User Service has exactly one service type, a body without it is refused: 400 MANDATORY_IE_MISSING (got " + std::to_string(refused_type.status) + ")");
        const std::string no_ids = "{\"extServiceIds\":[],\"servClass\":\"c\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"X\"}]}";
        const Reply refused_ids = request(port, "POST", BASE, no_ids);
        check(refused_ids.answered && refused_ids.status == 400, "14a4564ad413 an MBS User Service has one or more external service identifiers, an empty set is refused: 400 (got " + std::to_string(refused_ids.status) + ")");
        const Reply two_ids = request(port, "POST", BASE, "{\"extServiceIds\":[\"urn:example:a\",\"urn:example:b\"],\"servClass\":\"c\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],"
                                                          "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"X\"}]}");
        check(two_ids.status == 201 && matches(two_ids.body, "\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:a\"\\s*,\\s*\"urn:example:b\"\\s*\\]"),
              "14a4564ad413 the external service identifiers that the Application Provider assigned are kept as they were given, more than one (got " + std::to_string(two_ids.status) + ")");
        const Reply no_language = request(port, "POST", BASE, service("urn:example:nolang", "No language"));
        check(no_language.status == 201 && !no_language.member("mainServLang", ".*"), "6e852edff3e3 the main service language has no value when the Application Provider gave none (cardinality 0..1)");
        check(got.member("mainServLang", "\"eng\""), "6e852edff3e3 the main service language that the Application Provider gave is the one of the service");

        /* The update (PUT): the body is the updated representation, which replaces the one of the resource, and it is answered 200 with that representation. */
        const Reply put = request(port, "PUT", path, service("urn:example:two", "Second"));
        check(put.answered && put.status == 200, "d1f49e371b77 ac75cc30ae73 fb177141f1c2 a0d41069a6f4 f3dfedfda8c3 d721570a84d8 602735e8375a the PUT of the updated MBS User Service is answered 200 (got " +
                                                  std::to_string(put.status) + ")");
        check(put.member("servName", "\"Second\"") && matches(put.body, "\"extServiceIds\"\\s*:\\s*\\[\\s*\"urn:example:two\"\\s*\\]"),
              "d1f49e371b77 ac75cc30ae73 fb177141f1c2 the response body has the representation of the updated resource");
        const Reply after_put = request(port, "GET", path);
        check(after_put.member("servName", "\"Second\"") && !after_put.member("servName", "\"First\"") && !after_put.member("mainServLang", ".*"),
              "eef55ff993d8 61c6cf334220 the body of the PUT is the updated representation, it replaces the one of the resource: the main service language that it does not have is gone");
        const Reply put_type = request(port, "PUT", path, service("urn:example:two", "Second", std::string(), "MULTICAST"));
        check(put_type.answered && put_type.status == 400 && request(port, "GET", path).member("servType", "\"BROADCAST\""),
              "e48fcab34fe1 the service type is immutable: a PUT with another one is refused with 400 and the type stays (got " + std::to_string(put_type.status) + ")");

        /* The modification (PATCH): the MBSUserServicePatch is applied and the success is a 200 with the updated representation (or a 204 with no content). */
        const Reply patch = request(port, "PATCH", path, "{\"mainServLang\":\"fra\"}", "application/merge-patch+json");
        check(patch.answered && patch.status == 200 && patch.member("mainServLang", "\"fra\"") && patch.member("servName", "\"Second\""),
              "18d37510f79c 1f35b1360121 2641908edfd4 the PATCH is answered 200 with the representation of the modified resource, the attribute that it names changed and the others as they were (got " +
              std::to_string(patch.status) + ")");
        check((patch.status == 204 && patch.body.empty()) || (patch.status == 200 && patch.member("mainServLang", "\"fra\"")),
              "d3da6430cfd3 7ec4e74038af c9a8451f4386 the success of a PATCH is a 200 with the representation or a 204 with no content in the body (got " + std::to_string(patch.status) + ")");
        check(request(port, "GET", path).member("mainServLang", "\"fra\""), "18d37510f79c the modification is the state of the resource that a later GET returns");
        const Reply patch_type = request(port, "PATCH", path, "{\"servType\":\"MULTICAST\"}", "application/merge-patch+json");
        check(patch_type.answered && patch_type.status == 400, "e48fcab34fe1 the service type is immutable: a PATCH that names another one is refused with 400 (got " + std::to_string(patch_type.status) + ")");

        /* The deletion: 204 with no body, and the resource is gone. */
        const Reply deleted = request(port, "DELETE", path);
        check(deleted.answered && deleted.status == 204 && deleted.body.empty(), "5164b378dad7 9469cf67151a 1d7b46ce5b2c the DELETE of the Individual MBS User Service is answered 204 with no body (got " + std::to_string(deleted.status) + ")");
        check(request(port, "GET", path).status == 404, "5164b378dad7 the MBS User Service is deleted: a GET of it is 404");

        /* No custom operation and no resource below the Individual MBS User Service: nothing is served at such a path. */
        const std::string live = identifierOf(again);
        check(request(port, "POST", std::string(BASE) + ":custom", "{}").status == 404, "0ab235a572ef a custom operation without an associated resource is not defined: 404");
        check(request(port, "POST", std::string(BASE) + "/" + live + ":custom", "{}").status == 405 && request(port, "POST", std::string(BASE) + "/" + live + "/custom", "{}").status == 404,
              "7a0c7462c5ba a custom operation of the Individual MBS User Service resource is not defined, nothing is served at such a path: 405 for the name after a colon (a POST is no method of the resource, the name is part of its identifier), 404 for a path below it");
        check(request(port, "GET", std::string(BASE) + "/" + live + "/sub-resource").status == 404, "7a0c7462c5ba no resource below the Individual MBS User Service is served: 404");
        check(request(port, "GET", std::string(BASE) + "/" + live).status == 200, "7a0c7462c5ba the Individual MBS User Service itself is still served after those requests");

        /* No optional feature: an offer of features is answered with none supported, and no offer is not answered. */
        const Reply offered = request(port, "POST", BASE, service("urn:example:features", "Features", "\"suppFeat\":\"1\""));
        check(offered.status == 201 && offered.member("suppFeat", "\"0\""), "bcf8ee46a24c d17b8261ebbe a feature that the consumer offers is not supported, the negotiation of clause 6.6 of TS 29.500 answers none: suppFeat 0 (got " + std::to_string(offered.status) + ")");
        const Reply not_offered = request(port, "POST", BASE, service("urn:example:nofeatures", "No features"));
        check(not_offered.status == 201 && !not_offered.member("suppFeat", ".*"), "bcf8ee46a24c without an offer there is no negotiation and no suppFeat in the answer");
        const Reply put_offered = request(port, "PUT", std::string(BASE) + "/" + live, service("urn:example:features", "Features", "\"suppFeat\":\"7\""));
        check(put_offered.status == 200 && put_offered.member("suppFeat", "\"0\""), "d17b8261ebbe the PUT negotiates the same way: none supported (got " + std::to_string(put_offered.status) + ")");
    }

    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
