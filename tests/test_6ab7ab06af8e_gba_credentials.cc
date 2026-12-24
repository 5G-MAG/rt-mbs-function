/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: GBA, the keys of the UEs from the BSF, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Case 6ab7ab06af8e: the UE authenticates to the MBSSF based on GBA, where the MBSSF is the NAF and gets the keys from the BSF.
 *
 * TS 33.246 V19.0.0 clause 6.1: “The BM-SC will act as a NAF (Network Application Function) according to TS 33.220 [6].”
 *
 * TS 33.246 V19.0.0 clause 6.1: “Along with the GBA-keys the BSF shall send the IMPI of the user to the BM-SC.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “A run of GBA_ME or 2G GBA results in the BM-SC sharing a key Ks_NAF with the ME.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “Both the BM-SC and the ME use the key Ks_NAF as MUK.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “The key MRK is derived from the key Ks_NAF by the BM-SC and the ME as specified in Annex F of this specification.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “In case the UICC supports MBMS then this key Ks_int_NAF is used by the BM-SC and the UICC as the key MUK (MBMS User Key) to protect MSK (MBMS Service Key) deliveries to the UICC as described within clause 6.3.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “The key Ks_ext_NAF is used as the key MRK (MBMS Request Key) within the protocols as described within clause 6.2.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “In case the UICC does not support MBMS then the key Ks_int_NAF can not be used for ME based key management, but the key Ks_ext_NAF shall be used as MUK and the key MRK is derived from the key Ks_ext_NAF by the BM-SC and the ME as specified in Annex F of this specification.”
 *
 * TS 33.246 V19.0.0 clause F: “MRK = KDF (Ks_NAF, "mbms-mrk") in case of GBA_ME run;”
 *
 * TS 33.246 V19.0.0 clause F: “MRK = KDF (Ks_ext_NAF, "mbms-mrk") in case of GBA_U run.”
 *
 * TS 33.246 V19.0.0 clause F: “FC = 0x01,”
 *
 * TS 33.246 V19.0.0 clause F: “P0 = "mbms-mrk" (i.e. 0x6d 0x62 0x6d 0x73 0x2d 0x6d 0x72 0x6b), and”
 *
 * TS 33.246 V19.0.0 clause F: “L0 = length of P0 is 8 octets (i.e. 0x00 0x08).”
 *
 * TS 33.220 V19.1.0 clause B.2.0: “S = FC || P0 || L0 || P1 || L1 || P2 || L2 || P3 || L3 ||... || Pn || Ln”
 *
 * TS 33.220 V19.1.0 clause B.2.0: “derived key = HMAC-SHA-256 ( Key , S )”
 *
 * TS 33.220 V19.1.0 clause 5.3.3: “If the NAF indicated in its request that it is GBA_U aware, the BSF supplies to NAF both keys, Ks_ext_NAF, and Ks_int_NAF, otherwise the BSF supplies only Ks_ext_NAF.”
 *
 * TS 33.220 V19.1.0 clause H.3: “( 0x01,0x00,0x00,0x00,0x01 ) Ua security protocols according to TS 33.246 [26].”
 *
 * TS 24.109 V19.0.0 clause 5.2.5: “The NAF shall indicate to the UE that the existing bootstrapped security association used in the last HTTP request sent by the UE has expired and that a new bootstrapped security association is required by sending an HTTP response described in clause 5.2.3.”
 *
 * TS 29.309 V19.1.0 clause 5.2.2.2.2: “The request includes the B-TID, the NAF-Id and optionally a flag to indicate that the NAF is GBA_U aware, and a list of GAA Service Identifiers (GSID).”
 *
 * TS 29.309 V19.1.0 clause 5.2.2.2.2: “Optionally, it may include additional key material (i.e. Ks_int_NAF), application-specific user security settings and the UE private identity.”
 *
 * TS 29.309 V19.1.0 clause 5.2.2.2.2: “In the case of redirection, the GBA BSF shall return 3xx status code, which shall contain a Location header with an URI pointing to the endpoint of another GBA BSF (service) instance.”
 *
 * TS 29.309 V19.1.0 clause 6.1.6.3.2: “ME key material, containing a 256-bit key, encoded as a sequence of 64 hexadecimal characters.”
 *
 * TS 29.309 V19.1.0 clause 6.1.4.2.2: “The NAF is not authorized to request Bootstrapping Information from the GBA BSF.”
 *
 * TS 26.517 V19.3.0 clause 5.2.10: “Indicates whether UICC-based key management is required for the parent MBS Distribution Session. If false or omitted, this is not required.”
 *
 * TS 26.517 V19.3.0 clause 5.2.10: “Indicates whether the 2G GBA is permitted for the parent MBS Distribution Session. If false or omitted, this is not permitted.”
 *
 * The BSF is a stand-in server (libmicrohttpd) that answers the POST of the Nbsp_GBA operation as the test says. The MRK values are those that
 * tests/data/gba_known_answers.py makes with hmac and hashlib, which share no code with the MBSSF module. At the end the MBSSF endpoint, with this provider and a stand-in
 * BSF, is asked to register a UE by libcurl, whose password is the Base64 of that MRK: the registration works only when the module derived the same MRK. */

