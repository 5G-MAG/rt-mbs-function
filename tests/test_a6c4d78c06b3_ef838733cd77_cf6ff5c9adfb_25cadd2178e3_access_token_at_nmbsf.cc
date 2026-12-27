/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: OAuth 2.0 access tokens at the Nmbsf APIs, test of the daemon
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Starts the real open5gs-mbsfd (its path is the first argument) and sends requests to its Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession APIs
 * over HTTP/2, with and without an OAuth 2.0 access token that this test signs with ES256 (the algorithm of the tokens that the NRF of Open5GS issues, TS 33.210
 * V19.3.0 clause 6.3.3.1). The check of the token is the one of the Open5GS SBI library (ogs_sbi_oauth2_server_reject()); what this test proves is what is the
 * MBSF's own: that the daemon calls it for the requests that its server receives, that the service and the scope of each of its APIs are the ones of the
 * specification, and that nothing changes without the configuration.
 *
 * Cases a6c4d78c06b3 and ef838733cd77 (ProjectTrackers card 612), TS 29.580 V19.6.0 clauses 6.1.9 and 6.2.9:
 *
 * - TS 29.580 V19.6.0 clause 6.1.9: “As indicated in 3GPP TS 33.501 [8] and 3GPP TS 29.500 [4], the access to the Nmbsf_MBSUserService API may be authorized by means of the OAuth2 protocol (see IETF RFC 6749 [9]), based on local configuration, using the "Client Credentials" authorization grant, where the NRF (see 3GPP TS 29.510 [10]) plays the role of the authorization server.”
 *
 * - TS 29.580 V19.6.0 clause 6.2.9: “As indicated in 3GPP TS 33.501 [8] and 3GPP TS 29.500 [4], the access to the Nmbsf_MBSUserDataIngestSession API may be authorized by means of the OAuth2 protocol (see IETF RFC 6749 [9]), based on local configuration, using the "Client Credentials" authorization grant, where the NRF (see 3GPP TS 29.510 [10]) plays the role of the authorization server.”
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “An NF service producer shall decide to accept or reject an API request without the OAuth2.0 access token in the "Authorization" HTTP request header field, based on local configuration.”
 *
 * So a daemon without the oauth2 section, or with require_token off, accepts what it accepted before, and one with require_token on rejects a request that has no token.
 *
 * Cases cf6ff5c9adfb and 25cadd2178e3 (card 612), the scope of each API:
 *
 * - TS 29.580 V19.6.0 clause 6.1.9: “The Nmbsf_MBSUserService API defines a single scope "nmbsf-mbs-us" for the entire service, and it does not define any additional scopes at resource or operation level.”
 *
 * - TS 29.580 V19.6.0 clause 6.2.9: “The Nmbsf_MBSUserDataIngestSession API defines a single scope "nmbsf-mbs-ud-ingest" for the entire service, and it does not define any additional scopes at resource or operation level.”
 *
 * Cases 45a19dbc441a and fc96d4456d72 (card 612), the scope that the OpenAPI documents of the two APIs name for a consumer that is trusted or internal, which is the
 * scope that the tests below require:
 *
 * - TS 29.580 V19.6.0 clause A.2: “'nmbsf-mbs-us' shall be used as the scope (i.e. within the "scopes" property) and”
 *
 * - TS 29.580 V19.6.0 clause A.3: “'nmbsf-mbs-ud-ingest' shall be used as the scope value (i.e. within the "scopes" property)”
 *
 * The answers to a rejected request, TS 29.500 V19.7.1 clause 6.7.3:
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “If an NF service producer rejects an API request without the OAuth2.0 access token or an API request with an invalid OAuth2.0 access token, it shall return the HTTP "401 Unauthorized" status code together with the "WWW-Authenticate" header as specified in IETF RFC 9110 [11], where:”
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “- the "error" attribute shall be set to "invalid_token", as described in IETF RFC 6750 [23], if the request contained a token which was deemed as invalid by the NF service producer (e.g. it is expired, malformed...); if the request did not contain a token, the "error" attribute shall not be included.”
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “If an NF service producer rejects an API request with an OAuth2.0 access token not having the required scopes to invoke the service operation, it shall return the HTTP "403 Forbidden" status code together with the "WWW-Authenticate" header, where:”
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “- the "scope" attribute shall be set with the scope(s) necessary to access the protected resource.”
 *
 * - TS 29.500 V19.7.1 clause 6.7.3: “For the notify operation of subscribe/notify semantics service operations, in this release of this specification OAuth 2.0 access token is not used.”
 *
 * The notifications that the MBSF receives (the MBSTF reports the state of a Distribution Session at /notify/v1/...) are not an API of a service and carry no
 * token, so they are let through whatever the setting. The audience of a token is checked against the identity of the MBSF:
 *
 * - TS 33.501 V19.7.0 clause 13.4.1.1.2: “It checks that the audience claim in the access token matches its own identity or the NF type of NF Service Producer.”
 *
 * A token that is used by a consumer of another API (aud MBSTF) is refused with a 403, and a token that lacks a mandatory claim with a 401 and the cause
 * ACCESS_TOKEN_CLAIM_MISSING, as TS 29.500 says (a "may" for the ProblemDetails, which the library gives).
 *
 * An MBSF that is set to require a token and has no usable key to check one with is refused at start, as one with TLS settings that cannot be used is: it
 * would otherwise answer 401 to every request of the API with nothing in its log but the rejections. That is this implementation's choice; the
 * specifications do not say what a producer does with a configuration that it cannot use. The key (an EC P-256 key) exists for this test alone. */

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>

