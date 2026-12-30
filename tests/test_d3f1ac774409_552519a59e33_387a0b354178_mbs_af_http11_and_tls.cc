/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the endpoints of the MBS AF are HTTP/1.1 endpoints with TLS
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
 * Case a2719d93c7db:
 * TS 26.517 V19.3.0 clause 8.2.1.4: "The endpoint exposed by the MBS AF to the MBSF Application Provider at reference point MBS-1 for the purpose of retrieving User Service Description bundles using the API specified in clause 8A.2 shall comply with the general provisions specified in clause 8.2.1.1."
 */

/* Cases d3f1ac774409 (MBS-11, the endpoint exposed by the MBS AF to the MBSTF), 552519a59e33 (MBS-5, the endpoint exposed to the MBSF Client) and
 * 387a0b354178 (TLS is supported on these interfaces): the HTTP server that the MBSF starts as the co-located MBS AF (startUserServAnnServer()) exposes an
 * HTTP/1.1 endpoint, and serves it with TLS when it is given a certificate and a key. The test starts the server on the loopback interface and calls it as
 * an API client does, with libcurl, once over TLS and once without.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.1: "Content interfaces at reference points specified in the present document shall expose an HTTP/1.1 [21] endpoint to API clients."
 * TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces and, where the option to use cleartext HTTP is available in the version of HTTP selected by the API client, it should opt for HTTPS interactions in preference."
 * TS 26.517 V19.3.0 clause 8.2.1.4: "The endpoint exposed by the MBS AF to the MBSTF at reference point MBS-11 for the purpose of retrieving object manifests and User Service Description bundles shall comply with the general provisions specified in clause 8.2.1.1."
 * TS 26.517 V19.3.0 clause 8.2.1.4: "The endpoint exposed by the MBS AF to the MBSF Client at reference point MBS-5 for the purpose of retrieving User Service Description bundles using the API specified in clause 9.2 shall comply with the general provisions specified in clause 8.2.1.1."
 *
 * The certificate is a self-signed one for localhost, which is accepted here because the test is about the endpoint, not about whom the client trusts. */

#include <unistd.h>

#include <curl/curl.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <optional>
#include <string>

#include <HTTPRequest.hh>
#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "UserServAnnServer.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::common::httpxpp::HTTPRequest;
using reftools::common::httpxpp::HTTPRequestHandler;
using reftools::common::httpxpp::HTTPResponse;
using reftools::common::httpxpp::HTTPServer;
using reftools::common::httpxpp::SockAddr;

static const char *const TEST_CERTIFICATE_PEM =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIBmzCCAUGgAwIBAgIUTjzASTTMsKtMb0seL8Dv3i2aoVIwCgYIKoZIzj0EAwIw\n"
    "FDESMBAGA1UEAwwJbG9jYWxob3N0MCAXDTI2MTIwMTExNTYzM1oYDzIxMjYxMTA3\n"
    "MTE1NjMzWjAUMRIwEAYDVQQDDAlsb2NhbGhvc3QwWTATBgcqhkjOPQIBBggqhkjO\n"
    "PQMBBwNCAAT/faLxKfNOdtRVzZuZZVkKF+zQZdsZwE8Lt40Z34tRLYKwiEzmMpff\n"
    "zdpxKTJrvAbSa2D+GcF2/Tyc1lGzNFrho28wbTAdBgNVHQ4EFgQU3xhGhFUR1kQu\n"
    "dRMdBUiVn8H4CQUwHwYDVR0jBBgwFoAU3xhGhFUR1kQudRMdBUiVn8H4CQUwDwYD\n"
    "VR0TAQH/BAUwAwEB/zAaBgNVHREEEzARgglsb2NhbGhvc3SHBH8AAAEwCgYIKoZI\n"
    "zj0EAwIDSAAwRQIhAOXVZWsS8qxh4hNnZMdku9NRn/JEWBJVwKGFF1Di/e+YAiAf\n"
    "zIvrAmHRlNEDEZPEBrbOfQLbBS7b9QyXrpL8hRK30g==\n"
    "-----END CERTIFICATE-----\n";