#include <curl/curl.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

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

static const char *kOperation = "/nbsp-gba/v1/bootstrapping-info-retrieval";

static std::string hex(const Bytes &b) { return crypto::toHex(b); }
static Bytes unhex(const std::string &s) { return crypto::fromHex(s).value(); }

/* The answer of a BSF with the given key material and the optional members. */
static std::string response(const std::string &me_key, const std::string &uicc_key = "", const std::string &type = "", const std::string &expiry = "", const std::string &impi = "")
{
    std::string j = "{\"meKeyMaterial\":\"" + me_key + "\"";
    if (!uicc_key.empty()) j += ",\"uiccKeyMaterial\":\"" + uicc_key + "\"";
    if (!type.empty()) j += ",\"gbaType\":\"" + type + "\"";
    if (!expiry.empty()) j += ",\"keyExpiryTime\":\"" + expiry + "\"";
    if (!impi.empty()) j += ",\"impi\":\"" + impi + "\"";
    return j + ",\"bootstrappingInfoCreationTime\":\"2026-12-24T10:00:00Z\"}";
}

struct Clocked {
    TimePoint now = Clock::time_point(seconds(1'800'000'000));
    std::function<TimePoint()> fn() { return [this] { return now; }; }
};

struct Reply {
    CURLcode code = CURLE_OK;
    long status = 0;
    std::string body;
};

static std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

static Reply registerWithDigest(const std::string &url, const std::string &user, const std::string &password, const std::string &body)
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
    curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
    curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &reply.body);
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

int main()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);

    /* The values of tests/data/gba_known_answers.py. */
    const std::string key_a = "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
    const std::string mrk_a = "96404969f502440305f7da54c58d513452e111d8fdac531eaf4403ac780db495";
    const std::string key_b = "a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5";
    const std::string mrk_b = "8dca84126c46b20ccfa31d8fc977b7c03ebb7238abc4aae414e4b5e20d14ebce";
    const std::string key_c = "00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210";
    const std::string mrk_c = "908f48c4cf19f86d801e20b894aa9b597fa37fc165b2301b45877e2eefd1f040";

    /* The key derivation function and the MRK. */
    check(hex(gba::mrkFromNafKey(unhex(key_a))) == mrk_a, "the MRK of the first key is the one that the independent script makes");
    check(hex(gba::mrkFromNafKey(unhex(key_b))) == mrk_b, "the MRK of the second key");
    check(hex(gba::mrkFromNafKey(unhex(key_c))) == mrk_c, "the MRK of the third key");
    {
        const std::string s = "016d626d732d6d726b0008";
        check(hex(gba::kdf(unhex(key_a), unhex(s))) == mrk_a, "the KDF over S = FC || P0 || L0 of the MRK gives the same octets");
    }
    check(std::string(gba::kUaSecurityProtocolId) == "0100000001", "the Ua security protocol identifier of TS 33.246 is five octets, ten hexadecimal characters");

    /* The reader of the answers of the BSF: what a JSON text may hold, and what it may not. */
    {
        std::string why;
        const auto v = parseJson(" {\"a\": [1, -2.5e1, true, false, null, \"x\"], \"b\": {\"c\": \"\\u00e9\\ud83d\\ude00\\n\\\"\"}} ", &why);
        check(v && v->type == JsonValue::Type::Object && v->find("a") && v->find("a")->array.size() == 6, "an object with an array");
        check(v && v->find("a") && v->find("a")->array[1].number == -25.0 && v->find("a")->array[2].boolean && v->find("a")->array[4].type == JsonValue::Type::Null, "numbers, booleans and null");
        check(v && v->find("b") && v->find("b")->stringAt("c") == "\xC3\xA9\xF0\x9F\x98\x80\n\"", "escapes and a surrogate pair become UTF-8");
        check(!parseJson("{} x", &why) && !why.empty(), "something after the value is refused");
        check(!parseJson("{\"a\":1", &why), "an object that is not closed");
        check(!parseJson("\"abc", &why), "a string that is not closed");
        check(!parseJson("\"a\tb\"", &why), "a control character in a string");
        check(!parseJson("\"\\q\"", &why), "an escape that does not exist");
        check(!parseJson("\"\\ud83d\"", &why) && !parseJson("\"\\ude00\"", &why), "half of a surrogate pair");
        check(!parseJson("", &why) && !parseJson("   ", &why), "an empty text");
        check(!parseJson("[1,]", &why) && !parseJson("{\"a\" 1}", &why) && !parseJson("1-2", &why), "a trailing comma, a missing colon and a malformed number");
        check(!parseJson(std::string(40, '[') + std::string(40, ']'), &why), "nesting that is too deep");
        check(parseJson(std::string(30, '[') + std::string(30, ']')).has_value(), "and nesting that is not");
        check(!parseJson(std::string((1u << 20) + 1, ' ')), "a text over a mebibyte");
        const std::string raw = std::string("a\"b\\c\n\x01") + "\xC3\xA9";
        const auto round = parseJson(jsonQuote(raw));
        check(round && round->type == JsonValue::Type::String && round->string == raw, "a string that is quoted reads back as it was");
    }

    StandInJsonServer bsf;
    check(bsf.start(), "the stand-in BSF listens");
    CurlPoster poster;
    GbaConfig config;
    config.bsfUrl = bsf.url();
    config.nafFqdn = "bmsc.example.org";
    config.maxCacheAge = seconds(30);
    Clocked clock;
    std::vector<std::string> logs;
    auto make = [&](GbaConfig c) {
        auto provider = std::make_unique<GbaCredentialProvider>(c, poster, clock.fn());
        provider->logger = [&](int, const std::string &m) { logs.push_back(m); };
        return provider;
    };
    const std::string btid = "bt-0001@bsf.example.org";

    /* A GBA_ME run: Ks_NAF is the MUK, the MRK is derived from it. */
    {
        auto provider = make(config);
        bsf.answer(200, response(key_a, "", "3G_GBA", "", "impi-0001@ims.example.org"));
        const CredentialLookup l = provider->find(btid);
        check(l.status == CredentialLookup::Status::Found, "a B-TID that the BSF knows");
        check(hex(l.credentials.muk) == key_a, "GBA_ME: the MUK is Ks_NAF");
        check(hex(l.credentials.mrk) == mrk_a, "GBA_ME: the MRK is KDF(Ks_NAF, mbms-mrk)");
        check(l.credentials.userId == "impi-0001@ims.example.org", "the IMPI of the BSF is the user");
        const auto seen = bsf.seen();
        check(seen.size() == 1 && seen[0].method == "POST" && seen[0].url == kOperation, "one POST of the bootstrapping-info-retrieval operation");
        check(seen.size() == 1 && seen[0].contentType.find("application/json") == 0, "with a JSON body");
        std::string why;
        const auto request = seen.empty() ? std::nullopt : parseJson(seen[0].body, &why);
        check(request && request->stringAt("btId") == btid, "the B-TID is in the request");
        const JsonValue *naf = request ? request->find("nafId") : nullptr;
        check(naf && naf->stringAt("nafFqdn") == "bmsc.example.org", "the NAF-Id has the FQDN of the NAF");
        check(naf && naf->stringAt("uaSecProtId") == "0100000001", "and the Ua security protocol identifier");
        check(request && !request->find("gbaUAware"), "the NAF is not said to be GBA_U aware when the keys are not managed on the UICC");
    }

    /* A GBA_U run with UICC key management: Ks_int_NAF is the MUK, Ks_ext_NAF the MRK. */
    {
        GbaConfig c = config;
        c.uiccKeyManagement = true;
        auto provider = make(c);
        bsf.forget();
        bsf.answer(200, response(key_b, key_c, "3G_GBA"));
        const CredentialLookup l = provider->find(btid);
        check(l.status == CredentialLookup::Status::Found, "GBA_U with UICC key management");
        check(hex(l.credentials.muk) == key_c, "the MUK is Ks_int_NAF");
        check(hex(l.credentials.mrk) == key_b, "the MRK is Ks_ext_NAF itself");
        const auto seen = bsf.seen();
        const auto request = seen.empty() ? std::nullopt : parseJson(seen[0].body);
        check(request && request->find("gbaUAware") && request->find("gbaUAware")->type == JsonValue::Type::Bool && request->find("gbaUAware")->boolean,
              "the NAF says that it is GBA_U aware");

        /* The same key material when the UICC key management is not required: the key of the ME is the MUK. */
        GbaConfig me = config;
        auto me_provider = make(me);
        const CredentialLookup m = me_provider->find("bt-0002@bsf.example.org");
        check(m.status == CredentialLookup::Status::Found && hex(m.credentials.muk) == key_b && hex(m.credentials.mrk) == mrk_b,
              "without UICC key management Ks_ext_NAF is the MUK and the MRK is derived from it");

        /* UICC key management, but the BSF gave no Ks_int_NAF: a GBA_ME run, the key of the ME. */
        bsf.answer(200, response(key_a, "", "3G_GBA"));
        const CredentialLookup n = provider->find("bt-0003@bsf.example.org");
        check(n.status == CredentialLookup::Status::Found && hex(n.credentials.muk) == key_a && hex(n.credentials.mrk) == mrk_a,
              "UICC key management and no Ks_int_NAF: the key of the ME is used as in a GBA_ME run");
    }

    /* 2G GBA. */
    {
        bsf.answer(200, response(key_a, "", "2G_GBA"));
        auto refused = make(config);
        check(refused->find(btid).status == CredentialLookup::Status::Forbidden, "a key of a 2G GBA run is refused when 2G GBA is not permitted");
        GbaConfig c = config;
        c.allow2gGba = true;
        auto allowed = make(c);
        const CredentialLookup l = allowed->find(btid);
        check(l.status == CredentialLookup::Status::Found && hex(l.credentials.mrk) == mrk_a, "and used when it is permitted");
    }

    /* What the BSF can answer instead. */
    {
        auto provider = make(config);
        bsf.answer(404, "{\"title\":\"unknown B-TID\"}");
        check(provider->find(btid).status == CredentialLookup::Status::Unknown, "404: the B-TID is not known, the UE is asked to bootstrap again");
        bsf.answer(403, "{\"title\":\"NAF not authorized\"}");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "403: the NAF is not authorized at the BSF, the keys are unavailable");
        bsf.answer(500, "{}");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "500: unavailable");
        bsf.answer(503, "{}");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "503: unavailable");
        bsf.answer(200, "not json");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "an answer that is not JSON: unavailable");
        bsf.answer(200, "{\"gbaType\":\"3G_GBA\"}");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "an answer without the ME key material: unavailable");
        bsf.answer(200, response("0011"));
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "ME key material that is not 256 bits: unavailable");
        bsf.answer(200, response(std::string(64, 'g')));
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "ME key material that is not hexadecimal: unavailable");
        GbaConfig c = config;
        c.uiccKeyManagement = true;
        auto uicc = make(c);
        bsf.answer(200, response(key_a, "abcd"));
        check(uicc->find(btid).status == CredentialLookup::Status::Unavailable, "UICC key material that is not 256 bits: unavailable");
        bsf.answer(200, "[]");
        check(provider->find(btid).status == CredentialLookup::Status::Unavailable, "an answer that is an array: unavailable");
        check(provider->bsfRequests() == 9, "each of them went to the BSF: nothing but a key is kept");
    }

    /* No BSF at all. */
    {
        GbaConfig c = config;
        c.bsfUrl = "http://127.0.0.1:1";
        CurlPoster::Options options;
        options.timeout = seconds(2);
        CurlPoster quick(options);
        GbaCredentialProvider provider(c, quick, clock.fn());
        check(provider.find(btid).status == CredentialLookup::Status::Unavailable, "a BSF that does not answer: unavailable");
    }

    /* The cache. */
    {
        auto provider = make(config);
        bsf.forget();
        bsf.answer(200, response(key_a));
        check(provider->find(btid).status == CredentialLookup::Status::Found, "first request");
        check(provider->find(btid).status == CredentialLookup::Status::Found && bsf.seen().size() == 1, "the key of the same B-TID is kept: no second request to the BSF");
        check(provider->find("bt-0009@bsf.example.org").status == CredentialLookup::Status::Found && bsf.seen().size() == 2, "another B-TID is asked for");
        clock.now += seconds(31);
        check(provider->find(btid).status == CredentialLookup::Status::Found && bsf.seen().size() == 3, "after the cache age the BSF is asked again");

        /* The key expiry time of the BSF limits it, and an expired key is not used. */
        clock.now = Clock::time_point(seconds(1'800'000'000));
        auto expiring = make(config);
        bsf.forget();
        bsf.answer(200, response(key_a, "", "", "2027-01-15T08:00:10Z"));   // 1'800'000'000 is 2027-01-15T08:00:00Z
        check(expiring->find(btid).status == CredentialLookup::Status::Found, "a key with an expiry time");
        clock.now += seconds(5);
        check(expiring->find(btid).status == CredentialLookup::Status::Found && bsf.seen().size() == 1, "kept until then");
        clock.now += seconds(10);
        bsf.answer(200, response(key_a, "", "", "2027-01-15T08:00:10Z"));
        check(expiring->find(btid).status == CredentialLookup::Status::Unknown, "a key that the BSF gives with an expiry time in the past is not used: the UE bootstraps again");
        bsf.answer(200, response(key_a, "", "", "2027-01-15T10:00:10+02:00"));
        check(expiring->find(btid).status == CredentialLookup::Status::Unknown, "also when the time has an offset");
        bsf.answer(200, response(key_a, "", "", "2027-01-15T08:00:40.5Z"));
        check(expiring->find(btid).status == CredentialLookup::Status::Found, "a time with a fraction of a second, in the future");
    }

    /* A redirection to another instance of the BSF is followed. */
    {
        StandInJsonServer other;
        check(other.start(), "a second stand-in BSF");
        other.answer(200, response(key_a));
        bsf.answer(307, "", other.url() + kOperation);
        auto provider = make(config);
        bsf.forget();
        const CredentialLookup l = provider->find(btid);
        check(l.status == CredentialLookup::Status::Found && hex(l.credentials.mrk) == mrk_a, "a 307 with a Location header: the other instance gives the key");
        const auto seen = other.seen();
        check(seen.size() == 1 && seen[0].method == "POST" && !seen[0].body.empty() && seen[0].body == bsf.seen()[0].body, "the same POST with the same body went there");
    }

    /* The endpoint of the MBSSF with this provider: the registration of a UE whose password is the MRK of the independent script. */
    {
        const std::string service = "urn:3gpp:mbms:example:service:1";
        bsf.answer(200, response(key_a, "", "3G_GBA", "", "impi-0001@ims.example.org"));
        bsf.forget();
        GbaConfig c = config;
        c.nafFqdn = "mbssf.test";
        GbaCredentialProvider provider(c, poster, [] { return Clock::now(); });

        LocalAuthorizer authorizer;
        authorizer.allow("impi-0001@ims.example.org", service);
        NullDistributor distributor;
        MbssfConfig mc;
        mc.nafFqdn = "mbssf.test";
        Mbssf mbssf(mc, provider, authorizer, distributor);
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

        Reply wrong = registerWithDigest(url, btid, crypto::base64Encode(unhex(key_a)), body);
        check(wrong.code == CURLE_OK && wrong.status == 401, "the key Ks_NAF itself as the password: not accepted, the password is the MRK");
        Reply right = registerWithDigest(url, btid, crypto::base64Encode(unhex(mrk_a)), body);
        check(right.code == CURLE_OK && right.status == 200, "the Base64 of the MRK of the independent script: the UE is registered");
        const auto statuses = keyxml::parseRegistrationResponse(right.body);
        check(statuses && statuses->size() == 1 && (*statuses)[0].second == "200 OK", "to the user service");
        check(mbssf.registrationCount() == 1, "and counted");
        const auto seen = bsf.seen();
        check(seen.size() == 1, "the BSF was asked once: the key was kept for the second request");

        bsf.answer(404, "{}");
        Reply unknown = registerWithDigest(url, "bt-7777@bsf.example.org", crypto::base64Encode(unhex(mrk_a)), body);
        check(unknown.status == 401, "a B-TID that the BSF does not know: the UE gets a 401 to bootstrap");
        bsf.answer(500, "{}");
        Reply failing = registerWithDigest(url, "bt-8888@bsf.example.org", crypto::base64Encode(unhex(mrk_a)), body);
        check(failing.status == 504, "a BSF that fails: 504");
        bsf.answer(200, response(key_a, "", "2G_GBA"));
        Reply two_g = registerWithDigest(url, "bt-9999@bsf.example.org", crypto::base64Encode(unhex(mrk_a)), body);
        check(two_g.status == 403, "a key of a 2G GBA run, not permitted: 403");
        server.stop();
    }

    curl_global_cleanup();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
