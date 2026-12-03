/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS-11 object locator of the co-located MBS AF, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers Context::userServAnnObjectLocatorForRemote(): the object locator that the MBSF announces to the MBSTF for the announcement bundle of an
 * Ingest Session (MBS-11) names the server of the co-located MBS AF that the MBSTF reaches, and its scheme is the scheme that this server serves.
 * TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces"; one entry of mbsf.mbsaf.server may serve HTTPS while
 * another serves HTTP, and the announced URL has to be fetchable at the address it names.
 *
 * Two real servers are started with the HTTPServer of rt-common-shared, one HTTPS on [::1] and one plain HTTP on 127.0.0.2, and put into a real
 * Context in both orders; the MBSTF is stood for by a receiver at 127.0.0.1, which only the IPv4 server can reach, and by one at ::1, which only
 * the IPv6 server can reach. Each announced URL is also fetched with the MBSF's own Curl, trusting the test certificate. The certificate and
 * the key exist for this test alone. Without IPv6 on the loopback interface the test is skipped (exit code 77). */

#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <HTTPRequest.hh>
#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "Context.hh"
#include "Curl.hh"
#include "UserServAnnServer.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::common::httpxpp::HTTPRequest;
using reftools::common::httpxpp::HTTPRequestHandler;
using reftools::common::httpxpp::HTTPResponse;
using reftools::common::httpxpp::HTTPServer;
using reftools::common::httpxpp::SockAddr;

MBSF_NAMESPACE_START
struct ContextTestAccess {
    static void addUserServAnnServer(Context &context, const std::shared_ptr<HTTPServer> &server) { context.m_userServAnnServers.emplace_back(server); }
};
MBSF_NAMESPACE_STOP

/* Link seam, not test behaviour: Context.o refers to the rest of the MBSF, which refers to App (in the executable, not in libmbsf), a singleton
 * that parses a whole mbsf.yaml and opens the SBI sockets, and so is not constructed here. These five members are never called on the path that
 * this test takes; if one were, the test would stop with abort(). */
#include "App.hh"
MBSF_NAMESPACE_START
const App &App::self() { std::fprintf(stderr, "App::self() reached\n"); std::abort(); }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { std::abort(); }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::abort(); }
MBSF_NAMESPACE_STOP

static const char *const TEST_CERTIFICATE_PEM =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIBtTCCAVugAwIBAgIUD1Gcl3+kOzaWgYsTOezmD00NwGcwCgYIKoZIzj0EAwIw\n"
    "FDESMBAGA1UEAwwJbG9jYWxob3N0MCAXDTI2MTIwMzEwMjgxMloYDzIxMjYxMTA5\n"
    "MTAyODEyWjAUMRIwEAYDVQQDDAlsb2NhbGhvc3QwWTATBgcqhkjOPQIBBggqhkjO\n"
    "PQMBBwNCAAT6AwBy+w6Ky3o8lcG8bmcBwYGZw0gqJIG2Mx4cuaXJd4/ZnMkiP8OP\n"
    "fPuX7bobDYhaTen+9W9GeijuiPl17a6Ao4GIMIGFMB0GA1UdDgQWBBRFnwr6ch8w\n"
    "TtTG3Pd72tAEp6+6VDAfBgNVHSMEGDAWgBRFnwr6ch8wTtTG3Pd72tAEp6+6VDAy\n"
    "BgNVHREEKzApgglsb2NhbGhvc3SHBH8AAAGHBH8AAAKHEAAAAAAAAAAAAAAAAAAA\n"
    "AAEwDwYDVR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAgNIADBFAiEAxF4fb2i5vSBP\n"
    "isgtrmZ0Ccya+jpoPfiuJYUFmINeG8wCIBx797DLxFO6lgEJWduM2Ol4PpX+W1oy\n"
    "Nn7DDhDdaKiq\n"
    "-----END CERTIFICATE-----\n";

static const char *const TEST_KEY_PEM =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgMe5kTNGZclelK0MG\n"
    "WghbIMDH8rnrGuKGRfSbDgkiFXqhRANCAAT6AwBy+w6Ky3o8lcG8bmcBwYGZw0gq\n"
    "JIG2Mx4cuaXJd4/ZnMkiP8OPfPuX7bobDYhaTen+9W9GeijuiPl17a6A\n"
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
    HTTPResponse doRequest(const HTTPRequest &, const HTTPServer &) override
    {
        const std::string text("announcement bundle");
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

bool answered(const std::string &url)
{
    Curl curl;
    const long n = curl.get(url, std::chrono::seconds(5));
    return n >= 0 && curl.getResponseCode() == 200;
}

/* What Context::userServAnnObjectLocatorForRemote() gives for a receiver, or "no server" when it throws as it is meant to. */
std::string locatorFor(const Context &context, const SockAddr &remote)
{
    try {
        return context.userServAnnObjectLocatorForRemote(remote, "abc");
    } catch (const std::out_of_range &) {
        return "no server";
    }
}

} // namespace

