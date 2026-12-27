/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Client Credentials Assertion at the Nmbsf APIs, test of the daemon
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

/* Case b5cae9f9a40d (the errors of TS 29.500 table 5.2.7.2-1 that a producer shall be able to generate), the daemon: starts the real open5gs-mbsfd (its path is the first argument)
 * and sends requests to its Nmbsf APIs over HTTP/2 with the headers 3gpp-Sbi-Client-Credentials and 3gpp-Sbi-Source-NF-Client-Credentials. The rules of the verification are tested on
 * their own in test_b5cae9f9a40d_client_credentials_assertion.cc; what this test proves is that the daemon applies them to the requests that its server receives, answers with the
 * 403 and the cause of the clause, leaves alone what carries no assertion, a notification and what is not an API of a service, and does not start with trust anchors that it cannot read.
 *
 * TS 29.500 V19.7.1 clause 6.7.5.2: “If the verification of the 3gpp-Sbi-Client-Credentials fails at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "CCA_VERIFICATION_FAILURE".”
 *
 * TS 29.500 V19.7.1 clause 6.7.5.2: “If the verification of the 3gpp-Sbi-Source-NF-Client-Credentials fails at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "SOURCE_NF_CCA_VERIFICATION_FAILURE".”
 *
 * TS 29.500 V19.7.1 clause 6.7.5.2: “If the subject claim (i.e., the NF Instance Id of the NF Service Consumer) in the access token does not match the subject claim in the 3gpp-Sbi-Client-Credentials at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "TOKEN_CCA_MISMATCH".”
 *
 * TS 29.500 V19.7.1 clause 6.7.5.2: “If the sourceNfInstanceId claim (i.e., the NF Instance Id of the Source NF Instance) in the access token does not match the subject claim in the 3gpp-Sbi-Source-NF-Client-Credentials at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "TOKEN_SOURCE_NF_CCA_MISMATCH ".”
 *
 * The notify operations carry no access token, TS 29.500 V19.7.1 clause 6.7.3: “For the notify operation of subscribe/notify semantics service operations, in this release of this specification OAuth 2.0 access token is not used.”
 *
 * The header is used by a consumer towards the NF service producer, which a receiver of a notification is not, TS 29.500 V19.7.1 Table 5.2.3.2.1-1: “This header may be used by an NF Service Consumer to send Client Credentials Assertion to the NRF or to the NF Service Producer.” */

#include "CcaTestSupport.hh"
#include "DaemonTestSupport.hh"

static std::string pemOf(X509 *x)
{
    BIO *bio = BIO_new(BIO_s_mem());
    PEM_write_bio_X509(bio, x);
    char *data = nullptr;
    const long len = BIO_get_mem_data(bio, &data);
    std::string pem(data, static_cast<size_t>(len));
    BIO_free(bio);
    return pem;
}

static std::string publicPemOf(EVP_PKEY *key)
{
    BIO *bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PUBKEY(bio, key);
    char *data = nullptr;
    const long len = BIO_get_mem_data(bio, &data);
    std::string pem(data, static_cast<size_t>(len));
    BIO_free(bio);
    return pem;
}

