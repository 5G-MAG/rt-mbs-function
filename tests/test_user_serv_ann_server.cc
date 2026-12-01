/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: starting a server of the co-located MBS AF, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers startUserServAnnServer(): the server of the co-located MBS AF is HTTPS when it is given a certificate (TS 26.517 V19.3.0
 * clause 8.2.1.1: "TLS [24] shall be supported on these interfaces"), and when that certificate cannot be used it is not started, and
 * not started as cleartext HTTP either; without a certificate it is the plain server it was. What HTTPServer does over TLS is covered by
 * the tests of rt-common-shared; this covers what the MBSF decides. The certificate and keys exist for this test alone. */

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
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

static const char *const UNRELATED_KEY_PEM =
    "-----BEGIN EC PRIVATE KEY-----\n"
    "MHcCAQEEIEkjUjqTVK9BzjZp1vSFBd6MzpnCMtKEQvdnBMERCE5ToAoGCCqGSM49\n"
    "AwEHoUQDQgAErh55nSa8BYQnisS65A/ac7teItpUUojb+GEMLHoDlblJicIJPYyn\n"
    "8UOSPtmlUILdcwygGvgrSJwD1ac7KDs7eg==\n"
    "-----END EC PRIVATE KEY-----\n";

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

namespace {

class NothingHandler : public HTTPRequestHandler {
public:
    HTTPResponse doRequest(const HTTPRequest &, const reftools::common::httpxpp::HTTPServer &) override { return HTTPResponse(); }
};

std::string writeFile(const std::string &dir, const std::string &name, const std::string &text)
{
    const std::string path = dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

} // namespace

int main()
{
    char dir_template[] = "/tmp/mbsf-tls-XXXXXX";
    const std::string dir(mkdtemp(dir_template));
    const std::string cert = writeFile(dir, "cert.pem", TEST_CERTIFICATE_PEM);
    const std::string key = writeFile(dir, "key.pem", TEST_KEY_PEM);
    const std::string other_key = writeFile(dir, "other-key.pem", UNRELATED_KEY_PEM);
    const std::string empty = writeFile(dir, "empty.pem", "");
    auto handler = std::make_shared<NothingHandler>();
    const unsigned short base = 26000 + static_cast<unsigned short>(::getpid() % 2000);

    {
        std::string error;
        std::shared_ptr<HTTPServer> server;
        for (unsigned short port = base; port < base + 50 && !server; port++) {
            error.clear();
            server = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.1", port), handler,
                                            HTTPServer::TlsConfig{cert, key, std::nullopt}, error);
        }
        check(server != nullptr && error.empty(), "a server given a certificate and a key is started");
        check(server && server->tlsEnabled(), "and it is a TLS server");
    }
    {
        std::string error;
        auto plain = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.1", base + 100), handler, std::nullopt, error);
        check(plain != nullptr && error.empty() && !plain->tlsEnabled(), "a server given no certificate is the plain HTTP server");
    }

    struct Bad { const char *what; HTTPServer::TlsConfig config; } bad[] = {
        {"a missing certificate file", {dir + "/absent.pem", key, std::nullopt}},
        {"a missing key file", {cert, dir + "/absent.pem", std::nullopt}},
        {"an empty certificate file", {empty, key, std::nullopt}},
        {"an empty key file", {cert, empty, std::nullopt}},
        {"a key that is not the certificate's", {cert, other_key, std::nullopt}},
        {"a tls block with no files", {"", "", std::nullopt}},
    };
    for (const auto &b : bad) {
        std::string error;
        auto server = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.1", base + 200), handler, b.config, error);
        check(server == nullptr && !error.empty(), std::string(b.what) + " leaves the server unstarted, with a reason, and not as cleartext");
    }

    for (const auto &name : {"cert.pem", "key.pem", "other-key.pem", "empty.pem"}) ::unlink((dir + "/" + name).c_str());
    ::rmdir(dir.c_str());

    std::printf("Test: UserServAnnServer Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
