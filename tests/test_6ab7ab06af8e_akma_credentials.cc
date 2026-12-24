/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: AKMA, the keys of the UEs from the AAnF, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 6ab7ab06af8e and 1d458929b4da: the UE authenticates to the MBSSF based on AKMA, where the MBSSF is the AF and gets KAF from the AAnF.
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “or based on the AKMA (see TS 33.535 [104]).”
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “When the AKMA is used, the MRK is derived from the KAF as specified in Annex F of TS 33.246 [102] by replacing the Ks_NAF for the GBA_ME run with KAF.”
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “Furthermore, when the AKMA is used, the MUK is set to KAF.”
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “When the authorization of MBS service to the UE is required, the user id (e.g., GPSI) provided to the MBSSF by the AAnF shall be used.”
 *
 * TS 33.246 V19.0.0 clause F: “MRK = KDF (Ks_NAF, "mbms-mrk") in case of GBA_ME run;”
 *
 * TS 33.220 V19.1.0 clause B.2.0: “derived key = HMAC-SHA-256 ( Key , S )”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 2, if the clients supports AKMA with this protocol then the client shall add the constant string "3gpp-akma" to the "User-Agent" HTTP header as product tokens as specified in IETF RFC 9110 [10].”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 3, if the AF selects AKMA for deriving the key, then the AF shall include the "3GPP-bootstrapping-akma" within the WWW-Authenticate header field.”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 4, on receiving the response from the AF, the client shall verify that the FQDN in the realm attribute corresponds to the FQDN of the AF it established the TLS connection with.”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 5 given AKMA has been selected for keying, the client shall send a response with an Authorization header field where Digest is inserted using the A-KID as username.”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 6 given AKMA has been selected for keying, the AF shall verify the value of the password attribute using KAF retrieved from AAnF using the A-KID received as username attribute in the query.”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “If the AF is not able to obtain the AF-specific key when using AKMA mode, the AF shall respond with an appropriate error message not containing the realm attributes from step 3.”
 *
 * TS 33.535 V19.0.0 clause 6.2.1: “The AAnF shall verify whether the subscriber is authorized to use AKMA based on the presence of the UE specific KAKMA key identified by the A-KID.”
 *
 * TS 29.535 V19.5.0 clause 4.2.2.3.2: “If the AAnF determines the received HTTP POST request needs to be redirected, the AAnF shall send an HTTP redirect response as specified in clause 6.10.9 of 3GPP TS 29.500 [4].”
 *
 * TS 29.535 V19.5.0 clause 4.2.2.3.2: “KAF as "kaf" attribute;”
 *
 * TS 29.535 V19.5.0 clause 4.2.2.3.2: “KAF expiration time as "expiry" attribute; and”
 *
 * TS 29.535 V19.5.0 clause 4.2.2.3.2: “If the requested AKMA Application Key information for the UE does not exist, the AAnF shall respond with "204 No Content".”
 *
 * TS 29.535 V19.5.0 clause 4.2.2.3.2: “If KAKMA is not present in the AAnF, the AAnF shall reply with an HTTP "403 Forbidden" status code and the response message body including a ProblemDetails data structure with the "cause" attribute set to the "K_AKMA_NOT_PRESENT" application error specified in table 5.1.7.3-1.”
 *
 * TS 29.535 V19.5.0 clause 5.1.7.3: “Indicates that the AAnF identifies the request is for a roaming UE and denies the request if the AKMA service is not allowed for the roaming UE.”
 *
 * TS 29.535 V19.5.0 clause 5.1.8: “This feature indicates the support of sending the GPSI as an alternative UE ID to an internal AF based on local policy.”
 *
 * TS 29.522 V19.7.0 clause 5.14.5.4.2: “Identification of AF which is formatted as the following string: "<FQDN>.<Ua* security protocol id>"”
 *
 * The AAnF is a stand-in server (libmicrohttpd) that answers the POST of the Naanf_AKMA operation as the test says. The MRK values are those that
 * tests/data/akma_known_answers.py makes with hmac and hashlib, which share no code with the MBSSF module. At the end the MBSSF endpoint, with this provider, a
 * stand-in AAnF and a stand-in BSF, is asked to register UEs by libcurl: one that authenticates with AKMA (A-KID as the username, the MRK from KAF as the password)
 * and one with GBA, next to each other. */

