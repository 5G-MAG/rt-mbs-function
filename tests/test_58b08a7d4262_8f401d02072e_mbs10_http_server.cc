/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the HTTP server of the MBS-10 reference point, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 58b08a7d4262 and 8f401d02072e: the MBSSF answers on the network, with HTTP Digest and with the product token MBSSF in the Server header.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.6: “The product identifier token shall be set to the value MBSSF.”
 *
 * TS 26.517 V19.3.0 clause 8.2.1.1: “TLS [24] shall be supported on these interfaces and, where the option to use cleartext HTTP is available in the version of HTTP selected by the API client, it should opt for HTTPS interactions in preference.”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the HTTP version shall be 1.1 which is specified in RFC 2616 [19];”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1A: “The BM-SC Key Distribution function initiates MSK delivery procedure(s) as specified in clause 6.3.2.3 for those MBMS User Services for which the response message indicated success.”
 *
 * The client is libcurl, which computes the Digest response by itself: it is a second implementation of RFC 7616, next to the one of the test of the endpoint. The
 * username is the B-TID and the password is the Base64 of the MRK (TS 33.246 clause 6.2.1.3 and TS 24.109 clause 5.2.2.1). The deliveries that the endpoint asks for
 * are recorded: a delivery that runs before the response has gone out makes the response late, and the test sees it. */

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <curl/curl.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <strings.h>

#include "Crypto.hh"
#include "HttpServer.hh"
#include "KeyManagementXml.hh"
#include "Mbssf.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using std::chrono::seconds;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

struct StubCredentials : CredentialProvider {
    std::string btid;
    UeCredentials credentials;
    CredentialLookup find(const std::string &username) override
    {
        CredentialLookup l;
        if (username != btid) return l;
        l.status = CredentialLookup::Status::Found;
        l.credentials = credentials;
        return l;
    }
};

/* Records the deliveries, and holds each of them until the client has its response (or three seconds have passed). */
struct WaitingDistributor : KeyDistributor {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<Delivery> deliveries;
    bool responseSeen = false;
    int deliveredBeforeResponse = 0;

    void deliver(const Delivery &d) override
    {
        std::unique_lock<std::mutex> lock(mutex);
        if (!changed.wait_for(lock, seconds(3), [this] { return responseSeen; })) deliveredBeforeResponse++;
        deliveries.push_back(d);
        changed.notify_all();
    }
    void clientHasResponse()
    {
        std::lock_guard<std::mutex> lock(mutex);
        responseSeen = true;
        changed.notify_all();
    }
    bool waitFor(std::size_t count)
    {
        std::unique_lock<std::mutex> lock(mutex);
        return changed.wait_for(lock, seconds(5), [&] { return deliveries.size() >= count; });
    }
    std::size_t count()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return deliveries.size();
    }
    void reset()
    {
        std::lock_guard<std::mutex> lock(mutex);
        responseSeen = false;
        deliveries.clear();
    }
};

struct Reply {
    CURLcode code = CURLE_OK;
    long status = 0;
    std::string headers;
    std::string body;
    std::string error;
    std::string header(const std::string &name) const
    {
        std::size_t pos = 0;
        const std::string key = name + ":";
        while (pos < headers.size()) {
            const auto end = headers.find("\r\n", pos);
            const std::string line = headers.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
            if (line.size() > key.size() && strncasecmp(line.c_str(), key.c_str(), key.size()) == 0) {
                std::size_t v = key.size();
                while (v < line.size() && line[v] == ' ') v++;
                return line.substr(v);
            }
            if (end == std::string::npos) break;
            pos = end + 2;
        }
        return std::string();
    }
};

static std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

struct Client {
    std::string url;
    std::string method = "POST";
    std::string body;
    std::string contentType;
    std::string user, password;
    std::string caPem, resolve;
    std::vector<std::string> extraHeaders;
};

static Reply perform(const Client &c)
{
    Reply reply;
    CURL *curl = curl_easy_init();
    char error[CURL_ERROR_SIZE] = {0};
    curl_slist *list = nullptr, *resolve = nullptr;
    curl_easy_setopt(curl, CURLOPT_URL, c.url.c_str());
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &reply.headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
    if (c.method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, c.body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(c.body.size()));
    } else {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, c.method.c_str());
    }
    if (!c.contentType.empty()) list = curl_slist_append(list, ("Content-Type: " + c.contentType).c_str());
    list = curl_slist_append(list, "Expect:");
    for (const auto &h : c.extraHeaders) list = curl_slist_append(list, h.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    if (!c.user.empty()) {
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
        curl_easy_setopt(curl, CURLOPT_USERNAME, c.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, c.password.c_str());
    }
    if (!c.caPem.empty()) {
        curl_blob blob;
        blob.data = const_cast<char *>(c.caPem.data());
        blob.len = c.caPem.size();
        blob.flags = CURL_BLOB_COPY;
        curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &blob);
    }
    if (!c.resolve.empty()) {
        resolve = curl_slist_append(resolve, c.resolve.c_str());
        curl_easy_setopt(curl, CURLOPT_RESOLVE, resolve);
    }
    reply.code = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &reply.status);
    reply.error = error;
    curl_slist_free_all(list);
    curl_slist_free_all(resolve);
    curl_easy_cleanup(curl);
    return reply;
}

