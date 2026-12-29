/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the redirection of the requests of the Nmbsf APIs, test of the daemon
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

/* Cases d11e932a08fe (Nmbsf_MBSUserService_Retrieve), f01c4fcf3dec (Nmbsf_MBSUserService_Update), 28e8cd34f488 (Nmbsf_MBSUserService_Delete), e8d4866fc77b
 * (Nmbsf_MBSUserDataIngestSession_Retrieve), bf68dd5a4424 (Nmbsf_MBSUserDataIngestSession_Update) and 4ebde0b186bf (Nmbsf_MBSUserDataIngestSession_Delete): when
 * the MBSF determines that a request is to be redirected, it answers with an HTTP redirect response. The specifications say that it may, and none says when, so
 * the MBSF redirects what its configuration (mbsf.redirects) names: the test gives it an entry for each of the two APIs and sends the requests of every method
 * of every operation to the real open5gs-mbsfd (its path is the first argument), with no other function, as the redirection comes before the handler.
 *
 * TS 29.580 V19.6.0 clause 5.2.2.3.2: “If the MBSF determines that the received HTTP GET request needs to be redirected, the MBSF shall respond with an HTTP redirect response, as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “If the MBSF determines that the received HTTP PUT or PATCH request message needs to be redirected, the MBSF shall respond with an HTTP redirect response, as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.580 V19.6.0 clause 5.2.2.5.2: “If the MBSF determines that the received HTTP DELETE request needs to be redirected, the MBSF shall respond with an HTTP redirect response, as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.580 V19.6.0 clause 5.3.2.3.2: “If the MBSF determines that the received HTTP GET request message needs to be redirected, the MBSF shall respond with an HTTP redirect response as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “If the MBSF determines that the received HTTP PUT or PATCH request needs to be redirected, the MBSF shall respond with an HTTP redirect response, as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.580 V19.6.0 clause 5.3.2.5.2: “If the MBSF determines that the received HTTP DELETE request message needs to be redirected, the MBSF shall respond with an HTTP redirect response as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 * TS 29.500 V19.7.1 clause 6.10.9.1: “When an HTTP server or SCP redirects an HTTP request (i.e. service request or notification/callback request) to a different target NF service instance, the URI of the target NF service instance towards which the request is redirected shall be given by the Location header field of the 307 Temporary Redirect or 308 Permanent Redirect response. When redirecting a request to a different NF instance (e.g. in a same NF set), the NF (service) instance ID of the target NF (service) instance towards which the request is redirected should be indicated in the 3gpp-Sbi-Target-Nf-Id header of the 307 Temporary Redirect or 308 Permanent Redirect response; it may be indicated otherwise (e.g. when redirecting a request to a different NF service instance of the same NF instance and overload control is to be performed per NF service instance). The HTTP client should then send the HTTP request towards the new target NF service instance using the same or a different SCP.”
 */

#include "DaemonHarness.hh"

using namespace daemonharness;

static const char *const NF_INSTANCE = "54804518-4191-46b3-955c-ac631f953ed8";
static const char *const SERVICE_ROOT = "http://127.0.0.59:7777";
static const char *const INGEST_ROOT = "http://127.0.0.60:7777";

/* One request that the entry of the configuration for \p path redirects: the answer has the \p status, the Location of the same resource at \p root and the
 * 3gpp-Sbi-Target-Nf-Id header of the instance that the entry names. */
static void redirected(unsigned port, const std::string &ids, const std::string &method, const std::string &path, int status, const std::string &root,
                       const std::string &body = std::string())
{
    const Reply r = request(port, method, path, body);
    const std::string what = ids + " the " + method + " of " + path;
    check(r.answered && r.status == status, what + " is answered with the redirect response " + std::to_string(status) + " (got " + std::to_string(r.status) + ")");
    check(r.header("location") == root + path, what + " is redirected to the same resource at the other instance (Location " + r.header("location") + ")");
    check(r.header("3gpp-sbi-target-nf-id") == std::string("nfinst=") + NF_INSTANCE,
          what + " names the instance it is redirected to in the 3gpp-Sbi-Target-Nf-Id header (got " + r.header("3gpp-sbi-target-nf-id") + ")");
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-redirect");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    const unsigned port = freePort();
    Daemon d;
    const std::string entries = std::string("  redirects:\n"
                                            "    - apiRoot: ") + SERVICE_ROOT + "\n      status: 307\n      nfInstanceId: " + NF_INSTANCE + "\n      path: /nmbsf-mbs-us\n"
                                            "    - apiRoot: " + INGEST_ROOT + "\n      status: 308\n      nfInstanceId: " + NF_INSTANCE + "\n      path: /nmbsf-mbs-ud-ingest\n";
    const bool up = start(d, argv[1], port, 30, entries);
    check(up, "the daemon starts with a redirect entry for each of the Nmbsf_MBSUserService and the Nmbsf_MBSUserDataIngestSession APIs");
    if (up) {
        const std::string us = "/nmbsf-mbs-us/v1/mbs-user-services/svc-1";
        const std::string ing = "/nmbsf-mbs-ud-ingest/v1/sessions/ing-1";
        const std::string patch_body = "[{\"op\":\"replace\",\"path\":\"/servClass\",\"value\":\"https://www.example.org/other\"}]";

        redirected(port, "d11e932a08fe", "GET", us, 307, SERVICE_ROOT);
        redirected(port, "d11e932a08fe", "GET", "/nmbsf-mbs-us/v1/mbs-user-services", 307, SERVICE_ROOT);
        redirected(port, "f01c4fcf3dec", "PUT", us, 307, SERVICE_ROOT, "{\"extServiceIds\":[\"urn:example:service\"]}");
        redirected(port, "f01c4fcf3dec", "PATCH", us, 307, SERVICE_ROOT, patch_body);
        redirected(port, "28e8cd34f488", "DELETE", us, 307, SERVICE_ROOT);

        redirected(port, "e8d4866fc77b", "GET", ing, 308, INGEST_ROOT);
        redirected(port, "bf68dd5a4424", "PUT", ing, 308, INGEST_ROOT, "{\"mbsUserServId\":\"svc-1\",\"mbsDisSessInfos\":{}}");
        redirected(port, "bf68dd5a4424", "PATCH", ing, 308, INGEST_ROOT, patch_body);
        redirected(port, "4ebde0b186bf", "DELETE", ing, 308, INGEST_ROOT);

        /* A path that neither entry names (the entries match whole path segments) is not redirected. */
        const Reply other = request(port, "GET", "/nmbsf-mbs-unknown/v1/x");
        check(other.answered && other.status != 307 && other.status != 308 && other.header("location").empty(),
              "d11e932a08fe a request for a path that no entry names is not redirected (got " + std::to_string(other.status) + ")");
    }
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
