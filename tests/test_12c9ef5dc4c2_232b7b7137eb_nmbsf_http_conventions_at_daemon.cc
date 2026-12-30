/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the HTTP of the Nmbsf APIs, test of the daemon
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

/* Cases whose rows these tests prove as well:
 * Case 2c06d102f659:
 * TS 26.517 V19.3.0 clause 8.2.1.2: "The HTTP protocol version used to invoke Nmbsf service operations on the MBSF at reference point Nmb10 is specified in clauses 6.1.2.1 and 6.2.2.1 of TS 29.580 [17]."
 */

/* Cases 12c9ef5dc4c2 232b7b7137eb (HTTP/2 and its transport), 62416f2e2590 b4d18d190b14 (JSON and its content type), 83fee1f2f1e0 ca27d6fd8003 (the error
 * responses of the Nmbsf_MBSUserService API) and 2f7e5d24c1bc be1b807b502c (the error responses of the Nmbsf_MBSUserDataIngestSession API).
 *
 * Starts the real open5gs-mbsfd (its path is the first argument) with no NRF, MB-SMF or MBSTF, connects to its SBI server with HTTP/2 over TCP and sends
 * requests to the two Nmbsf APIs. The answers to the requests that fail before any other function is needed are what the clauses are about: the protocol
 * version that the connection has, the content type of the bodies and the ProblemDetails of the errors, for the HTTP methods whose status codes table 5.2.7.1-1
 * of TS 29.500 makes mandatory.
 *
 * TS 29.580 V19.6.0 clause 6.1.2.1: "HTTP/2, IETF RFC 9113 [11], shall be used as specified in clause 5 of 3GPP TS 29.500 [4]."
 * TS 29.580 V19.6.0 clause 6.1.2.1: "HTTP/2 shall be transported as specified in clause 5.3 of 3GPP TS 29.500 [4]."
 * TS 29.500 V19.7.1 clause 5.3: "The Transmission Control Protocol as described in IETF RFC 793 [6] shall be used as transport protocol as required by HTTP/2 (see IETF RFC 9113 [7])."
 * TS 29.580 V19.6.0 clause 6.1.2.2.2: “JSON, IETF RFC 8259 [12], shall be used as content type of the HTTP bodies specified in the present specification as specified in clause 5.4 of 3GPP TS 29.500 [4]. The use of the JSON format shall be signalled by the content type "application/json".”
 * TS 29.580 V19.6.0 clause 6.1.2.2.2: “The "Problem Details" JSON object shall be used to indicate additional details of the error in an HTTP response body and shall be signalled by the content type "application/problem+json", as defined in IETF RFC 9457 [13].”
 * TS 29.580 V19.6.0 clause 6.2.2.2.2: “The "Problem Details" JSON object shall be used to indicate additional details of the error in a HTTP response body and shall be signalled by the content type "application/problem+json", as defined in IETF RFC 9457 [13].”
 * TS 29.580 V19.6.0 clause 6.1.7.1: "For the Nmbsf_MBSUserService API, HTTP error responses shall be supported as specified in clause 4.8 of 3GPP TS 29.501 [5]. Protocol errors and application errors specified in table 5.2.7.2-1 of 3GPP TS 29.500 [4] shall be supported for an HTTP method if the corresponding HTTP status codes are specified as mandatory for that HTTP method in table 5.2.7.1-1 of 3GPP TS 29.500 [4]."
 * TS 29.580 V19.6.0 clause 6.2.7.1: "For the Nmbsf_MBSUserDataIngestSession API, HTTP error responses shall be supported as specified in clause 4.8 of 3GPP TS 29.501 [5]. Protocol errors and application errors specified in table 5.2.7.2-1 of 3GPP TS 29.500 [4] shall be supported for an HTTP method if the corresponding HTTP status codes are specified as mandatory for that HTTP method in table 5.2.7.1-1 of 3GPP TS 29.500 [4]."
 * TS 29.500 V19.7.1 Table 5.2.7.1-1: "400 Bad Request | M | M | M | M | M | M"
 * TS 29.500 V19.7.1 Table 5.2.7.1-1: "404 Not Found | M | M | M | M | M | M"
 * TS 29.500 V19.7.1 Table 5.2.7.1-1: "406 Not Acceptable | N/A | M | N/A | N/A | N/A | SS"
 * TS 29.500 V19.7.1 Table 5.2.7.1-1: "415 Unsupported Media Type | N/A | N/A | M | M | M | SS"
 */

#include "DaemonHarness.hh"

using namespace daemonharness;

static const char *const US = "/nmbsf-mbs-us/v1/mbs-user-services";
static const char *const INGEST = "/nmbsf-mbs-ud-ingest/v1/sessions";

/* The text has a match for the regular expression \p expression. */
static bool matches(const std::string &text, const std::string &expression) { return std::regex_search(text, std::regex(expression)); }