/* A self-signed certificate of the name mbssf.test, made with the OpenSSL API. */
static bool makeCertificate(std::string &key_pem, std::string &cert_pem)
{
    EVP_PKEY *pkey = EVP_RSA_gen(2048);
    if (!pkey) return false;
    X509 *x = X509_new();
    X509_set_version(x, 2);
    ASN1_INTEGER_set(X509_get_serialNumber(x), 1);
    X509_gmtime_adj(X509_getm_notBefore(x), -3600);
    X509_gmtime_adj(X509_getm_notAfter(x), 3600L * 24);
    X509_set_pubkey(x, pkey);
    X509_NAME *name = X509_get_subject_name(x);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>("mbssf.test"), -1, -1, 0);
    X509_set_issuer_name(x, name);
    X509V3_CTX ctx;
    X509V3_set_ctx(&ctx, x, x, nullptr, nullptr, 0);
    X509V3_set_ctx_nodb(&ctx);
    X509_EXTENSION *san = X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:mbssf.test");
    if (san) {
        X509_add_ext(x, san, -1);
        X509_EXTENSION_free(san);
    }
    const bool signed_ok = X509_sign(x, pkey, EVP_sha256()) > 0;
    auto text = [](auto writer) {
        BIO *bio = BIO_new(BIO_s_mem());
        writer(bio);
        char *data = nullptr;
        const long len = BIO_get_mem_data(bio, &data);
        std::string s(data, static_cast<std::size_t>(len));
        BIO_free(bio);
        return s;
    };
    if (signed_ok) {
        key_pem = text([&](BIO *b) { PEM_write_bio_PrivateKey(b, pkey, nullptr, nullptr, 0, nullptr, nullptr); });
        cert_pem = text([&](BIO *b) { PEM_write_bio_X509(b, x); });
    }
    X509_free(x);
    EVP_PKEY_free(pkey);
    return signed_ok;
}

static std::string registerBody(const std::string &id)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>" + id +
           "</serviceID></mbmsSecurityRegister>";
}