#include <curl/curl.h>
#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

static std::string g_dir;

static std::string writeFile(const std::string &name, const std::string &text)
{
    const std::string path = g_dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

static std::string readFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

/* A port that nothing listens on at the moment. */
static unsigned freePort()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a{};
    a.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    bind(fd, reinterpret_cast<struct sockaddr *>(&a), sizeof(a));
    socklen_t len = sizeof(a);
    getsockname(fd, reinterpret_cast<struct sockaddr *>(&a), &len);
    close(fd);
    return ntohs(a.sin_port);
}

static bool listening(unsigned port)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    const bool up = connect(fd, reinterpret_cast<struct sockaddr *>(&a), sizeof(a)) == 0;
    close(fd);
    return up;
}

/* ---------------------------------------------------------------- ES256 tokens (RFC 7515, RFC 7518 clause 3.4) */

static std::string base64url(const std::string &bytes)
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    size_t i = 0;
    for (; i + 2 < bytes.size(); i += 3) {
        const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) | (static_cast<unsigned char>(bytes[i + 1]) << 8) | static_cast<unsigned char>(bytes[i + 2]);
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63]; out += alphabet[(v >> 6) & 63]; out += alphabet[v & 63];
    }
    if (i + 1 == bytes.size()) {
        const unsigned v = static_cast<unsigned char>(bytes[i]) << 16;
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63];
    } else if (i + 2 == bytes.size()) {
        const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) | (static_cast<unsigned char>(bytes[i + 1]) << 8);
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63]; out += alphabet[(v >> 6) & 63];
    }
    return out;
}