/* The HTTP version that a GET over a connection that starts as HTTP/2 (prior knowledge, no TLS) was answered with, as libcurl reports it; 0 when not answered. */
static long versionOf(unsigned port, const std::string &path)
{
    CURL *h = curl_easy_init();
    if (!h) return 0;
    std::string body;
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 30L);
    long version = 0;
    if (curl_easy_perform(h) == CURLE_OK) curl_easy_getinfo(h, CURLINFO_HTTP_VERSION, &version);
    curl_easy_cleanup(h);
    return version;
}

/* The answer is an error response with the status \p status: a ProblemDetails of that status, signalled by application/problem+json. */
static bool isProblem(const Reply &reply, long status)
{
    return reply.answered && reply.status == status && reply.header("content-type").rfind("application/problem+json", 0) == 0 && reply.member("status", std::to_string(status)) &&
           matches(reply.body, "^\\s*\\{") && reply.member("title", "\"[^\"]+\"");
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-http-conventions");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    const unsigned port = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30);
    check(up, "the daemon starts with the two Nmbsf APIs on its SBI server");
    if (up) {
        const std::string body = "{\"extServiceIds\":[\"urn:example:service\"],\"servClass\":\"https://www.example.org/service-class\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],"
                                 "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Service\"}]}";
        const Reply created = request(port, "POST", US, body);
        const std::string path = pathOf(created.header("location"));

        /* HTTP/2 over TCP: a connection that starts as HTTP/2 is served as HTTP/2, for both APIs. */
        check(versionOf(port, US) == CURL_HTTP_VERSION_2_0, "2c06d102f659 12c9ef5dc4c2 232b7b7137eb the Nmbsf_MBSUserService API is served over HTTP/2 on a TCP connection that starts as HTTP/2 (version " + std::to_string(versionOf(port, US)) + ")");
        check(versionOf(port, INGEST) == CURL_HTTP_VERSION_2_0, "2c06d102f659 12c9ef5dc4c2 232b7b7137eb the Nmbsf_MBSUserDataIngestSession API is served over HTTP/2 on a TCP connection that starts as HTTP/2 (version " + std::to_string(versionOf(port, INGEST)) + ")");

        /* JSON, signalled by application/json: the representations that the APIs answer are JSON objects or arrays. */
        const Reply got = request(port, "GET", path);
        check(got.answered && got.status == 200 && got.header("content-type") == "application/json" && matches(got.body, "^\\s*\\{") && matches(got.body, "\\}\\s*$"),
              "62416f2e2590 b4d18d190b14 the representation that the Nmbsf_MBSUserService API answers is a JSON object with the content type application/json (got " + got.header("content-type") + ")");
        check(created.status == 201 && created.header("content-type") == "application/json" && matches(created.body, "^\\s*\\{"),
              "62416f2e2590 b4d18d190b14 the body of the 201 is JSON, signalled by application/json (got " + created.header("content-type") + ")");
        const Reply all = request(port, "GET", INGEST);
        check(all.answered && all.status == 200 && all.header("content-type") == "application/json" && matches(all.body, "^\\s*\\["),
              "62416f2e2590 b4d18d190b14 the collection of the Nmbsf_MBSUserDataIngestSession API is a JSON array with the content type application/json (got " + all.header("content-type") + ")");
        const Reply xml = request(port, "GET", path, std::string(), "application/json", {"Accept: application/xml"});
        check(xml.answered && xml.status == 406, "62416f2e2590 JSON is the content type of the bodies of the API: a request that accepts nothing else is refused with 406 (got " + std::to_string(xml.status) + ")");
        const Reply as_json_accept = request(port, "GET", path, std::string(), "application/json", {"Accept: application/json"});
        check(as_json_accept.answered && as_json_accept.status == 200 && as_json_accept.header("content-type") == "application/json", "b4d18d190b14 a request that accepts application/json is answered with it");
        const Reply not_json = request(port, "POST", US, body, "text/plain");
        check(isProblem(not_json, 415), "62416f2e2590 a request body that is not JSON is refused with 415 and a ProblemDetails (got " + std::to_string(not_json.status) + ")");

        /* The error responses of the Nmbsf_MBSUserService API for the methods whose status codes are mandatory in table 5.2.7.1-1: a ProblemDetails signalled by
         * application/problem+json. */
        check(isProblem(request(port, "POST", US, "{\"extServiceIds\":"), 400), "83fee1f2f1e0 ca27d6fd8003 400 for a POST whose body is not JSON, a ProblemDetails");
        check(isProblem(request(port, "PUT", path, "{\"extServiceIds\":"), 400), "83fee1f2f1e0 ca27d6fd8003 400 for a PUT whose body is not JSON, a ProblemDetails");
        check(isProblem(request(port, "PATCH", path, "{\"extServiceIds\":", "application/merge-patch+json"), 400), "83fee1f2f1e0 ca27d6fd8003 400 for a PATCH whose body is not JSON, a ProblemDetails");
        check(isProblem(request(port, "GET", "/nmbsf-mbs-us/v9/mbs-user-services"), 400), "83fee1f2f1e0 ca27d6fd8003 400 for a GET of an API version that the MBSF does not serve, a ProblemDetails");
        check(isProblem(request(port, "DELETE", "/nmbsf-mbs-us/v9/mbs-user-services/x"), 400), "83fee1f2f1e0 ca27d6fd8003 400 for a DELETE of an API version that the MBSF does not serve, a ProblemDetails");
        const std::string unknown = std::string(US) + "/no-such-service";
        check(isProblem(request(port, "GET", unknown), 404), "83fee1f2f1e0 ca27d6fd8003 404 for a GET of a resource that does not exist, a ProblemDetails");
        check(isProblem(request(port, "PUT", unknown, body), 404), "83fee1f2f1e0 ca27d6fd8003 404 for a PUT of a resource that does not exist, a ProblemDetails");
        check(isProblem(request(port, "PATCH", unknown, "{}", "application/merge-patch+json"), 404), "83fee1f2f1e0 ca27d6fd8003 404 for a PATCH of a resource that does not exist, a ProblemDetails");
        check(isProblem(request(port, "DELETE", unknown), 404), "83fee1f2f1e0 ca27d6fd8003 404 for a DELETE of a resource that does not exist, a ProblemDetails");
        check(isProblem(request(port, "GET", path, std::string(), "application/json", {"Accept: application/xml"}), 406), "83fee1f2f1e0 ca27d6fd8003 406 for a GET that accepts no media type that the API has, a ProblemDetails");
        check(isProblem(request(port, "POST", US, body, "text/plain"), 415), "83fee1f2f1e0 ca27d6fd8003 415 for a POST whose body has a media type that the API does not have, a ProblemDetails");
        check(isProblem(request(port, "PUT", path, body, "text/plain"), 415), "83fee1f2f1e0 ca27d6fd8003 415 for a PUT whose body has a media type that the API does not have, a ProblemDetails");
        check(isProblem(request(port, "PATCH", path, "{}", "text/plain"), 415), "83fee1f2f1e0 ca27d6fd8003 415 for a PATCH whose body has a media type that the API does not have, a ProblemDetails");
        check(isProblem(request(port, "POST", US, "{\"padding\":\"a\"}"), 400) && request(port, "POST", US, "{\"padding\":\"a\"}").member("cause", "\"MANDATORY_IE_MISSING\""),
              "83fee1f2f1e0 ca27d6fd8003 400 for a body that lacks what the data type has to have, a ProblemDetails with the application error as its cause");

        /* The same for the Nmbsf_MBSUserDataIngestSession API. */
        const std::string ingest_body = "{\"mbsUserServId\":\"x\",\"mbsDisSessInfos\":{\"K1\":{\"maxContBitRate\":\"1 Mbps\",\"distrMethod\":\"PACKET\"}}}";
        const std::string no_session = std::string(INGEST) + "/no-such-session";
        check(isProblem(request(port, "POST", INGEST, "{\"mbsUserServId\":"), 400), "2f7e5d24c1bc be1b807b502c 400 for a POST whose body is not JSON, a ProblemDetails");
        check(isProblem(request(port, "PUT", no_session, "{\"mbsUserServId\":"), 404), "2f7e5d24c1bc be1b807b502c a PUT to a session that does not exist is answered 404 and a ProblemDetails, whatever its body");
        check(isProblem(request(port, "GET", "/nmbsf-mbs-ud-ingest/v9/sessions"), 400), "2f7e5d24c1bc be1b807b502c 400 for a GET of an API version that the MBSF does not serve, a ProblemDetails");
        check(isProblem(request(port, "GET", no_session), 404), "2f7e5d24c1bc be1b807b502c 404 for a GET of a session that does not exist, a ProblemDetails");
        check(isProblem(request(port, "PUT", no_session, ingest_body), 404), "2f7e5d24c1bc be1b807b502c 404 for a PUT of a session that does not exist, a ProblemDetails");
        check(isProblem(request(port, "PATCH", no_session, "{}", "application/merge-patch+json"), 404), "2f7e5d24c1bc be1b807b502c 404 for a PATCH of a session that does not exist, a ProblemDetails");
        check(isProblem(request(port, "DELETE", no_session), 404), "2f7e5d24c1bc be1b807b502c 404 for a DELETE of a session that does not exist, a ProblemDetails");
        check(isProblem(request(port, "GET", INGEST, std::string(), "application/json", {"Accept: application/xml"}), 406), "2f7e5d24c1bc be1b807b502c 406 for a GET that accepts no media type that the API has, a ProblemDetails");
        check(isProblem(request(port, "POST", INGEST, ingest_body, "text/plain"), 415), "2f7e5d24c1bc be1b807b502c 415 for a POST whose body has a media type that the API does not have, a ProblemDetails");
        check(isProblem(request(port, "POST", INGEST, "{\"padding\":\"a\"}"), 400), "2f7e5d24c1bc be1b807b502c 400 for a body that lacks what the data type has to have, a ProblemDetails");
        check(isProblem(request(port, "POST", INGEST, ingest_body), 400), "2f7e5d24c1bc be1b807b502c a creation for an MBS User Service that does not exist is answered 400 and a ProblemDetails (the clause names no status for it)");
    }

    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