int main()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    const std::string service = "urn:3gpp:mbms:example:service:1";

    StubCredentials credentials;
    credentials.btid = "btid-0001@bsf.example.org";
    credentials.credentials.mrk = crypto::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff").value();
    credentials.credentials.muk = crypto::fromHex("ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100").value();
    credentials.credentials.userId = "impi-0001@ims.example.org";
    const std::string password = crypto::base64Encode(credentials.credentials.mrk);

    LocalAuthorizer authorizer;
    authorizer.allow("impi-0001@ims.example.org", service);
    WaitingDistributor distributor;
    MbssfConfig config;
    config.nafFqdn = "mbssf.test";
    Mbssf mbssf(config, credentials, authorizer, distributor);
    mbssf.protectSession("session-1", KeyDomainId::fromPlmn("001", "01").value(), KeyPolicy{}, std::chrono::system_clock::now());
    ProtectedService s1;
    s1.serviceId = service;
    s1.sessionId = "session-1";
    check(mbssf.addService(s1), "a protected service");

    /* Cleartext HTTP. */
    HttpServer server;
    HttpServer::Options options;
    options.address = "127.0.0.1";
    options.maxBody = 4096;
    check(server.start(mbssf, options) && server.port() != 0 && !server.tls(), "the server listens on a port that the system chose");
    const std::string base = "http://127.0.0.1:" + std::to_string(server.port());

    Client c;
    c.url = base + "/keymanagement?requesttype=register";
    c.contentType = keyxml::kRegisterType;
    c.body = registerBody(service);

    /* Without credentials: the challenge, and the Server header with the product token. */
    Reply r = perform(c);
    check(r.code == CURLE_OK && r.status == 401, "a request without credentials is answered 401 on the network");
    check(r.header("Server") == "MBSSF", "the Server header field carries the product token MBSSF");
    check(r.header("WWW-Authenticate").find("Digest") == 0 && r.header("WWW-Authenticate").find("realm=\"3GPP-bootstrapping@mbssf.test\"") != std::string::npos,
          "with a Digest challenge of the realm 3GPP-bootstrapping@ and the FQDN of the NAF");
    check(distributor.count() == 0, "nothing is delivered");

    /* A wrong password. */
    c.user = credentials.btid;
    c.password = "AAAA";
    r = perform(c);
    check(r.status == 401 && distributor.count() == 0, "a wrong password is answered 401 and delivers nothing");

    /* The registration with the Digest of libcurl. */
    c.password = password;
    r = perform(c);
    distributor.clientHasResponse();
    check(r.code == CURLE_OK && r.status == 200, "the registration of an authenticated UE is answered 200");
    check(r.header("Server") == "MBSSF", "also on a success response");
    check(r.header("Content-Type") == keyxml::kRegisterResponseType, "the response is of the registration response type");
    check(!r.header("ETag").empty() && r.header("ETag").front() == '"' && !r.header("Last-Modified").empty(), "with an entity tag and a Last-Modified time");
    check(!r.header("Authentication-Info").empty() && r.header("Authentication-Info").find("rspauth=") != std::string::npos, "and the rspauth of the NAF, that libcurl checks");
    const auto statuses = keyxml::parseRegistrationResponse(r.body);
    check(statuses && statuses->size() == 1 && (*statuses)[0].second == "200 OK", "the service is registered");
    check(distributor.waitFor(1), "the MSK delivery follows");
    {
        std::lock_guard<std::mutex> lock(distributor.mutex);
        check(distributor.deliveredBeforeResponse == 0, "the delivery runs when the response has been sent, not before");
        check(distributor.deliveries.size() == 1 && distributor.deliveries[0].peerAddress == "127.0.0.1", "to the address that the request came from");
        check(distributor.deliveries.size() == 1 && distributor.deliveries[0].reason == Delivery::Reason::Registration, "for a registration");
    }
    check(mbssf.registrationCount() == 1, "and the UE is registered");

    /* The method, the path and the body of the request. */
    Client get = c;
    get.method = "GET";
    r = perform(get);
    check(r.status == 405 && r.header("Allow") == "POST", "a GET is answered 405 with the Allow field");
    Client other = c;
    other.url = base + "/other?requesttype=register";
    r = perform(other);
    check(r.status == 404, "another path is answered 404");
    Client large = c;
    large.body = registerBody(std::string(8000, 'x'));
    r = perform(large);
    check(r.status == 400 && r.header("Server") == "MBSSF", "a body above the limit is answered 400");
    Client malformed = c;
    malformed.body = "<mbmsSecurityRegister";
    r = perform(malformed);
    check(r.status == 400, "a body that is not XML is answered 400");

    server.stop();
    Reply gone = perform(c);
    check(gone.code != CURLE_OK, "and nothing answers after it has stopped");

    /* TLS. */
    std::string key_pem, cert_pem;
    check(makeCertificate(key_pem, cert_pem), "a self-signed certificate for the test");
    HttpServer tls_server;
    HttpServer::Options tls_options = options;
    tls_options.tlsKeyPem = key_pem;
    tls_options.tlsCertPem = cert_pem;
    check(tls_server.start(mbssf, tls_options) && tls_server.tls(), "the server starts with a key and a certificate");
    Client t = c;
    t.url = "https://mbssf.test:" + std::to_string(tls_server.port()) + "/keymanagement?requesttype=register";
    t.resolve = "mbssf.test:" + std::to_string(tls_server.port()) + ":127.0.0.1";
    t.caPem = cert_pem;
    t.user.clear();
    distributor.reset();
    r = perform(t);
    check(r.code == CURLE_OK && r.status == 401 && r.header("Server") == "MBSSF", "the endpoint is served over TLS, a client that trusts the certificate gets an answer");
    t.user = credentials.btid;
    r = perform(t);
    distributor.clientHasResponse();
    check(r.code == CURLE_OK && r.status == 200, "and a registration over TLS is answered 200");
    check(distributor.waitFor(1), "with its delivery");
    Client untrusted = t;
    untrusted.caPem.clear();
    r = perform(untrusted);
    check(r.code != CURLE_OK, "a client that does not trust the certificate does not get an answer");
    Client plain = c;
    plain.url = "http://127.0.0.1:" + std::to_string(tls_server.port()) + "/keymanagement?requesttype=register";
    plain.user.clear();
    r = perform(plain);
    check(!(r.code == CURLE_OK && r.status > 0), "a cleartext request to the TLS port is not answered");
    tls_server.stop();

    /* A key that cannot be used: the server does not start, and does not fall back to cleartext. */
    HttpServer bad;
    HttpServer::Options bad_options = options;
    bad_options.tlsKeyPem = "not a key";
    bad_options.tlsCertPem = "not a certificate";
    check(!bad.start(mbssf, bad_options) && !bad.tls() && bad.port() == 0, "a key and a certificate that cannot be used: no server");
    HttpServer half;
    HttpServer::Options half_options = options;
    half_options.tlsKeyPem = key_pem;
    check(!half.start(mbssf, half_options), "a key without a certificate: no server");

    /* A dual stack socket gives an IPv4 client as the IPv4 address. */
    HttpServer any;
    HttpServer::Options any_options;
    any_options.maxBody = 4096;
    if (any.start(mbssf, any_options)) {
        distributor.reset();
        Client d = c;
        d.url = "http://127.0.0.1:" + std::to_string(any.port()) + "/keymanagement?requesttype=register";
        r = perform(d);
        distributor.clientHasResponse();
        check(r.status == 200 && distributor.waitFor(1), "a server on any address answers an IPv4 client");
        std::lock_guard<std::mutex> lock(distributor.mutex);
        check(!distributor.deliveries.empty() && distributor.deliveries[0].peerAddress == "127.0.0.1", "and gives its address as an IPv4 address");
    } else {
        std::printf("note: no dual stack socket here, the address mapping is not checked\n");
    }
    any.stop();

    curl_global_cleanup();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