#include <curl/curl.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <strings.h>

#include "Akma.hh"
#include "Crypto.hh"
#include "Gba.hh"
#include "HttpServer.hh"
#include "Json.hh"
#include "KeyManagementXml.hh"
#include "Mbssf.hh"
#include "standin_json_server.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using std::chrono::seconds;
using Clock = std::chrono::system_clock;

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

static const char *kOperation = "/naanf-akma/v1/retrieve-applicationkey";

static std::string hex(const Bytes &b) { return crypto::toHex(b); }
static Bytes unhex(const std::string &s) { return crypto::fromHex(s).value(); }

/* The answer of an AAnF with KAF and the optional members. */
static std::string response(const std::string &kaf, const std::string &expiry, const std::string &gpsi = "", const std::string &supi = "")
{
    std::string j = "{";
    if (!kaf.empty()) j += "\"kaf\":\"" + kaf + "\",";
    if (!expiry.empty()) j += "\"expiry\":\"" + expiry + "\",";
    if (!gpsi.empty()) j += "\"gpsi\":\"" + gpsi + "\",";
    if (!supi.empty()) j += "\"supi\":\"" + supi + "\",";
    j.pop_back();
    return j + "}";
}

struct Clocked {
    TimePoint now = Clock::time_point(seconds(1'800'000'000));   // 2027-01-15T08:00:00Z
    std::function<TimePoint()> fn() { return [this] { return now; }; }
};

struct Reply {
    CURLcode code = CURLE_OK;
    long status = 0;
    std::string headers, body;
    std::string header(const std::string &name) const
    {
        const std::string key = name + ":";
        /* libcurl answers the challenge itself, so the headers are those of two responses: the last is the one that counts. */
        std::size_t pos = headers.rfind("HTTP/1.1 ");
        if (pos == std::string::npos) pos = 0;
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

/* A POST of a registration, with libcurl's Digest when there is a user, and the User-Agent that the test gives. */
static Reply registerWithDigest(const std::string &url, const std::string &user, const std::string &password, const std::string &user_agent, const std::string &body)
{
    Reply reply;
    CURL *curl = curl_easy_init();
    curl_slist *list = curl_slist_append(nullptr, ("Content-Type: " + std::string(keyxml::kRegisterType)).c_str());
    list = curl_slist_append(list, "Expect:");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, user_agent.c_str());
    if (!user.empty()) {
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
        curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &reply.headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
    reply.code = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &reply.status);
    curl_slist_free_all(list);
    curl_easy_cleanup(curl);
    return reply;
}

struct NullDistributor : KeyDistributor {
    void deliver(const Delivery &) override {}
};

/* A provider that gives the keys it is told to, to see which of the two the endpoint asks. */
struct FixedCredentials : CredentialProvider {
    std::map<std::string, UeCredentials> known;
    int asked = 0;
    CredentialLookup find(const std::string &username) override
    {
        asked++;
        CredentialLookup l;
        const auto it = known.find(username);
        if (it == known.end()) return l;
        l.status = CredentialLookup::Status::Found;
        l.credentials = it->second;
        return l;
    }
};

int main()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);

    /* The values of tests/data/akma_known_answers.py. */
    const std::string kaf_a = "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f";
    const std::string mrk_a = "7c3b5373aa0af6f11311a35052c58b641668e3f7429fac322e0f627bbb55c94b";
    const std::string kaf_b = "3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c";
    const std::string kaf_b_base64 = "PDw8PDw8PDw8PDw8PDw8PDw8PDw8PDw8PDw8PDw8PDw=";
    const std::string mrk_b = "4d394a1b712a9b8c6c09c694de66031fc1047cb27ace4be9d85f1ea2db2f95cb";
    const std::string future = "2027-01-15T09:00:00Z";
    const std::string past = "2027-01-15T07:00:00Z";

    check(hex(akma::mrkFromKaf(unhex(kaf_a))) == mrk_a, "the MRK from KAF is the one that the independent script makes");
    check(hex(akma::mrkFromKaf(unhex(kaf_b))) == mrk_b, "and for the second KAF");
    check(akma::afId("bmsc.example.org", "0100000001") == "bmsc.example.org.0100000001", "the AfId is the FQDN and the Ua security protocol identifier");

    StandInJsonServer aanf;
    check(aanf.start(), "the stand-in AAnF listens");
    CurlPoster poster;
    AkmaConfig config;
    config.aanfUrl = aanf.url();
    config.afFqdn = "bmsc.example.org";
    config.maxCacheAge = seconds(30);
    Clocked clock;
    std::vector<std::string> logs;
    auto make = [&](AkmaConfig c) {
        auto provider = std::make_unique<AkmaCredentialProvider>(c, poster, clock.fn());
        provider->logger = [&](int, const std::string &m) { logs.push_back(m); };
        return provider;
    };
    const std::string akid = "rid012.atid019345346@5gc.mnc012.mcc345.3gppnetwork.org";

    /* The request and the key. */
    {
        auto provider = make(config);
        aanf.answer(200, response(kaf_a, future, "msisdn-31612345678"));
        const CredentialLookup l = provider->find(akid);
        check(l.status == CredentialLookup::Status::Found, "an A-KID that the AAnF knows");
        check(hex(l.credentials.muk) == kaf_a, "the MUK is KAF");
        check(hex(l.credentials.mrk) == mrk_a, "the MRK is derived from KAF");
        check(l.credentials.userId == "msisdn-31612345678", "the user is the GPSI that the AAnF gives");
        const auto seen = aanf.seen();
        check(seen.size() == 1 && seen[0].method == "POST" && seen[0].url == kOperation, "one POST of the retrieve-applicationkey operation");
        check(seen.size() == 1 && seen[0].contentType.find("application/json") == 0, "with a JSON body");
        std::string why;
        const auto request = seen.empty() ? std::nullopt : parseJson(seen[0].body, &why);
        check(request && request->stringAt("afId") == "bmsc.example.org.0100000001", "the identification of the AF");
        check(request && request->stringAt("aKId") == akid, "and the A-KID");
        check(request && request->stringAt("suppFeat") == "3", "the features of the GPSI and of the roaming restriction are said to be supported");
        check(request && !request->find("anonInd"), "it is not a request for an anonymous user");

        /* The other forms of what the AAnF gives. */
        aanf.answer(200, response(kaf_b, future, "", "imsi-001010000000001"));
        const CredentialLookup s = provider->find(akid + "x");
        check(s.status == CredentialLookup::Status::Found && s.credentials.userId == "imsi-001010000000001", "the SUPI when the AAnF gave no GPSI");
        aanf.answer(200, response(kaf_b, future));
        const CredentialLookup n = provider->find(akid + "y");
        check(n.status == CredentialLookup::Status::Found && n.credentials.userId.empty(), "no user when it gave neither");
        aanf.answer(200, response(kaf_b_base64, future));
        const CredentialLookup b = provider->find(akid + "z");
        check(b.status == CredentialLookup::Status::Found && hex(b.credentials.muk) == kaf_b && hex(b.credentials.mrk) == mrk_b, "KAF as the Base64 of its 32 octets is read too");
    }

    /* What the AAnF can answer instead. */
    {
        auto provider = make(config);
        aanf.answer(204, "");
        check(provider->find(akid).status == CredentialLookup::Status::Unknown, "204: no key for the A-KID, the UE is asked again");
        aanf.answer(404, "{}");
        check(provider->find(akid).status == CredentialLookup::Status::Unknown, "404: the same");
        aanf.answer(403, "{\"cause\":\"K_AKMA_NOT_PRESENT\"}");
        check(provider->find(akid).status == CredentialLookup::Status::Unknown, "403 with K_AKMA_NOT_PRESENT: the same");
        aanf.answer(403, "{\"cause\":\"ROAMING_AKMA_SERVICE_DENIED\"}");
        check(provider->find(akid).status == CredentialLookup::Status::Forbidden, "403 with ROAMING_AKMA_SERVICE_DENIED: the UE may not use AKMA");
        aanf.answer(403, "{\"cause\":\"UNSPECIFIED\"}");
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "any other 403: this AF is not authorized at the AAnF, unavailable");
        aanf.answer(403, "not json");
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "a 403 without a ProblemDetails: unavailable");
        aanf.answer(500, "{}");
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "500: unavailable");
        aanf.answer(200, "not json");
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "an answer that is not JSON: unavailable");
        aanf.answer(200, response("", future));
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "an answer without kaf: unavailable");
        aanf.answer(200, response("0011", future));
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "a kaf that is not 256 bits: unavailable");
        aanf.answer(200, response(std::string(64, 'g'), future));
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "a kaf that is neither hexadecimal nor Base64 of 32 octets: unavailable");
        aanf.answer(200, response(kaf_a, ""));
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "an answer without the expiry time of KAF: unavailable");
        aanf.answer(200, response(kaf_a, "tomorrow"));
        check(provider->find(akid).status == CredentialLookup::Status::Unavailable, "an expiry time that is not a time: unavailable");
        aanf.answer(200, response(kaf_a, past));
        check(provider->find(akid).status == CredentialLookup::Status::Unknown, "KAF that has expired is not used: the UE is asked again");
        check(provider->aanfRequests() == 14, "each of them went to the AAnF: nothing but a key is kept");

        CurlPoster::Options options;
        options.timeout = seconds(2);
        CurlPoster quick(options);
        AkmaConfig c = config;
        c.aanfUrl = "http://127.0.0.1:1";
        AkmaCredentialProvider none(c, quick, clock.fn());
        check(none.find(akid).status == CredentialLookup::Status::Unavailable, "an AAnF that does not answer: unavailable");
    }

    /* The cache. */
    {
        auto provider = make(config);
        aanf.forget();
        aanf.answer(200, response(kaf_a, future));
        check(provider->find(akid).status == CredentialLookup::Status::Found, "first request");
        check(provider->find(akid).status == CredentialLookup::Status::Found && aanf.seen().size() == 1, "the key of the same A-KID is kept: no second request to the AAnF");
        check(provider->find(akid + "2").status == CredentialLookup::Status::Found && aanf.seen().size() == 2, "another A-KID is asked for");
        clock.now += seconds(31);
        check(provider->find(akid).status == CredentialLookup::Status::Found && aanf.seen().size() == 3, "after the cache age the AAnF is asked again");

        clock.now = Clock::time_point(seconds(1'800'000'000));
        auto expiring = make(config);
        aanf.forget();
        aanf.answer(200, response(kaf_a, "2027-01-15T08:00:10Z"));
        check(expiring->find(akid).status == CredentialLookup::Status::Found, "a KAF with an expiry time");
        clock.now += seconds(5);
        check(expiring->find(akid).status == CredentialLookup::Status::Found && aanf.seen().size() == 1, "is kept until then");
        clock.now += seconds(10);
        check(expiring->find(akid).status == CredentialLookup::Status::Unknown && aanf.seen().size() == 2, "and not after it: the AAnF is asked and says that it has expired");
    }

    /* A redirection to another instance of the AAnF is followed. */
    {
        StandInJsonServer other;
        check(other.start(), "a second stand-in AAnF");
        other.answer(200, response(kaf_a, future));
        aanf.answer(307, "", other.url() + kOperation);
        auto provider = make(config);
        aanf.forget();
        clock.now = Clock::time_point(seconds(1'800'000'000));
        const CredentialLookup l = provider->find(akid);
        check(l.status == CredentialLookup::Status::Found && hex(l.credentials.mrk) == mrk_a, "a 307 with a Location header: the other instance gives KAF");
        const auto seen = other.seen();
        check(seen.size() == 1 && seen[0].method == "POST" && !seen[0].body.empty() && seen[0].body == aanf.seen()[0].body, "the same POST with the same body went there");
    }

    /* The challenge: the realm of AKMA for a UE that says it supports AKMA, and only for it. */
    {
        FixedCredentials gba_keys, akma_keys;
        LocalAuthorizer authorizer;
        authorizer.allowAll();
        NullDistributor distributor;
        MbssfConfig mc;
        mc.nafFqdn = "bmsc.example.org";
        Mbssf without(mc, gba_keys, authorizer, distributor);
        Mbssf with(mc, gba_keys, authorizer, distributor);
        with.setAkmaCredentials(&akma_keys);
        auto realmOf = [&](Mbssf &m, const std::string &user_agent) {
            HttpRequest r;
            r.method = "POST";
            r.target = "/keymanagement?requesttype=register";
            r.headers["content-type"] = keyxml::kRegisterType;
            if (!user_agent.empty()) r.headers["user-agent"] = user_agent;
            const HttpResponse h = m.handle(r, Clock::now()).response;
            const std::string field = h.header("WWW-Authenticate");
            const auto pos = field.find("realm=\"");
            return h.status == 401 && pos != std::string::npos ? field.substr(pos + 7, field.find('"', pos + 7) - pos - 7) : std::string("none:" + std::to_string(h.status));
        };
        check(realmOf(with, "") == "3GPP-bootstrapping@bmsc.example.org", "a request without a User-Agent: the realm of GBA");
        check(realmOf(with, "client/1.0 3gpp-akma/1.0") == "3GPP-bootstrapping-akma@bmsc.example.org", "the product token 3gpp-akma: the realm of AKMA");
        check(realmOf(with, "3GPP-AKMA") == "3GPP-bootstrapping-akma@bmsc.example.org", "compared without regard to case, and without a version");
        check(realmOf(with, "client/1.0 (3gpp-akma)") == "3GPP-bootstrapping@bmsc.example.org", "a comment is not a product token");
        check(realmOf(with, "x3gpp-akma/1 3gpp-akma-not/2") == "3GPP-bootstrapping@bmsc.example.org", "nor is a longer name");
        check(realmOf(without, "client/1.0 3gpp-akma/1.0") == "3GPP-bootstrapping@bmsc.example.org", "AKMA that is not set up is not offered");
        check(gba_keys.asked == 0 && akma_keys.asked == 0, "nobody is asked for a key before there are credentials");
    }

    /* The endpoint with both: a UE with AKMA and a UE with GBA, side by side. */
    {
        const std::string service = "urn:3gpp:mbms:example:service:1";
        StandInJsonServer bsf;
        check(bsf.start(), "a stand-in BSF");
        const std::string gba_key = "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
        const std::string gba_mrk = "96404969f502440305f7da54c58d513452e111d8fdac531eaf4403ac780db495";
        bsf.answer(200, "{\"meKeyMaterial\":\"" + gba_key + "\",\"gbaType\":\"3G_GBA\",\"impi\":\"impi-0001@ims.example.org\"}");
        aanf.forget();
        aanf.answer(200, response(kaf_a, "2099-01-01T00:00:00Z", "gpsi-0001"));

        GbaConfig gc;
        gc.bsfUrl = bsf.url();
        gc.nafFqdn = "mbssf.test";
        GbaCredentialProvider gba(gc, poster, [] { return Clock::now(); });
        AkmaConfig ac = config;
        ac.afFqdn = "mbssf.test";
        AkmaCredentialProvider akma_provider(ac, poster, [] { return Clock::now(); });

        LocalAuthorizer authorizer;
        authorizer.allow("gpsi-0001", service);
        authorizer.allow("impi-0001@ims.example.org", service);
        NullDistributor distributor;
        MbssfConfig mc;
        mc.nafFqdn = "mbssf.test";
        Mbssf mbssf(mc, gba, authorizer, distributor);
        mbssf.setAkmaCredentials(&akma_provider);
        mbssf.protectSession("session-1", KeyDomainId::fromPlmn("001", "01").value(), KeyPolicy{}, Clock::now());
        ProtectedService s1;
        s1.serviceId = service;
        s1.sessionId = "session-1";
        check(mbssf.addService(s1), "a protected service");
        HttpServer server;
        HttpServer::Options options;
        options.address = "127.0.0.1";
        check(server.start(mbssf, options), "the MBSSF endpoint listens");
        const std::string url = "http://127.0.0.1:" + std::to_string(server.port()) + "/keymanagement?requesttype=register";
        const std::string body = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>" + service +
                                 "</serviceID></mbmsSecurityRegister>";

        Reply challenge = registerWithDigest(url, "", "", "ue/1.0 3gpp-akma/1.0", body);
        check(challenge.status == 401 && challenge.header("WWW-Authenticate").find("realm=\"3GPP-bootstrapping-akma@mbssf.test\"") != std::string::npos,
              "on the network, a UE that supports AKMA is challenged in the realm of AKMA");
        Reply wrong = registerWithDigest(url, akid, crypto::base64Encode(unhex(kaf_a)), "ue/1.0 3gpp-akma/1.0", body);
        check(wrong.status == 401, "KAF itself as the password is not accepted: the password is the MRK derived from it");
        Reply right = registerWithDigest(url, akid, crypto::base64Encode(unhex(mrk_a)), "ue/1.0 3gpp-akma/1.0", body);
        check(right.code == CURLE_OK && right.status == 200, "the MRK from KAF as the password: the UE is registered");
        const auto statuses = keyxml::parseRegistrationResponse(right.body);
        check(statuses && statuses->size() == 1 && (*statuses)[0].second == "200 OK", "to the user service (authorized as the GPSI of the AAnF)");
        check(aanf.seen().size() == 1 && bsf.seen().empty(), "the AAnF was asked once, the BSF not at all");
        check(!aanf.seen().empty() && parseJson(aanf.seen()[0].body) && parseJson(aanf.seen()[0].body)->stringAt("afId") == "mbssf.test.0100000001", "with the AfId of this server");

        Reply gba_challenge = registerWithDigest(url, "", "", "ue/1.0", body);
        check(gba_challenge.status == 401 && gba_challenge.header("WWW-Authenticate").find("realm=\"3GPP-bootstrapping@mbssf.test\"") != std::string::npos,
              "a UE that does not say that it supports AKMA is challenged in the realm of GBA");
        Reply gba_ue = registerWithDigest(url, "bt-0001@bsf.example.org", crypto::base64Encode(unhex(gba_mrk)), "ue/1.0", body);
        check(gba_ue.status == 200 && bsf.seen().size() == 1, "and registers with GBA, the BSF being asked for its key");
        check(mbssf.registrationCount() == 2, "both are registered");

        aanf.answer(500, "{}");
        Reply failing = registerWithDigest(url, "rid999.atid999@5gc.mnc012.mcc345.3gppnetwork.org", crypto::base64Encode(unhex(mrk_a)), "ue/1.0 3gpp-akma/1.0", body);
        check(failing.status == 504 && failing.header("WWW-Authenticate").empty(), "an AAnF that fails: an error without the realm of the challenge");
        aanf.answer(204, "");
        Reply unknown = registerWithDigest(url, "rid998.atid998@5gc.mnc012.mcc345.3gppnetwork.org", crypto::base64Encode(unhex(mrk_a)), "ue/1.0 3gpp-akma/1.0", body);
        check(unknown.status == 401 && unknown.header("WWW-Authenticate").find("realm=\"3GPP-bootstrapping-akma@mbssf.test\"") != std::string::npos, "an A-KID that the AAnF does not know: 401 in the realm of AKMA");
        aanf.answer(403, "{\"cause\":\"ROAMING_AKMA_SERVICE_DENIED\"}");
        Reply roaming = registerWithDigest(url, "rid997.atid997@5gc.mnc012.mcc345.3gppnetwork.org", crypto::base64Encode(unhex(mrk_a)), "ue/1.0 3gpp-akma/1.0", body);
        check(roaming.status == 403, "a roaming UE that the AAnF will not serve: 403");
        server.stop();
    }

    curl_global_cleanup();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