int main()
{
    char dir_template[] = "/tmp/mbsf-locator-XXXXXX";
    const std::string dir(mkdtemp(dir_template));
    const std::string cert = writeFile(dir, "cert.pem", TEST_CERTIFICATE_PEM);
    const std::string key = writeFile(dir, "key.pem", TEST_KEY_PEM);
    auto handler = std::make_shared<OkHandler>();
    const unsigned short base = 27000 + static_cast<unsigned short>(::getpid() % 2000);

    std::string error;
    std::shared_ptr<HTTPServer> tls_v6;
    unsigned short tls_port = 0;
    for (unsigned short port = base; port < base + 50 && !tls_v6; port++) {
        error.clear();
        tls_v6 = startUserServAnnServer(SockAddr(AF_INET6, "::1", port), handler, HTTPServer::TlsConfig{cert, key, std::nullopt}, error);
        tls_port = port;
    }
    if (!tls_v6) {
        std::printf("SKIP: no HTTPS server on [::1] (%s)\n", error.c_str());
        ::unlink(cert.c_str()); ::unlink(key.c_str()); ::rmdir(dir.c_str());
        return 77;
    }
    std::shared_ptr<HTTPServer> plain_v4;
    unsigned short plain_port = 0;
    for (unsigned short port = base + 100; port < base + 150 && !plain_v4; port++) {
        error.clear();
        plain_v4 = startUserServAnnServer(SockAddr(AF_INET, "127.0.0.2", port), handler, std::nullopt, error);
        plain_port = port;
    }
    check(plain_v4 != nullptr && tls_v6->tlsEnabled() && !plain_v4->tlsEnabled(), "an HTTPS server on [::1] and a plain HTTP server on 127.0.0.2 are running");

    Curl::setCaFile(cert);

    const std::string path = "/x-5gmag-service-announcements/v1/user-data-ingest-session/abc";
    const std::string expected_plain = "http://127.0.0.2:" + std::to_string(plain_port) + path;
    const std::string expected_tls = "https://[::1]:" + std::to_string(tls_port) + path;
    const SockAddr receiver_v4(AF_INET, "127.0.0.1", 0);
    const SockAddr receiver_v6(AF_INET6, "::1", 0);

    for (int order = 0; order < 2; order++) {
        const std::string which = order == 0 ? "with the HTTPS server first" : "with the HTTP server first";
        Context context;
        if (order == 0) {
            ContextTestAccess::addUserServAnnServer(context, tls_v6);
            ContextTestAccess::addUserServAnnServer(context, plain_v4);
        } else {
            ContextTestAccess::addUserServAnnServer(context, plain_v4);
            ContextTestAccess::addUserServAnnServer(context, tls_v6);
        }
        const std::string locator_v4 = locatorFor(context, receiver_v4);
        const std::string locator_v6 = locatorFor(context, receiver_v6);
        check(locator_v4 == expected_plain, std::string("a receiver that only the HTTP server reaches is given its http URL, ") + which + ": " + locator_v4);
        check(locator_v6 == expected_tls, std::string("a receiver that only the HTTPS server reaches is given its https URL, ") + which + ": " + locator_v6);
        check(answered(locator_v4), std::string("the http URL is answered, ") + which);
        check(answered(locator_v6), std::string("the https URL is answered, ") + which);
    }

    {
        Context context;
        ContextTestAccess::addUserServAnnServer(context, plain_v4);
        check(locatorFor(context, receiver_v4) == expected_plain, "with the HTTP server alone, its receiver is given the http URL");
        check(locatorFor(context, receiver_v6) == "no server", "a receiver that no server reaches gets no URL, and the call throws std::out_of_range");
    }
    {
        Context context;
        ContextTestAccess::addUserServAnnServer(context, tls_v6);
        check(locatorFor(context, receiver_v6) == expected_tls, "with the HTTPS server alone, its receiver is given the https URL");
        check(locatorFor(context, receiver_v4) == "no server", "and a receiver of the other family gets none");
    }
    {
        Context context;
        check(locatorFor(context, receiver_v4) == "no server", "with no server at all, there is no URL");
    }

    ::unlink(cert.c_str());
    ::unlink(key.c_str());
    ::rmdir(dir.c_str());

    std::printf("Test: user service announcement locator Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
