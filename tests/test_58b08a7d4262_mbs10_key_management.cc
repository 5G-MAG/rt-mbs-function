/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the key management procedures of the MBS-10 reference point, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 58b08a7d4262, 8f401d02072e, 648f7b256c85, e23e8a63a00a and 12c76a2b22c6: the MBSSF endpoint of the MBS-10 reference point, where the UE registers to a
 * protected user service, asks for its MSK and deregisters, authenticated with HTTP Digest.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.6: “The endpoint exposed by the MBSSF to the MBSF Client at reference point MBS 10 for the purpose of MBS Service Key (MSK) retrieval shall comply with the general provisions specified in clause 8.2.1.1.”
 *
 * TS 26.517 V19.3.0 clause 8.2.1.6: “All responses from the MBSSF that carry a message body shall include a strong entity tag in the form of an ETag response header field and a modification timestamp in the form of a Last-Modified response header per clause 8.8 of RFC 9110 [19].”
 *
 * TS 26.517 V19.3.0 clause 8.2.1.6: “All endpoints exposed by the MBSSF shall support conditional HTTP requests using the header fields If-none-Match and If-Modified-Since per clause 13 of RFC 9110 [19].”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the HTTP version shall be 1.1 which is specified in RFC 2616 [19];”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the Request-URI shall contain an URI parameter "requesttype" that shall be set to "register", i.e. Request-URI takes the form of "/keymanagement?requesttype= register";”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the HTTP header Content-Type shall be the MIME type of the payload, i.e. "application/mbms-register+xml". The XML schema of the payload is specified in TS 26.346 [13];”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “The BM-SC Key Management function shall verify that the subscriber is authorized to register to the particular MBMS User Service.”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the HTTP header Content-Type shall be the MIME type of the payload, i.e. "application/mbms-register-response+xml ". The XML schema of the payload is specified in TS 26.346 [13];”
 *
 * TS 33.246 V19.0.0 clause G.2.1: “the HTTP payload shall contain a list including one status code for each MBMS User Service.”
 *
 * TS 33.246 V19.0.0 clause G.2.2: “the Request-URI shall contain an URI parameter "requesttype" that shall be set to "deregister", i.e. Request-URI takes the form of "keymanagement?requesttype= deregister";”
 *
 * TS 33.246 V19.0.0 clause G.2.2: “the HTTP header Content-Type shall be the MIME type of the payload, i.e. "application/mbms-register-response+xml". The XML schema of the payload is specified in TS 26.346 [13];”
 *
 * TS 33.246 V19.0.0 clause G.2.3: “the Request-URI shall contain an URI parameter "requesttype" that shall be set to "msk-request", i.e. Request-URI takes the form of "/keymanagement?requesttype= msk-request";”
 *
 * TS 33.246 V19.0.0 clause G.2.3: “the HTTP header Content-Type shall be the MIME type of the payload, i.e.. "application/mbms-msk+xml". The XML schema of the payload is specified in TS 26.346 [13];”
 *
 * TS 33.246 V19.0.0 clause G.2.3: “the HTTP header Content-Type shall be the MIME type of the payload, i.e.. " application/mbms-msk-response+xml". The XML schema of the payload is specified in TS 26.346 [13];”
 *
 * TS 33.246 V19.0.0 clause G.2.3: “The BM-SC Key Management function shall verify that the subscriber is authorized to receive the particular MSKs.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1A: “The BM-SC Key Request function authenticates the UE with HTTP Digest using MRK key as described in clause 6.2.1.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1A: “If the authentication fails, the BM-SC Key Request function resends HTTP 401 Authorization required message with the WWW-Authenticate header.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1A: “Any new registrations should override any existing registrations of the UE to the same MBMS User Services.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1A: “The BM-SC Key Distribution function initiates MSK delivery procedure(s) as specified in clause 6.3.2.3 for those MBMS User Services for which the response message indicated success.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1B: “The BM-SC should invalidate those MSKs from the UE, which are not used by any other MBMS User Services where the UE is registered.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.1: “If the authentication is successful, the BM-SC Key Request function shall verify whether the UE is registered to any MBMS User Service that uses the MSKs specified in the request.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.1: “When the Key Number part of the MSK ID is set to 0x0, this means the current MSK, see clause 6.3.2.1.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.1: “If the HTTP procedure above resulted to success, the BM-SC Key Distribution function initiates MSK delivery procedure as specified in clause 6.3.2.3.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.4: “When the BM-SC has processed the request message, it shall include a list of corresponding status codes in the HTTP response message, i.e. a status code for each MBMS User Service ID or MSK ID-Key Domain ID -pair.”
 *
 * TS 33.246 V19.0.0 clause 6.2.1.3: “the B-TID as specified in TS 33.220 [6] is used as username;”
 *
 * TS 33.246 V19.0.0 clause 6.2.1.3: “MRK (MBMS Request Key) is used as password.”
 *
 * TS 24.109 V19.0.0 clause 5.2.2.1: “the "username" parameter shall be the bootstrapping transaction identifier (B-TID);”
 *
 * TS 24.109 V19.0.0 clause 5.2.2.1: “The NAF specific key material (Ks_NAF or Ks_ext_NAF or Ks_int_NAF) is Base64 encoded as specified in RFC 4648 [37].”
 *
 * TS 24.109 V19.0.0 clause 5.2.2.1: “Both the UE and the NAF shall verify upon receiving each of the HTTP responses and HTTP requests that the second part of the realm attribute is equal to the FQDN of the NAF.”
 *
 * TS 24.109 V19.0.0 clause 5.2.4: “In particular, the "realm" attribute shall contain a prefix "3GPP-bootstrapping@" or "3GPP-bootstrapping-uicc@" or "3GPP-bootstrapping-digest", and this shall trigger UE to run bootstrapping procedure over Ub interface.”
 *
 * TS 26.517 V19.3.0 clause 5.2.10: “Indicates whether the 2G GBA is permitted for the parent MBS Distribution Session. If false or omitted, this is not permitted.”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “400 | Bad Request | No | Request could not be understood | Request was missing, or malformed”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “403 | Forbidden | No | BM-SC understood the request, but is refusing to fulfil it | The request was valid, but subscriber is not allowed to register to this particular MBMS User Service or UE requested MSK for a MBMS User Service where it was not registered or request contained unacceptable parameters”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “404 | Not Found | No | BM-SC has not found anything matching the Request-URI | The Request-URI was malformed and BM-SC cannot fulfil the request”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “405 | Method not allowed | No | The method specified in the Request-Line is not allowed for the resource identified by the Request-URI. | ”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “501 | Not Implemented | No | BM-SC does not support the requested functionality | The server does not contain particular BM-SC service requested”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “503 | Service Unavailable | Yes | BM-SC service is currently unavailable | BM-SC is temporarily unavailable, UE may repeat the request after delay indicated by "Retry-After" header”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “504 | Gateway Timeout | No | The server, while acting as a gateway or proxy, did not receive a timely response from the upstream server | The BM-SC did not get response over Zn interface.”
 *
 * TS 33.246 V19.0.0 table G.2.4-1: “505 | HTTP Version Not Supported | No | BM-SC does not support the HTTP protocol version that was used in the request line | UE should use HTTP/1.1 version with BM-SC”
 *
 * There was no MBSSF: no endpoint answered a registration, an MSK request or a deregistration (git grep of keymanagement, mbms-register gave nothing). The test is the
 * UE: it computes the Digest response with the formula of RFC 7616 (checked below against the example of RFC 2617 section 3.5) and reads the XML of the responses.
 * What the endpoint asks the key distribution function to deliver is recorded, not sent. */