static const char *const ISSUER = "11111111-2222-4333-8444-555555555555";

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    const std::string daemon_path(argv[1]);
    char dir[] = "/tmp/mbsf-cca-XXXXXX";
    if (!mkdtemp(dir)) { std::printf("mkdtemp failed\n"); return 2; }
    g_dir = dir;
    mkdir((g_dir + "/docroot").c_str(), 0700);
    curl_global_init(CURL_GLOBAL_ALL);

    Pki pki;
    const std::string anchors = writeFile("anchors.pem", pemOf(pki.ca));
    const std::string good = sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, "\"MBSF\"", 300, pki));
    const std::string source = sign(pki.leaf_key.key, x5cHeader(pki.source_leaf), claims(SOURCE_NF, "\"MBSF\"", 300, pki));
    const std::string other = sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, "\"SMF\"", 300, pki));
    const auto cca_header = [](const std::string &v) { return "3gpp-Sbi-Client-Credentials: " + v; };
    const auto source_header = [](const std::string &v) { return "3gpp-Sbi-Source-NF-Client-Credentials: " + v; };

    /* The trust anchors of the assertions are the file of mbsf.clientCredentialsTrustAnchors. */
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, "  clientCredentialsTrustAnchors: " + anchors + "\n"), port, 20);
        check(up, "clientCredentialsTrustAnchors with a PEM file of certificates: the daemon starts");
        if (up) {
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {})), "no assertion: the request reaches the API handler");
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {cca_header(good)})), "an assertion that verifies, Nmbsf_MBSUserService: the request reaches the API handler");
            check(reachedTheHandler(send(port, "GET", INGEST_PATH, {cca_header(good)})), "an assertion that verifies, Nmbsf_MBSUserDataIngestSession: the request reaches the API handler");
            std::string tampered(good);
            tampered[good.find('.') + 5] = tampered[good.find('.') + 5] == 'A' ? 'B' : 'A';
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {cca_header(tampered)}), "CCA_VERIFICATION_FAILURE"), "an assertion with a changed payload: 403 and the cause CCA_VERIFICATION_FAILURE, Nmbsf_MBSUserService");
            check(forbiddenWith(send(port, "GET", INGEST_PATH, {cca_header("garbage")}), "CCA_VERIFICATION_FAILURE"), "an assertion that is no JWS: 403 and the cause CCA_VERIFICATION_FAILURE, Nmbsf_MBSUserDataIngestSession");
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {cca_header(other)}), "CCA_VERIFICATION_FAILURE"), "an assertion for the audience SMF: 403 and the cause CCA_VERIFICATION_FAILURE");
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {cca_header(good), source_header(source)})), "an assertion and a source NF assertion that verify: the request reaches the API handler");
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {cca_header(good), source_header("garbage")}), "SOURCE_NF_CCA_VERIFICATION_FAILURE"),
                  "a source NF assertion that does not verify: 403 and the cause SOURCE_NF_CCA_VERIFICATION_FAILURE");
            check(reachedTheHandler(send(port, "POST", NOTIFY_PATH, {cca_header("garbage")})), "a notification with an assertion that does not verify is left to its handler, no API of a service");
        }
        d.stop();
    }

    /* The access token and the assertion of one consumer agree, or the request is refused. */
    {
        const std::string pub = writeFile("nrf-pub.pem", publicPemOf(pki.ca_key.key));
        const unsigned port = freePort();
        Daemon d;
        const std::string mbsf = "  clientCredentialsTrustAnchors: " + anchors + "\n  oauth2:\n    require_token: true\n    issuer: " + std::string(ISSUER) + "\n    issuer_public_key: " + pub + "\n";
        const bool up = start(d, daemon_path, configuration(port, mbsf), port, 20);
        check(up, "an access token required and trust anchors: the daemon starts");
        if (up) {
            const long now = static_cast<long>(pki.now);
            const auto token = [&](const std::string &sub, const std::string &source_nf) {
                std::string payload = "{\"iss\":\"" + std::string(ISSUER) + "\",\"sub\":\"" + sub + "\",\"aud\":\"MBSF\",\"scope\":\"nmbsf-mbs-us\",\"iat\":" + std::to_string(now) +
                                      ",\"exp\":" + std::to_string(now + 300);
                if (!source_nf.empty()) payload += ",\"sourceNfInstanceId\":\"" + source_nf + "\"";
                payload += "}";
                return "Authorization: Bearer " + sign(pki.ca_key.key, "{\"alg\":\"ES256\",\"typ\":\"JWT\",\"kid\":\"nrf-key-1\"}", payload);
            };
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {token(CONSUMER, ""), cca_header(good)})), "an access token and an assertion of the same subject: the request reaches the API handler");
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {token(OTHER_NF, ""), cca_header(good)}), "TOKEN_CCA_MISMATCH"), "an access token of another subject than the assertion: 403 and the cause TOKEN_CCA_MISMATCH");
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {token(CONSUMER, SOURCE_NF), cca_header(good), source_header(source)})),
                  "a sourceNfInstanceId of the access token that is the subject of the source NF assertion: the request reaches the API handler");
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {token(CONSUMER, OTHER_NF), cca_header(good), source_header(source)}), "TOKEN_SOURCE_NF_CCA_MISMATCH"),
                  "a sourceNfInstanceId of the access token that is not the subject of the source NF assertion: 403 and the cause TOKEN_SOURCE_NF_CCA_MISMATCH");
            const Reply no_token = send(port, "GET", USER_SERVICE_PATH, {cca_header(good)});
            check(!no_token.failed && no_token.status == 401, "an assertion without an access token where one is required: the 401 of the access token comes first");
        }
        d.stop();
    }

    /* Without trust anchors nothing verifies. */
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, ""), port, 20);
        check(up, "no trust anchors: the daemon starts");
        if (up) {
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {})), "no trust anchors, no assertion: the request reaches the API handler");
            check(forbiddenWith(send(port, "GET", USER_SERVICE_PATH, {cca_header(good)}), "CCA_VERIFICATION_FAILURE"), "no trust anchors, an assertion: 403 and the cause CCA_VERIFICATION_FAILURE, as it cannot be verified");
        }
        d.stop();
    }

    /* A file that holds no certificate is refused at start. */
    {
        const unsigned port = freePort();
        Daemon d;
        const std::string empty = writeFile("empty.pem", "not a certificate\n");
        const bool up = start(d, daemon_path, configuration(port, "  clientCredentialsTrustAnchors: " + empty + "\n"), port, 10);
        check(!up, "a trust anchors file that holds no certificate: the daemon does not start");
        d.stop();
        check(contains(d.log(), "clientCredentialsTrustAnchors"), "the log names the setting that cannot be used");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