struct Key {
    EVP_PKEY *pkey = nullptr;
    Key() : pkey(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256")) {}
    ~Key() { EVP_PKEY_free(pkey); }
    Key(const Key &) = delete;
    Key &operator=(const Key &) = delete;
    /* SubjectPublicKeyInfo PEM, what the MBSF reads as issuer_public_key. */
    std::string publicPem() const
    {
        BIO *bio = BIO_new(BIO_s_mem());
        PEM_write_bio_PUBKEY(bio, pkey);
        char *data = nullptr;
        const long len = BIO_get_mem_data(bio, &data);
        std::string pem(data, static_cast<size_t>(len));
        BIO_free(bio);
        return pem;
    }
};

/* The JWS Compact Serialization of \p payload signed with ES256: the signature is the R and S values of the ECDSA signature, 32 octets each. */
static std::string signEs256(const Key &key, const std::string &payload, const std::string &kid = "nrf-key-1")
{
    const std::string signing_input = base64url("{\"alg\":\"ES256\",\"typ\":\"JWT\",\"kid\":\"" + kid + "\"}") + "." + base64url(payload);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestSignInit(ctx, nullptr, EVP_sha256(), nullptr, key.pkey);
    size_t der_len = 0;
    EVP_DigestSign(ctx, nullptr, &der_len, reinterpret_cast<const unsigned char *>(signing_input.data()), signing_input.size());
    std::vector<unsigned char> der(der_len);
    EVP_DigestSign(ctx, der.data(), &der_len, reinterpret_cast<const unsigned char *>(signing_input.data()), signing_input.size());
    EVP_MD_CTX_free(ctx);
    const unsigned char *p = der.data();
    ECDSA_SIG *sig = d2i_ECDSA_SIG(nullptr, &p, static_cast<long>(der_len));
    unsigned char raw[64];
    const BIGNUM *r = nullptr, *s = nullptr;
    ECDSA_SIG_get0(sig, &r, &s);
    BN_bn2binpad(r, raw, 32);
    BN_bn2binpad(s, raw + 32, 32);
    ECDSA_SIG_free(sig);
    return signing_input + "." + base64url(std::string(reinterpret_cast<char *>(raw), 64));
}

static const char *const ISSUER = "11111111-2222-4333-8444-555555555555";
static const char *const CONSUMER = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";

struct Claims {
    std::string iss = ISSUER;
    std::string aud = "\"MBSF\"";             /* a JSON value: an NF type or an array of NF instance ids */
    std::string scope = "nmbsf-mbs-us";
    long exp_offset = 300;                    /* seconds from now */
    bool with_scope = true;
    bool with_exp = true;
};

static std::string payload(const Claims &c)
{
    const long now = static_cast<long>(std::time(nullptr));
    std::string json = "{\"iss\":\"" + c.iss + "\",\"sub\":\"" + CONSUMER + "\",\"aud\":" + c.aud + ",\"iat\":" + std::to_string(now);
    if (c.with_scope) json += ",\"scope\":\"" + c.scope + "\"";
    if (c.with_exp) json += ",\"exp\":" + std::to_string(now + c.exp_offset);
    return json + "}";
}

/* ---------------------------------------------------------------- the daemon and HTTP/2 requests */

struct Daemon {
    pid_t pid = -1;
    unsigned port = 0;
    std::string log_path;
    Daemon() = default;
    Daemon(const Daemon &) = delete;
    Daemon &operator=(const Daemon &) = delete;
    ~Daemon() { stop(); }
    void stop()
    {
        if (pid <= 0) return;
        int status = 0;
        kill(pid, SIGTERM);
        for (int i = 0; i < 100 && waitpid(pid, &status, WNOHANG) != pid; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (waitpid(pid, &status, WNOHANG) == 0) { kill(pid, SIGKILL); waitpid(pid, &status, 0); }
        pid = -1;
    }
    std::string log() const { return readFile(log_path); }
};

/* The configuration of an MBSF with its Nmbsf servers on \p port; \p oauth2 is the text of the oauth2 section of mbsf (indented by 4) or empty. */
static std::string configuration(unsigned port, const std::string &oauth2)
{
    std::string y =
        "logger:\n  level: info\n"
        "global:\n  max:\n    ue: 128\n"
        "mbsf:\n";
    if (!oauth2.empty()) y += "  oauth2:\n" + oauth2;
    y += "  sbi:\n    server:\n      - address: 127.0.0.1\n        port: " + std::to_string(port) + "\n"
         "    client:\n      nrf:\n        - uri: http://127.0.0.1:" + std::to_string(freePort()) + "\n"
         "  mbsUserServices:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
         "  mbsUserDataIngestSession:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
         "  userServiceAnnouncement:\n    docRoot: " + g_dir + "/docroot\n"
         "mbsaf:\n  server:\n    - addr: 127.0.0.1\n      port: " + std::to_string(freePort()) + "\n";
    return y;
}

/* Starts the daemon on \p config_text; false when it has not opened its port within \p seconds (it may have stopped). */
static bool start(Daemon &d, const std::string &daemon_path, const std::string &config_text, unsigned port, int seconds)
{
    const std::string config = writeFile("mbsf.yaml", config_text);
    d.log_path = g_dir + "/mbsf-" + std::to_string(port) + ".log";
    d.port = port;
    d.pid = fork();
    if (d.pid == 0) {
        const int fd = open(d.log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        dup2(fd, 1);
        dup2(fd, 2);
        execl(daemon_path.c_str(), daemon_path.c_str(), "-c", config.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    const auto begin = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds)) {
        int status = 0;
        if (waitpid(d.pid, &status, WNOHANG) == d.pid) { d.pid = -1; return false; }
        if (listening(port)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

struct Reply {
    long status = 0;
    std::map<std::string, std::string> headers;   /* names in lower case */
    std::string body;
    bool failed = true;
};

static size_t onBody(char *data, size_t size, size_t n, void *out) { static_cast<std::string *>(out)->append(data, size * n); return size * n; }
static size_t onHeader(char *data, size_t size, size_t n, void *out)
{
    const std::string line(data, size * n);
    const auto colon = line.find(':');
    if (colon != std::string::npos && colon > 0) {
        std::string name = line.substr(0, colon), value = line.substr(colon + 1);
        for (auto &c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(value.begin());
        while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) value.pop_back();
        (*static_cast<std::map<std::string, std::string> *>(out))[name] = value;
    }
    return size * n;
}

/* One request over HTTP/2 without TLS (the SBI of Open5GS), with the Authorization header when \p authorization is not empty. */
static Reply send(unsigned port, const std::string &method, const std::string &path, const std::string &authorization, const std::string &body = std::string())
{
    Reply reply;
    CURL *h = curl_easy_init();
    struct curl_slist *headers = nullptr;
    if (!authorization.empty()) headers = curl_slist_append(headers, ("Authorization: " + authorization).c_str());
    if (!body.empty()) headers = curl_slist_append(headers, "Content-Type: application/json");
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, method.c_str());
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    if (!body.empty()) curl_easy_setopt(h, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, onHeader);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &reply.headers);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 20L);
    reply.failed = curl_easy_perform(h) != CURLE_OK;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &reply.status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(h);
    return reply;
}

static std::string describe(const Reply &r)
{
    std::string text = "status " + std::to_string(r.status) + (r.failed ? " (transfer failed)" : "");
    const auto it = r.headers.find("www-authenticate");
    if (it != r.headers.end()) text += ", WWW-Authenticate: " + it->second;
    return text;
}

static bool contains(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

/* A request that the API handler itself answered: not refused for want of a token (the resource does not exist, which is the 404 of the handler). */
static void reachedTheHandler(const Reply &r, const std::string &what)
{
    const bool ok = !r.failed && r.status != 401 && r.status != 403 && r.status != 0 && !r.headers.count("www-authenticate");
    if (!ok) std::printf("      %s\n", describe(r).c_str());
    check(ok, what + ": the request reaches the API handler");
}

static const char *const USER_SERVICE_PATH = "/nmbsf-mbs-us/v1/mbs-user-services/no-such-service";
static const char *const INGEST_PATH = "/nmbsf-mbs-ud-ingest/v1/mbs-ud-ingest-sessions/no-such-session";
static const char *const NOTIFY_PATH = "/notify/v1/no-such-session/no-such-key";

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    const std::string daemon_path(argv[1]);
    char dir[] = "/tmp/mbsf-access-token-XXXXXX";
    if (!mkdtemp(dir)) { std::printf("mkdtemp failed\n"); return 2; }
    g_dir = dir;
    mkdir((g_dir + "/docroot").c_str(), 0700);
    curl_global_init(CURL_GLOBAL_ALL);

    Key nrf, other;
    const std::string pub = writeFile("nrf-pub.pem", nrf.publicPem());
    const std::string oauth2_on = "    require_token: true\n    issuer: " + std::string(ISSUER) + "\n    issuer_public_key: " + pub + "\n";

    /* Without the section, and with the section but not told to require a token: what the MBSF accepted before it still accepts. */
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, ""), port, 20);
        check(up, "no oauth2 section: the daemon starts");
        if (up) {
            reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, ""), "no oauth2 section, no token, Nmbsf_MBSUserService");
            reachedTheHandler(send(port, "GET", INGEST_PATH, ""), "no oauth2 section, no token, Nmbsf_MBSUserDataIngestSession");
        }
        d.stop();
        check(!contains(d.log(), "Unknown key `mbsf.oauth2`"), "no oauth2 section: nothing in the log about an unknown key");
    }
    {
        const unsigned port = freePort();
        Daemon d;
        const std::string off = "    require_token: false\n    issuer: " + std::string(ISSUER) + "\n    issuer_public_key: " + pub + "\n    use_token: false\n";
        const bool up = start(d, daemon_path, configuration(port, off), port, 20);
        check(up, "oauth2 section with require_token false: the daemon starts");
        if (up) reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, ""), "require_token false, no token");
        d.stop();
        check(!contains(d.log(), "Unknown key `mbsf.oauth2`"), "oauth2 section: the key is known to the MBSF, no warning of an unknown key");
    }

    /* require_token on. */
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, oauth2_on), port, 20);
        check(up, "require_token true with a usable issuer key: the daemon starts");
        if (up) {
            const std::string realm_us = "realm=\"http://127.0.0.1:" + std::to_string(port) + "/nmbsf-mbs-us/v1\"";
            const std::string realm_ing = "realm=\"http://127.0.0.1:" + std::to_string(port) + "/nmbsf-mbs-ud-ingest/v1\"";

            /* No token: 401, a Bearer challenge for the API URI, and no error attribute. */
            for (const auto &api : {std::make_pair(USER_SERVICE_PATH, realm_us), std::make_pair(INGEST_PATH, realm_ing)}) {
                const Reply r = send(port, "GET", api.first, "");
                const auto it = r.headers.find("www-authenticate");
                const bool ok = !r.failed && r.status == 401 && it != r.headers.end() && it->second.rfind("Bearer", 0) == 0 &&
                                contains(it->second, api.second) && !contains(it->second, "error");
                if (!ok) std::printf("      %s\n", describe(r).c_str());
                check(ok, std::string("no token at ") + api.first + ": 401, Bearer, realm is the API URI, no error attribute");
            }
            /* A POST without a token is refused as well, and so is every method. */
            {
                const Reply r = send(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services", "", "{}");
                check(!r.failed && r.status == 401, "POST without a token at Nmbsf_MBSUserService: 401");
            }

            /* A token that is not valid: error invalid_token. */
            Claims expired; expired.exp_offset = -600;
            const std::string wrong_signature = signEs256(other, payload(Claims()));
            const struct { const char *what; std::string token; } invalid[] = {
                {"text that is not a token", "not-a-token"},
                {"a token signed with another key", wrong_signature},
                {"an expired token", signEs256(nrf, payload(expired))},
                {"a token of another issuer", signEs256(nrf, payload([] { Claims c; c.iss = "99999999-2222-4333-8444-555555555555"; return c; }()))},
            };
            for (const auto &t : invalid) {
                const Reply r = send(port, "GET", USER_SERVICE_PATH, "Bearer " + t.token);
                const auto it = r.headers.find("www-authenticate");
                const bool ok = !r.failed && r.status == 401 && it != r.headers.end() && contains(it->second, "error=\"invalid_token\"") &&
                                contains(it->second, realm_us);
                if (!ok) std::printf("      %s\n", describe(r).c_str());
                check(ok, std::string(t.what) + ": 401 with error invalid_token");
            }

            /* A token with the scope of the API: the request is the handler's. */
            const std::string us_token = signEs256(nrf, payload(Claims()));
            Claims ing; ing.scope = "nmbsf-mbs-ud-ingest";
            const std::string ingest_token = signEs256(nrf, payload(ing));
            reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, "Bearer " + us_token), "scope nmbsf-mbs-us at Nmbsf_MBSUserService");
            reachedTheHandler(send(port, "GET", INGEST_PATH, "Bearer " + ingest_token), "scope nmbsf-mbs-ud-ingest at Nmbsf_MBSUserDataIngestSession");
            reachedTheHandler(send(port, "GET", INGEST_PATH, "Bearer " + signEs256(nrf, payload([] { Claims c; c.scope = "nmbsf-mbs-us nmbsf-mbs-ud-ingest"; return c; }()))),
                              "both scopes, blank separated, at Nmbsf_MBSUserDataIngestSession");

            /* The scope of the other API: 403, insufficient_scope, scope names the scope the API needs. */
            const struct { const char *what; const char *path; const std::string &token; const char *needs; const std::string &realm; } wrong_scope[] = {
                {"the ingest scope at Nmbsf_MBSUserService", USER_SERVICE_PATH, ingest_token, "nmbsf-mbs-us", realm_us},
                {"the user service scope at Nmbsf_MBSUserDataIngestSession", INGEST_PATH, us_token, "nmbsf-mbs-ud-ingest", realm_ing},
            };
            for (const auto &t : wrong_scope) {
                const Reply r = send(port, "GET", t.path, "Bearer " + t.token);
                const auto it = r.headers.find("www-authenticate");
                const bool ok = !r.failed && r.status == 403 && it != r.headers.end() && contains(it->second, "error=\"insufficient_scope\"") &&
                                contains(it->second, std::string("scope=\"") + t.needs + "\"") && contains(it->second, t.realm);
                if (!ok) std::printf("      %s\n", describe(r).c_str());
                check(ok, std::string(t.what) + ": 403, insufficient_scope, scope names " + t.needs);
            }

            /* The audience is the NF type of the MBSF, or its NF instance id; another NF type is not. */
            {
                Claims mbstf; mbstf.aud = "\"MBSTF\"";
                const Reply r = send(port, "GET", USER_SERVICE_PATH, "Bearer " + signEs256(nrf, payload(mbstf)));
                const bool ok = !r.failed && r.status == 403 && contains(r.body, "ACCESS_TOKEN_CLAIM_MISMATCH") && contains(r.body, "aud");
                if (!ok) std::printf("      %s %s\n", describe(r).c_str(), r.body.c_str());
                check(ok, "audience MBSTF: 403 with the cause ACCESS_TOKEN_CLAIM_MISMATCH naming aud");
            }
            {
                Claims other_instance; other_instance.aud = "[\"cccccccc-bbbb-4ccc-8ddd-eeeeeeeeeeee\"]";
                const Reply r = send(port, "GET", USER_SERVICE_PATH, "Bearer " + signEs256(nrf, payload(other_instance)));
                check(!r.failed && r.status == 403, "audience that is the id of another NF instance: 403");
            }
            /* A token with a mandatory claim missing: 401 with the cause. */
            {
                Claims no_exp; no_exp.with_exp = false;
                const Reply r = send(port, "GET", USER_SERVICE_PATH, "Bearer " + signEs256(nrf, payload(no_exp)));
                const bool ok = !r.failed && r.status == 401 && contains(r.body, "ACCESS_TOKEN_CLAIM_MISSING") && contains(r.body, "exp");
                if (!ok) std::printf("      %s %s\n", describe(r).c_str(), r.body.c_str());
                check(ok, "token without exp: 401 with the cause ACCESS_TOKEN_CLAIM_MISSING naming exp");
            }

            /* The notifications that the MBSF receives are not protected. */
            reachedTheHandler(send(port, "POST", NOTIFY_PATH, "", "{}"), "a notification of the MBSTF, no token");
        }
        d.stop();
        const std::string log = d.log();
        check(contains(log, "Access token rejected"), "the rejections are logged");
    }

    /* require_token on with an issuer key that cannot be used: the daemon stops at start and names the setting. */
    {
        const std::string garbage = writeFile("garbage.pem", "this is not a PEM file\n");
        const std::string empty = writeFile("empty.pem", "");
        const std::string bogus_public_key = writeFile("not-a-key.pem", "-----BEGIN PUBLIC KEY-----\nAAAA\n-----END PUBLIC KEY-----\n");
        const struct { const char *what; std::string oauth2; } bad[] = {
            {"no issuer_public_key", "    require_token: true\n    issuer: " + std::string(ISSUER) + "\n"},
            {"an issuer_public_key file that is missing", "    require_token: true\n    issuer_public_key: " + g_dir + "/nonexistent.pem\n"},
            {"an issuer_public_key file that is empty", "    require_token: true\n    issuer_public_key: " + empty + "\n"},
            {"an issuer_public_key file that is not PEM", "    require_token: true\n    issuer_public_key: " + garbage + "\n"},
            {"an issuer_public_key that is not a public key", "    require_token: true\n    issuer_public_key: " + bogus_public_key + "\n"},
        };
        for (const auto &b : bad) {
            const unsigned port = freePort();
            Daemon d;
            const bool up = start(d, daemon_path, configuration(port, b.oauth2), port, 30);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            int status = 0;
            const bool stopped = d.pid > 0 && waitpid(d.pid, &status, WNOHANG) == d.pid;
            if (stopped) d.pid = -1;
            const bool stopped_early = !up && d.pid <= 0;
            const std::string log = d.log();
            const bool ok = (stopped || stopped_early) && contains(log, "mbsf.oauth2.issuer_public_key");
            if (!ok) std::printf("      up=%d stopped=%d; log excerpt: %s\n", up, stopped, log.substr(log.size() > 600 ? log.size() - 600 : 0).c_str());
            check(ok, std::string("require_token with ") + b.what + ": the daemon stops at start and names mbsf.oauth2.issuer_public_key");
        }
        /* The key is not needed when no token is required. */
        {
            const unsigned port = freePort();
            Daemon d;
            const bool up = start(d, daemon_path, configuration(port, "    require_token: false\n    issuer_public_key: " + g_dir + "/nonexistent.pem\n"), port, 20);
            check(up, "require_token false with an issuer_public_key file that is missing: the daemon starts");
        }
        /* An MBSF that only asks for tokens does not need a key either. */
        {
            const unsigned port = freePort();
            Daemon d;
            const bool up = start(d, daemon_path, configuration(port, "    use_token: true\n"), port, 20);
            check(up, "use_token true alone: the daemon starts");
        }
    }

    curl_global_cleanup();
    std::filesystem::remove_all(g_dir);
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