#include <chrono>
#include <cstdio>
#include <map>
#include <string>

#include "Crypto.hh"
#include "KeyManagementXml.hh"
#include "Mbssf.hh"
#include "Xml.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using std::chrono::milliseconds;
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

static std::string hashHex(bool sha256, const std::string &s)
{
    return crypto::toHex(sha256 ? crypto::sha256(crypto::view(s)) : crypto::md5(crypto::view(s)));
}

/* The response value of RFC 7616 clause 3.4.1, with qop auth or auth-int. */
static std::string digestResponse(bool sha256, const std::string &user, const std::string &realm, const std::string &password, const std::string &method,
                                  const std::string &uri, const std::string &nonce, const std::string &nc, const std::string &cnonce,
                                  const std::string &qop, const std::string &body)
{
    const std::string ha1 = hashHex(sha256, user + ":" + realm + ":" + password);
    std::string a2 = method + ":" + uri;
    if (qop == "auth-int") a2 += ":" + hashHex(sha256, body);
    return hashHex(sha256, ha1 + ":" + nonce + ":" + nc + ":" + cnonce + ":" + qop + ":" + hashHex(sha256, a2));
}

static std::string field(const std::string &header, const std::string &name)
{
    const std::string key = name + "=";
    auto pos = header.find(key);
    while (pos != std::string::npos && pos > 0 && header[pos - 1] != ' ' && header[pos - 1] != ',') pos = header.find(key, pos + 1);
    if (pos == std::string::npos) return std::string();
    pos += key.size();
    if (pos < header.size() && header[pos] == '"') {
        const auto end = header.find('"', pos + 1);
        return header.substr(pos + 1, end - pos - 1);
    }
    const auto end = header.find(',', pos);
    return header.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
}