static const char *const TEST_KEY_PEM =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgoxGcNlknf0ltsxwe\n"
    "D7iauyu5HiwxE9Azm8VILBjDJ1ehRANCAAT/faLxKfNOdtRVzZuZZVkKF+zQZdsZ\n"
    "wE8Lt40Z34tRLYKwiEzmMpffzdpxKTJrvAbSa2D+GcF2/Tyc1lGzNFrh\n"
    "-----END PRIVATE KEY-----\n";


static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

namespace {

class OkHandler : public HTTPRequestHandler {
public:
    HTTPResponse doRequest(const HTTPRequest &, const HTTPServer &server) override { return server.makeResponse().statusCode(204); }
};

std::string writeFile(const std::string &dir, const std::string &name, const std::string &text)
{
    const std::string path = dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

struct Answer {
    bool ok = false;
    long status = 0;
    long http_version = 0;
};

/* One GET as an API client that accepts HTTP/1.1 only does it. */
Answer get(const std::string &url)
{
    Answer answer;
    CURL *h = curl_easy_init();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(h, CURLOPT_NOBODY, 1L);
    answer.ok = curl_easy_perform(h) == CURLE_OK;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &answer.status);
    curl_easy_getinfo(h, CURLINFO_HTTP_VERSION, &answer.http_version);
    curl_easy_cleanup(h);
    return answer;
}

} // namespace

int main()
{
    char dir_template[] = "/tmp/mbsf-af-http-XXXXXX";
    const std::string dir(mkdtemp(dir_template));
    const std::string cert = writeFile(dir, "cert.pem", TEST_CERTIFICATE_PEM);
    const std::string key = writeFile(dir, "key.pem", TEST_KEY_PEM);
    auto handler = std::make_shared<OkHandler>();
    const unsigned short base = 28000 + static_cast<unsigned short>(::getpid() % 2000);

    {
        std::string error;
        std::shared_ptr<HTTPServer> server;
        unsigned short port = base;
        for (; port < base + 50 && !server; port++) {
            error.clear();
            server = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.1", port), handler, HTTPServer::TlsConfig{cert, key, std::nullopt}, error);
        }
        port--;
        check(server != nullptr && server->tlsEnabled(), "a2719d93c7db 387a0b354178 the MBS AF server is started with TLS when it is given a certificate and a key");
        if (server) {
            const Answer answer = get("https://127.0.0.1:" + std::to_string(port) + "/");
            check(answer.ok && answer.status == 204, "a2719d93c7db 387a0b354178 an API client reaches the MBS AF over TLS");
            check(answer.ok && answer.http_version == CURL_HTTP_VERSION_1_1, "d3f1ac774409 552519a59e33 ef2d923529e0 the endpoint over TLS is an HTTP/1.1 endpoint");
            const Answer cleartext = get("http://127.0.0.1:" + std::to_string(port) + "/");
            check(!cleartext.ok || cleartext.status != 204, "387a0b354178 the address that has TLS configured is not served in cleartext");
        }
    }
    {
        std::string error;
        std::shared_ptr<HTTPServer> server;
        unsigned short port = base + 100;
        for (; port < base + 150 && !server; port++) {
            error.clear();
            server = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.1", port), handler, std::nullopt, error);
        }
        port--;
        check(server != nullptr && !server->tlsEnabled(), "the MBS AF server given no certificate is the plain HTTP server");
        if (server) {
            const Answer answer = get("http://127.0.0.1:" + std::to_string(port) + "/");
            check(answer.ok && answer.status == 204 && answer.http_version == CURL_HTTP_VERSION_1_1, "d3f1ac774409 552519a59e33 ef2d923529e0 the endpoint without TLS is an HTTP/1.1 endpoint");
        }
    }

    std::printf("Test: MbsAfHttp11AndTls Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
