/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the libcurl wrapper's trust setting, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers Curl::setCaFile(): every HTTP request that the MBSF makes goes through Curl, among them the POST of the object manifest to the MBSTF's
 * push endpoint (Nmb2), and the certificates that an HTTPS server is verified against are the ones that the setting names (TS 26.517 V19.3.0
 * clause 8.2.1.1: "TLS [24] shall be supported on these interfaces"). The HTTPS server of rt-common-shared, started with a certificate that
 * exists for this test alone, stands in for the MBSTF. The same Curl object makes every request, since the MBSF reuses its handles: a setting
 * that is changed or cleared has to take effect on the next one, for a GET and for a POST.
 *
 * A request that fails says why in the log: the text of libcurl's result and the detail that it writes for it, which for a certificate that an
 * authority did not sign names the certificate failure, where the result code alone is the same for every certificate that is refused. */

#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <HTTPRequest.hh>
#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "Curl.hh"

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

static const char *const UNTRUSTED_CERTIFICATE_PEM =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIBfzCCASWgAwIBAgIUaAW7j1KSlx+K4I2ZauIe+WpAP8EwCgYIKoZIzj0EAwIw\n"
    "FDESMBAGA1UEAwwJdW50cnVzdGVkMCAXDTI2MTIwMTEyMDIyMloYDzIxMjYxMTA3\n"
    "MTIwMjIyWjAUMRIwEAYDVQQDDAl1bnRydXN0ZWQwWTATBgcqhkjOPQIBBggqhkjO\n"
    "PQMBBwNCAASuHnmdJrwFhCeKxLrkD9pzu14i2lRSiNv4YQwsegOVuUmJwgk9jKfx\n"
    "Q5I+2aVQgt1zDKAa+CtInAPVpzsoOzt6o1MwUTAdBgNVHQ4EFgQU4U7yAaJ3uJWD\n"
    "A8qHSvUQgJDwY8UwHwYDVR0jBBgwFoAU4U7yAaJ3uJWDA8qHSvUQgJDwY8UwDwYD\n"
    "VR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAgNIADBFAiBRmnZArgvegfasDiua9YSH\n"
    "q5nGEgtQVTxDOnJx7v4AaQIhAOIh+JPOrWz1THWvRG8xX8UQ/rD2AwU0TYRoZj/6\n"
    "Tgqo\n"
    "-----END CERTIFICATE-----\n";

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
    HTTPResponse doRequest(const HTTPRequest &, const HTTPServer &) override
    {
        const std::string text("tls ok");
        HTTPResponse response(std::vector<char>(text.begin(), text.end()));
        response.statusCode(200);
        return response;
    }
};

std::string writeFile(const std::string &dir, const std::string &name, const std::string &text)
{
    const std::string path = dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

bool answeredGet(Curl &curl, const std::string &url)
{
    const long n = curl.get(url, std::chrono::seconds(5));
    return n >= 0 && curl.getResponseCode() == 200;
}

bool answeredPost(Curl &curl, const std::string &url)
{
    const long n = curl.post(url, std::chrono::seconds(5), std::string("{}"), std::string("application/json"));
    return n >= 0 && curl.getResponseCode() == 200;
}

/* Everything that \p fn writes to standard output and standard error, which is where the log of a test process goes. */
std::string capturedLog(const std::function<void()> &fn)
{
    std::fflush(stdout);
    std::fflush(stderr);
    char name[] = "/tmp/mbsf-curllog-XXXXXX";
    const int fd = mkstemp(name);
    const int saved_out = dup(1), saved_err = dup(2);
    dup2(fd, 1);
    dup2(fd, 2);
    fn();
    std::fflush(stdout);
    std::fflush(stderr);
    dup2(saved_out, 1);
    dup2(saved_err, 2);
    close(saved_out);
    close(saved_err);
    close(fd);
    std::ifstream in(name, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    ::unlink(name);
    return text;
}

} // namespace

int main()
{
    char dir_template[] = "/tmp/mbsf-curltls-XXXXXX";
    const std::string dir(mkdtemp(dir_template));
    const std::string cert = writeFile(dir, "cert.pem", TEST_CERTIFICATE_PEM);
    const std::string key = writeFile(dir, "key.pem", TEST_KEY_PEM);
    const std::string untrusted = writeFile(dir, "untrusted.pem", UNTRUSTED_CERTIFICATE_PEM);

    auto handler = std::make_shared<OkHandler>();
    unsigned short port = 0;
    std::unique_ptr<HTTPServer> server;
    const unsigned short base = 29000 + static_cast<unsigned short>(::getpid() % 2000);
    for (unsigned short candidate = base; candidate < base + 100 && !server; candidate++) {
        try {
            server = std::make_unique<HTTPServer>(SockAddr(AF_INET, "127.0.0.1", candidate), handler, HTTPServer::TlsConfig{cert, key, std::nullopt});
            port = candidate;
        } catch (const std::exception &) {
        }
    }
    check(server != nullptr, "an HTTPS server starts on the loopback address");
    const std::string url = "https://localhost:" + std::to_string(port) + "/x";
    Curl curl;

    Curl::setCaFile("");
    check(Curl::caFile().empty(), "no trust file is set at first");
    check(!answeredGet(curl, url), "with no trust file, a GET to a server whose certificate libcurl does not trust is refused");
    check(!answeredPost(curl, url), "and so is a POST");
    Curl::setCaFile(cert);
    check(Curl::caFile() == cert, "the trust file that was set is the one reported");
    check(answeredGet(curl, url), "with the server's certificate in the trust file, the same Curl object's GET is answered over HTTPS");
    check(answeredPost(curl, url), "and its POST");
    Curl::setCaFile(untrusted);
    check(!answeredGet(curl, url) && !answeredPost(curl, url), "with another certificate in the trust file, the next GET and POST are refused at the handshake");
    Curl::setCaFile(cert);
    check(answeredPost(curl, url), "and with the right one again a POST is answered");
    Curl::setCaFile("");
    check(!answeredGet(curl, url) && !answeredPost(curl, url), "clearing the setting puts libcurl's default back on the reused handle, which refuses the server again");

    /* What the log says of a refused certificate: the text of libcurl's result and the detail that it writes for it. */
    Curl::setCaFile(untrusted);
    const std::string refused_get = capturedLog([&]() { curl.get(url, std::chrono::seconds(5)); });
    check(refused_get.find("curl_easy_perform() [GET " + url + "] failed:") != std::string::npos, "a GET that fails is logged with its URL and libcurl's text");
    check(refused_get.find("SSL certificate") != std::string::npos, "and the log names the certificate failure that libcurl found, with another certificate in the trust file");
    const std::string refused_post = capturedLog([&]() { curl.post(url, std::chrono::seconds(5), std::string("{}"), std::string("application/json")); });
    check(refused_post.find("curl_easy_perform() [POST " + url + "] failed:") != std::string::npos && refused_post.find("SSL certificate") != std::string::npos,
          "and so is a POST");
    Curl::setCaFile(cert);
    bool answered_with_log_captured = false;
    const std::string accepted = capturedLog([&]() { answered_with_log_captured = answeredGet(curl, url) && answeredPost(curl, url); });
    check(answered_with_log_captured, "the right certificate is answered, GET and POST, with the log captured");
    check(accepted.find("failed") == std::string::npos && accepted.find("ERROR") == std::string::npos, "and a request that succeeds writes no error to the log");

    server.reset();
    for (const auto &name : {"cert.pem", "key.pem", "untrusted.pem"}) ::unlink((dir + "/" + name).c_str());
    ::rmdir(dir.c_str());

    std::printf("Test: Curl TLS Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