struct StubCredentials : CredentialProvider {
    std::map<std::string, UeCredentials> known;
    bool unavailable = false;
    bool forbidden = false;
    CredentialLookup find(const std::string &username) override
    {
        CredentialLookup l;
        if (unavailable) { l.status = CredentialLookup::Status::Unavailable; return l; }
        if (forbidden) { l.status = CredentialLookup::Status::Forbidden; return l; }
        const auto it = known.find(username);
        if (it == known.end()) return l;
        l.status = CredentialLookup::Status::Found;
        l.credentials = it->second;
        return l;
    }
};

struct RecordingDistributor : KeyDistributor {
    std::vector<Delivery> deliveries;
    void deliver(const Delivery &d) override { deliveries.push_back(d); }
};

/* A UE with a B-TID and the key that GBA gave it. */
struct Ue {
    std::string btid = "btid-0001@bsf.example.org";
    Bytes mrk = crypto::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff").value();
    Bytes muk = crypto::fromHex("ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100").value();
    std::string password() const { return crypto::base64Encode(mrk); }
    std::uint32_t nc = 0;
    std::string cnonce = "0a4f113b";
};

static HttpRequest post(const std::string &type, const std::string &content_type, const std::string &body)
{
    HttpRequest r;
    r.method = "POST";
    r.target = "/keymanagement?requesttype=" + type;
    r.peerAddress = "192.0.2.10";
    r.headers["content-type"] = content_type;
    r.headers["user-agent"] = "3gpp-gba";
    r.body = body;
    return r;
}

/* The request again with the credentials of the UE, answering the challenge of the MBSSF: the algorithm named in the \p algorithm (first one of them). */
static HttpRequest authorized(HttpRequest request, const Ue &ue_const, const HttpResponse &challenge, const std::string &qop = "auth", bool sha256 = true, const std::string &nc_override = "")
{
    Ue &ue = const_cast<Ue &>(ue_const);
    std::string header;
    for (const auto &[name, value] : challenge.headers) {
        if (name == "WWW-Authenticate" && (field(value, "algorithm") == (sha256 ? "SHA-256" : "MD5"))) header = value;
    }
    const std::string realm = field(header, "realm"), nonce = field(header, "nonce"), opaque = field(header, "opaque");
    char nc[16];
    std::snprintf(nc, sizeof(nc), "%08x", ++ue.nc);
    const std::string nc_text = nc_override.empty() ? nc : nc_override;
    const std::string response = digestResponse(sha256, ue.btid, realm, ue.password(), request.method, request.target, nonce, nc_text, ue.cnonce, qop, request.body);
    request.headers["authorization"] = "Digest username=\"" + ue.btid + "\", realm=\"" + realm + "\", nonce=\"" + nonce + "\", uri=\"" + request.target + "\", algorithm=" +
                                       (sha256 ? "SHA-256" : "MD5") + ", qop=" + qop + ", nc=" + nc_text + ", cnonce=\"" + ue.cnonce + "\", response=\"" + response + "\", opaque=\"" + opaque + "\"";
    return request;
}

static std::string registerBody(const std::vector<std::string> &ids)
{
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\">";
    for (const auto &id : ids) x += "<serviceID>" + id + "</serviceID>";
    return x + "</mbmsSecurityRegister>";
}

static std::string deregisterBody(const std::vector<std::string> &ids)
{
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityDeregister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityDeregistration\">";
    for (const auto &id : ids) x += "<serviceID>" + id + "</serviceID>";
    return x + "</mbmsSecurityDeregister>";
}

static std::string mskBody(const std::vector<keyxml::MskReference> &refs)
{
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsMSKRequest xmlns=\"urn:3GPP:metadata:2005:MBMS:mskRequest\">";
    for (const auto &r : refs) {
        x += "<MSK><keyDomainID>" + crypto::base64Encode(r.domain.bytes()) + "</keyDomainID><MSKID>" + crypto::base64Encode(r.id.bytes()) + "</MSKID></MSK>";
    }
    return x + "</mbmsMSKRequest>";
}

int main()
{
    const auto t0 = Clock::time_point(seconds(1'800'000'000));

    /* The Digest formula of this test, against the example of RFC 2617 section 3.5. */
    check(digestResponse(false, "Mufasa", "testrealm@host.com", "Circle Of Life", "GET", "/dir/index.html", "dcd98b7102dd2f0e8b11d0f600bfb0c093", "00000001", "0a4f113b", "auth", "") ==
          "6629fae49393a05397450978507c4ef1", "the Digest formula of the test gives the response of the RFC 2617 example");

    MbssfConfig config;
    config.nafFqdn = "bmsc.example.org";
    StubCredentials credentials;
    Ue ue;
    credentials.known[ue.btid] = UeCredentials{ue.mrk, ue.muk, "impi-0001@ims.example.org"};
    LocalAuthorizer authorizer;
    authorizer.allow("impi-0001@ims.example.org", "urn:3gpp:mbms:example:service:1");
    authorizer.allow("impi-0001@ims.example.org", "urn:3gpp:mbms:example:service:2");
    RecordingDistributor distributor;
    Mbssf mbssf(config, credentials, authorizer, distributor);

    const auto domain = KeyDomainId::fromPlmn("001", "01").value();
    mbssf.protectSession("session-1", domain, KeyPolicy{}, t0);
    mbssf.protectSession("session-2", domain, KeyPolicy{}, t0);
    ProtectedService s1;
    s1.serviceId = "urn:3gpp:mbms:example:service:1";
    s1.sessionId = "session-1";
    s1.streaming = true;
    s1.srtp = SrtpSession{0, 0x11223344, 0};
    ProtectedService s2;
    s2.serviceId = "urn:3gpp:mbms:example:service:2";
    s2.sessionId = "session-2";
    ProtectedService s3;
    s3.serviceId = "urn:3gpp:mbms:example:service:3";    /* a service that the user is not allowed to */
    s3.sessionId = "session-2";
    check(mbssf.addService(s1) && mbssf.addService(s2) && mbssf.addService(s3), "three user services are protected");
    check(!mbssf.addService(s1), "a service identifier is used once");
    ProtectedService nokeys;
    nokeys.serviceId = "urn:3gpp:mbms:example:service:4";
    nokeys.sessionId = "session-none";
    check(!mbssf.addService(nokeys), "a service needs the keys of a session");

    /* No credentials: the challenge that has the UE bootstrap, with the realm of TS 24.109. */
    HttpRequest reg = post("register", keyxml::kRegisterType, registerBody({s1.serviceId, s2.serviceId, s3.serviceId, "urn:3gpp:mbms:example:service:unknown"}));
    HttpResult r = mbssf.handle(reg, t0);
    check(r.response.status == 401, "a request without credentials is answered 401");
    check(r.response.header("WWW-Authenticate").find("realm=\"3GPP-bootstrapping@bmsc.example.org\"") != std::string::npos, "the realm is 3GPP-bootstrapping@ and the FQDN of the NAF");
    check(r.response.header("Server") == "MBSSF", "the Server field is MBSSF");
    int challenges = 0;
    for (const auto &h : r.response.headers) if (h.first == "WWW-Authenticate") challenges++;
    check(challenges == 2, "one challenge for each algorithm offered, SHA-256 and MD5");
    check(r.deliveries.empty(), "and nothing is delivered");

    /* The registration. */
    HttpResponse challenge = r.response;
    r = mbssf.handle(authorized(reg, ue, challenge), t0 + seconds(1));
    check(r.response.status == 200, "the registration of an authenticated UE is answered 200");
    check(r.response.header("Content-Type") == keyxml::kRegisterResponseType, "with the registration response type");
    check(r.response.header("ETag").size() > 4 && r.response.header("ETag").front() == '"', "a strong entity tag (no W/ prefix)");
    check(!r.response.header("Last-Modified").empty() && r.response.header("Last-Modified").find("GMT") != std::string::npos, "and a Last-Modified time");
    const auto statuses = keyxml::parseRegistrationResponse(r.response.body);
    check(statuses && statuses->size() == 4, "one status for each service of the request");
    if (statuses && statuses->size() == 4) {
        check((*statuses)[0].first == s1.serviceId && (*statuses)[0].second == "200 OK", "the first service is registered");
        check((*statuses)[1].second == "200 OK", "the second service is registered");
        check((*statuses)[2].second == "403 Forbidden", "a service that the user may not register to is refused");
        check((*statuses)[3].second == "403 Forbidden", "and so is one that is not known");
    }
    {
        /* The Authentication-Info of the response proves that the NAF knows the password (RFC 7616 clause 3.5). */
        const std::string info = r.response.header("Authentication-Info");
        const std::string rspauth = field(info, "rspauth");
        const std::string ha1 = hashHex(true, ue.btid + ":" + field(challenge.header("WWW-Authenticate"), "realm") + ":" + ue.password());
        const std::string nonce = field(challenge.header("WWW-Authenticate"), "nonce");
        const std::string expected = hashHex(true, ha1 + ":" + nonce + ":00000001:" + ue.cnonce + ":auth:" + hashHex(true, ":" + reg.target));
        check(!rspauth.empty() && rspauth == expected, "the Authentication-Info carries the rspauth of the NAF");
    }
    check(mbssf.registrationCount() == 1 && mbssf.registeredServices("impi-0001@ims.example.org").size() == 2, "the UE is registered to the two services it may, under its user identity");
    check(r.deliveries.size() == 2, "an MSK delivery for each service that succeeded");
    for (const Delivery &d : r.deliveries) {
        check(d.reason == Delivery::Reason::Registration, "triggered by the registration");
        check(d.peerAddress == "192.0.2.10" && d.muk == ue.muk, "to the address of the UE, under its MUK");
        check(d.message.idInitiator == "bmsc.example.org" && d.message.idResponder == ue.btid, "IDi is the FQDN of the NAF and IDr the B-TID");
        check(d.message.domain.bytes() == domain.bytes() && d.message.msk.size() == 16 && d.message.rand.size() == 16, "the Key Domain ID, the MSK and the MIKEY-RAND of the session");
    }
    if (r.deliveries.size() == 2) {
        const Delivery *streaming = r.deliveries[0].message.streaming ? &r.deliveries[0] : &r.deliveries[1];
        const Delivery *download = r.deliveries[0].message.streaming ? &r.deliveries[1] : &r.deliveries[0];
        check(streaming->message.streaming && streaming->message.streaming->ssrc == 0x11223344 && streaming->message.policy, "a streaming service gets its crypto session and an SP payload");
        check(!download->message.streaming && !download->message.policy, "a download service gets neither");
        check(r.deliveries[0].message.mskId.keyNumber == 1, "the MSK that is delivered is the current one, with its own Key Number");
    }

    /* The same request again, as a replay: the nonce count does not go up. */
    {
        HttpResponse again = mbssf.handle(reg, t0 + seconds(2)).response;
        const HttpRequest first = authorized(reg, ue, again);
        HttpResult ok = mbssf.handle(first, t0 + seconds(3));
        check(ok.response.status == 200, "a fresh challenge and its answer are accepted");
        HttpResult replay = mbssf.handle(first, t0 + seconds(4));
        check(replay.response.status == 401, "the same credentials again are a replay and are refused");
        HttpResult bad_nc = mbssf.handle(authorized(reg, ue, again, "auth", true, "00000001"), t0 + seconds(5));
        check(bad_nc.response.status == 401, "so is a nonce count that does not go up");
    }

    /* A wrong password, an unknown user, a realm of another NAF, a wrong uri. */
    {
        Ue wrong = ue;
        wrong.mrk = Bytes(32, 0x77);
        HttpResponse c = mbssf.handle(reg, t0 + seconds(6)).response;
        check(mbssf.handle(authorized(reg, wrong, c), t0 + seconds(7)).response.status == 401, "a wrong key is answered 401 with the challenge");
        Ue stranger = ue;
        stranger.btid = "btid-9999@bsf.example.org";
        c = mbssf.handle(reg, t0 + seconds(8)).response;
        HttpResult u = mbssf.handle(authorized(reg, stranger, c), t0 + seconds(9));
        check(u.response.status == 401 && !u.response.header("WWW-Authenticate").empty(), "a B-TID that the BSF does not know is answered 401, which has the UE bootstrap again");
        c = mbssf.handle(reg, t0 + seconds(10)).response;
        HttpRequest other = authorized(reg, ue, c);
        other.headers["authorization"] = other.headers["authorization"].replace(other.headers["authorization"].find("bmsc.example.org"), 16, "other.example.org");
        check(mbssf.handle(other, t0 + seconds(11)).response.status == 401, "a realm of another NAF is refused");
        c = mbssf.handle(reg, t0 + seconds(12)).response;
        HttpRequest uri = authorized(reg, ue, c);
        uri.target += "&x=1";
        check(mbssf.handle(uri, t0 + seconds(13)).response.status == 401, "a uri that is not the request target is refused");
    }

    /* A nonce that has expired is stale. */
    {
        HttpResponse c = mbssf.handle(reg, t0 + seconds(20)).response;
        HttpResult late = mbssf.handle(authorized(reg, ue, c), t0 + seconds(20) + seconds(400));
        check(late.response.status == 401 && late.response.header("WWW-Authenticate").find("stale=true") != std::string::npos, "a nonce older than its lifetime is stale: 401 with stale=true");
    }

    /* MD5, and auth-int over the body. */
    {
        HttpResponse c = mbssf.handle(reg, t0 + seconds(30)).response;
        check(mbssf.handle(authorized(reg, ue, c, "auth", false), t0 + seconds(31)).response.status == 200, "the MD5 challenge is answered as well");
        c = mbssf.handle(reg, t0 + seconds(32)).response;
        HttpResult ai = mbssf.handle(authorized(reg, ue, c, "auth-int", true), t0 + seconds(33));
        check(ai.response.status == 200, "and qop auth-int, which covers the body");
        c = mbssf.handle(reg, t0 + seconds(34)).response;
        HttpRequest tampered = authorized(reg, ue, c, "auth-int", true);
        tampered.body += " ";
        check(mbssf.handle(tampered, t0 + seconds(35)).response.status == 401, "a body that was changed after the digest was made is refused");
    }

    /* The MSK request: the current MSK, a key number, one the UE has no service for, one that is not known. */
    {
        const Msk msk1 = mbssf.currentMsk("session-1").value();
        const Msk msk2 = mbssf.currentMsk("session-2").value();
        const keyxml::MskReference current1{domain, MskId{msk1.id.keyGroup, 0}};
        const keyxml::MskReference unknown_group{domain, MskId{static_cast<std::uint16_t>(msk1.id.keyGroup ^ 0x4000), 1}};
        const keyxml::MskReference wrong_domain{KeyDomainId::fromPlmn("262", "01").value(), MskId{msk1.id.keyGroup, 0}};
        const keyxml::MskReference old_number{domain, MskId{msk2.id.keyGroup, 7}};
        HttpRequest req = post("msk-request", keyxml::kMskRequestType, mskBody({current1, unknown_group, wrong_domain, old_number}));
        HttpResponse c = mbssf.handle(req, t0 + seconds(40)).response;
        HttpResult m = mbssf.handle(authorized(req, ue, c), t0 + seconds(41));
        check(m.response.status == 200 && m.response.header("Content-Type") == keyxml::kMskResponseType, "an MSK request is answered 200 with the MSK response type");
        const auto answers = keyxml::parseMskResponse(m.response.body);
        check(answers && answers->size() == 4, "one status for each Key Domain ID and MSK ID pair");
        if (answers && answers->size() == 4) {
            check((*answers)[0].second == "200 OK" && (*answers)[0].first.id.keyGroup == msk1.id.keyGroup, "the current MSK of a service the UE is registered to");
            check((*answers)[1].second == "403 Forbidden", "a Key Group that no service uses is refused");
            check((*answers)[2].second == "403 Forbidden", "and so is a Key Domain ID that is not that of the key");
            check((*answers)[3].second == "404 Not Found", "a Key Number that is not kept is not found");
        }
        check(m.deliveries.size() == 1 && m.deliveries[0].reason == Delivery::Reason::MskRequest, "one MSK delivery follows, for the pair that succeeded");
        if (m.deliveries.size() == 1) {
            check(m.deliveries[0].message.mskId.keyNumber == msk1.id.keyNumber && m.deliveries[0].message.msk == msk1.key, "it is the current MSK under its own Key Number");
            check(m.deliveries[0].message.policy.has_value(), "with the SP payload of a streaming service, since the UE asked");
        }

        /* A UE that is not registered to the service is refused. */
        Ue other;
        other.btid = "btid-0002@bsf.example.org";
        credentials.known[other.btid] = UeCredentials{ue.mrk, Bytes(32, 0x11), "impi-0002@ims.example.org"};
        HttpResponse oc = mbssf.handle(req, t0 + seconds(42)).response;
        HttpResult denied = mbssf.handle(authorized(req, other, oc), t0 + seconds(43));
        const auto denied_answers = keyxml::parseMskResponse(denied.response.body);
        check(denied.response.status == 200 && denied_answers && denied_answers->size() == 4 && (*denied_answers)[0].second == "403 Forbidden",
              "a UE that has not registered is refused the MSK of the service");
        check(denied.deliveries.empty(), "and nothing is delivered to it");

        /* A new MSK: the UEs that are registered receive it, the number goes up, and the previous number can still be asked for. */
        const auto updates = mbssf.rotateMsk("session-1", t0 + seconds(50));
        check(updates.size() == 1 && updates[0].reason == Delivery::Reason::Update && updates[0].message.mskId.keyNumber == msk1.id.keyNumber + 1,
              "a new MSK is delivered to the UE that is registered to the service");
        check(updates.size() == 1 && !updates[0].message.policy.has_value(), "without the SP payload, which is optional then");
        const auto mtk_update = mbssf.rotateMtk("session-1", t0 + seconds(51));
        check(mtk_update.empty(), "a new MTK alone is not delivered by MIKEY to the UE (it travels with the traffic)");
        const keyxml::MskReference previous{domain, msk1.id};
        HttpRequest old_req = post("msk-request", keyxml::kMskRequestType, mskBody({previous}));
        HttpResponse oc2 = mbssf.handle(old_req, t0 + seconds(52)).response;
        HttpResult old_m = mbssf.handle(authorized(old_req, ue, oc2), t0 + seconds(53));
        const auto old_answers = keyxml::parseMskResponse(old_m.response.body);
        check(old_answers && old_answers->size() == 1 && (*old_answers)[0].second == "200 OK" && old_m.deliveries.size() == 1 && old_m.deliveries[0].message.msk == msk1.key,
              "the previous MSK can still be asked for by its Key Number");
    }

    /* The conditional request: the entity tag of a response offered in If-None-Match. */
    {
        HttpRequest req = post("register", keyxml::kRegisterType, registerBody({s1.serviceId}));
        HttpResponse c = mbssf.handle(req, t0 + seconds(60)).response;
        HttpResult first = mbssf.handle(authorized(req, ue, c), t0 + seconds(61));
        const std::string etag = first.response.header("ETag");
        check(first.response.status == 200 && !etag.empty(), "a registration answered 200 with an entity tag");
        HttpResponse c2 = mbssf.handle(req, t0 + seconds(62)).response;
        HttpRequest conditional = req;
        conditional.headers["if-none-match"] = "\"nothing\", " + etag;
        HttpResult precondition = mbssf.handle(authorized(conditional, ue, c2), t0 + seconds(63));
        check(precondition.response.status == 412 && precondition.deliveries.empty() && precondition.response.body.empty(),
              "a request whose If-None-Match lists the entity tag of the response is not carried out: 412");
        HttpResponse c3 = mbssf.handle(req, t0 + seconds(64)).response;
        HttpRequest other_tag = req;
        other_tag.headers["if-none-match"] = "\"nothing\"";
        other_tag.headers["if-modified-since"] = "Wed, 01 Jan 2020 00:00:00 GMT";
        check(mbssf.handle(authorized(other_tag, ue, c3), t0 + seconds(65)).response.status == 200, "another entity tag does not matter, and If-Modified-Since is for GET and HEAD");
    }

    /* The deregistration: the UE is no longer registered to the service, and the MSK that no other service of it uses is made invalid. */
    {
        HttpRequest req = post("deregister", keyxml::kDeregisterType, deregisterBody({s1.serviceId, "urn:3gpp:mbms:example:service:unknown"}));
        HttpResponse c = mbssf.handle(req, t0 + seconds(70)).response;
        HttpResult d = mbssf.handle(authorized(req, ue, c), t0 + seconds(71));
        check(d.response.status == 200 && d.response.header("Content-Type") == keyxml::kRegisterResponseType, "the deregistration is answered 200 with the registration response type");
        const auto answers = keyxml::parseRegistrationResponse(d.response.body);
        check(answers && answers->size() == 2 && (*answers)[0].second == "200 OK" && (*answers)[1].second == "403 Forbidden", "a status for each service");
        check(mbssf.registeredServices("impi-0001@ims.example.org").size() == 1, "one service is left");
        check(d.deliveries.size() == 1 && d.deliveries[0].reason == Delivery::Reason::Invalidation && d.deliveries[0].message.seqLower > d.deliveries[0].message.seqUpper,
              "the MSK that the other service does not use is delivered with SEQl above SEQu");
        HttpRequest req2 = post("deregister", keyxml::kDeregisterType, deregisterBody({s2.serviceId}));
        HttpResponse c2 = mbssf.handle(req2, t0 + seconds(72)).response;
        HttpResult d2 = mbssf.handle(authorized(req2, ue, c2), t0 + seconds(73));
        check(d2.response.status == 200 && mbssf.registrationCount() == 0, "the UE that left its last service has no registration");
    }

    /* The errors of table G.2.4-1. */
    {
        HttpRequest req = post("register", keyxml::kRegisterType, registerBody({s1.serviceId}));
        HttpRequest wrong_path = req;
        wrong_path.target = "/other?requesttype=register";
        check(mbssf.handle(wrong_path, t0 + seconds(80)).response.status == 404, "another resource is not found: 404");
        HttpRequest get = req;
        get.method = "GET";
        HttpResult g = mbssf.handle(get, t0 + seconds(81));
        check(g.response.status == 405 && g.response.header("Allow") == "POST", "GET is not allowed: 405 with the Allow field");
        HttpRequest old = req;
        old.version = "HTTP/1.0";
        check(mbssf.handle(old, t0 + seconds(82)).response.status == 505, "HTTP/1.0 is not supported: 505");
        HttpRequest no_type = req;
        no_type.target = "/keymanagement";
        check(mbssf.handle(no_type, t0 + seconds(83)).response.status == 400, "no requesttype: 400");
        HttpRequest bad_type = req;
        bad_type.target = "/keymanagement?requesttype=deletekeys";
        check(mbssf.handle(bad_type, t0 + seconds(84)).response.status == 501, "a request type that is not known: 501");

        HttpRequest spaced = req;
        spaced.target = "/keymanagement?requesttype= register";
        HttpResponse c = mbssf.handle(spaced, t0 + seconds(85)).response;
        check(mbssf.handle(authorized(spaced, ue, c), t0 + seconds(86)).response.status == 200, "the request type may have the space that the examples of Annex G have after the equals sign");

        /* The client wrote the space percent-encoded, and the transport decoded it: the same target. */
        c = mbssf.handle(spaced, t0 + seconds(85) + seconds(1)).response;
        HttpRequest encoded = spaced;
        encoded.target = "/keymanagement?requesttype=%20register";
        HttpRequest decoded = authorized(encoded, ue, c);
        decoded.target = spaced.target;
        check(mbssf.handle(decoded, t0 + seconds(85) + seconds(2)).response.status == 200, "a uri written with a percent-encoded space is the request target that the transport decoded");

        c = mbssf.handle(req, t0 + seconds(87)).response;
        HttpRequest wrong_content = req;
        wrong_content.headers["content-type"] = "application/xml";
        check(mbssf.handle(authorized(wrong_content, ue, c), t0 + seconds(88)).response.status == 400, "a content type that is not the one of the request: 400");
        c = mbssf.handle(req, t0 + seconds(89)).response;
        HttpRequest malformed = req;
        malformed.body = "<mbmsSecurityRegister";
        check(mbssf.handle(authorized(malformed, ue, c), t0 + seconds(90)).response.status == 400, "XML that is not well formed: 400");
        c = mbssf.handle(req, t0 + seconds(91)).response;
        HttpRequest wrong_root = req;
        wrong_root.body = deregisterBody({s1.serviceId});
        check(mbssf.handle(authorized(wrong_root, ue, c), t0 + seconds(92)).response.status == 400, "the payload of another request: 400");
        c = mbssf.handle(req, t0 + seconds(93)).response;
        HttpRequest entity = req;
        entity.body = "<?xml version=\"1.0\"?><!DOCTYPE x [<!ENTITY e SYSTEM \"file:///etc/passwd\">]><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>&e;</serviceID></mbmsSecurityRegister>";
        check(mbssf.handle(authorized(entity, ue, c), t0 + seconds(94)).response.status == 400, "a document type declaration, with an external entity, is refused: 400");

        credentials.unavailable = true;
        c = mbssf.handle(req, t0 + seconds(95)).response;
        check(mbssf.handle(authorized(req, ue, c), t0 + seconds(96)).response.status == 504, "the BSF cannot be reached: 504");
        credentials.unavailable = false;

        credentials.forbidden = true;
        c = mbssf.handle(req, t0 + seconds(95) + milliseconds(500)).response;
        check(mbssf.handle(authorized(req, ue, c), t0 + seconds(96) + milliseconds(500)).response.status == 403, "the key may not be used (2G GBA, not permitted): 403");
        credentials.forbidden = false;

        mbssf.setUnavailable(seconds(30));
        HttpResult busy = mbssf.handle(req, t0 + seconds(97));
        check(busy.response.status == 503 && busy.response.header("Retry-After") == "30", "temporarily unavailable: 503 with Retry-After");
        mbssf.setUnavailable(std::nullopt);
    }

    /* The payloads on their own. */
    {
        std::string why;
        check(!parseXml("<a><!DOCTYPE b></a>", &why), "a declaration inside an element is refused");
        check(!parseXml("<?xml version=\"1.0\"?><!DOCTYPE a [<!ENTITY x \"y\">]><a>&x;</a>", &why), "an entity declaration is refused");
        const auto x = parseXml("<a xmlns=\"urn:x\" xmlns:p=\"urn:y\"><b>1 &lt; 2 &#x41;</b><p:c/><![CDATA[<z>]]></a>");
        check(x && x->ns == "urn:x" && x->children.size() == 2 && x->children[0].text == "1 < 2 A" && x->children[1].ns == "urn:y" && x->text == "<z>", "namespaces, entities, character references and CDATA");
        check(!parseXml("<a><b></a></b>") && !parseXml("<a>&unknown;</a>") && !parseXml("<a/><b/>") && !parseXml(""), "elements that do not match, unknown entities, two roots and nothing are refused");
        std::string deep;
        for (int i = 0; i < 40; i++) deep += "<a>";
        for (int i = 0; i < 40; i++) deep += "</a>";
        check(!parseXml(deep), "elements nested too deep are refused");
        check(!keyxml::parseMskRequest("<mbmsMSKRequest xmlns=\"urn:3GPP:metadata:2005:MBMS:mskRequest\"><MSK><keyDomainID>AAAA</keyDomainID><MSKID>AAAAAA==</MSKID></MSK></mbmsMSKRequest>"),
              "an MSK ID with a Key Group of zero is refused");
        check(!keyxml::parseMskRequest("<mbmsMSKRequest xmlns=\"urn:3GPP:metadata:2005:MBMS:mskRequest\"><MSK><keyDomainID>AAA=</keyDomainID><MSKID>aMkAAA==</MSKID></MSK></mbmsMSKRequest>"),
              "a Key Domain ID that is not three octets is refused");
        const auto example = keyxml::parseMskRequest("<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsMSKRequest xmlns=\"urn:3GPP:metadata:2005:MBMS:mskRequest\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
                                                      "xsi:schemaLocation=\"urn:3GPP:metadata:2005:MBMS:mskRequest TS26346_ServiceProtectionMSKRequest.xsd\"><MSK><keyDomainID>uHCd</keyDomainID><MSKID>aMkAAA==</MSKID></MSK></mbmsMSKRequest>");
        check(example && example->size() == 1 && (*example)[0].id.keyGroup == 0x68c9 && (*example)[0].id.keyNumber == 0 && crypto::toHex((*example)[0].domain.bytes()) == "b8709d",
              "the example of TS 26.346 clause 11.6.2 is read: Key Group 0x68c9, Key Number zero");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
