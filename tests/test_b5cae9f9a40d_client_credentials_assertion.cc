/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Client Credentials Assertion of a request to the Nmbsf APIs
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

/* Case b5cae9f9a40d (the errors of TS 29.500 table 5.2.7.2-1 that a producer shall be able to generate), the four causes of the Client Credentials Assertion (CCA):
 * CCA_VERIFICATION_FAILURE, SOURCE_NF_CCA_VERIFICATION_FAILURE, TOKEN_CCA_MISMATCH and TOKEN_SOURCE_NF_CCA_MISMATCH. The rules are those of ClientCredentialsRules.hh, tested on
 * assertions that this test signs with a key and a certificate chain that it makes for the purpose.
 *
 * TS 29.500 V19.7.1 clause 6.7.5.1: “The verification of the client credentials assertion shall be performed by the receiving entity as specified in clause 13.3.8.3 of TS 33.501 [17].”
 *
 * The verification, TS 33.501 V19.7.0 clause 13.3.8.3:
 *
 * - TS 33.501 V19.7.0 clause 13.3.8.3: “It validates the signature of the JWS as described in RFC 7515 [45].”
 *
 * - TS 33.501 V19.7.0 clause 13.3.8.3: “If the receiving node is the NF Service Producer, the NF Service Producer validates the expiration time and it may validate the timestamp.”
 *
 * - TS 33.501 V19.7.0 clause 13.3.8.3: “It checks that the audience claim in the the CCA matches its own type.”
 *
 * - TS 33.501 V19.7.0 clause 13.3.8.3: “It verifies that the NF instance ID of the NFc in the CCA matches the NF instance ID in the public key certificate used for signing the CCA.”
 *
 * The NF instance ID in the certificate, TS 33.310 V19.5.0 clause 6.1.3: “subjectAltName shall (in TLS client and server certificates, and also in X.509 PKIX certificates used for signing validation of OAuth 2.0 JWT access tokens and/or CCA tokens) contain a URI-ID with the URI for the NF Instance ID as an URN; this URI-ID shall contain the nfInstanceID of the Network Function instance using the format of the NFInstanceId as described in clause 5.3.2 of TS 29.571 [57].”
 *
 * The algorithm of the signature, TS 33.210 V19.3.0 clause 6.3.3.1: “The "alg" header parameter value ES256 (ECDSA using P-256 and SHA-256) shall be supported.”
 *
 * The answers, TS 29.500 V19.7.1 clause 6.7.5.2:
 *
 * - TS 29.500 V19.7.1 clause 6.7.5.2: “If the verification of the 3gpp-Sbi-Client-Credentials fails at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "CCA_VERIFICATION_FAILURE".”
 *
 * - TS 29.500 V19.7.1 clause 6.7.5.2: “If the verification of the 3gpp-Sbi-Source-NF-Client-Credentials fails at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "SOURCE_NF_CCA_VERIFICATION_FAILURE".”
 *
 * - TS 29.500 V19.7.1 clause 6.7.5.2: “If the subject claim (i.e., the NF Instance Id of the NF Service Consumer) in the access token does not match the subject claim in the 3gpp-Sbi-Client-Credentials at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "TOKEN_CCA_MISMATCH".”
 *
 * - TS 29.500 V19.7.1 clause 6.7.5.2: “If the sourceNfInstanceId claim (i.e., the NF Instance Id of the Source NF Instance) in the access token does not match the subject claim in the 3gpp-Sbi-Source-NF-Client-Credentials at the receiving entity (e.g. NRF or NF service producer), a "403 Forbidden" response shall be returned with the cause attribute set to "TOKEN_SOURCE_NF_CCA_MISMATCH ".”
 *
 * Where the specifications are silent, as this test fixes it: the timestamp (iat) is not validated (the clause says it may be validated), and a CCA whose certificate is named by an x5u instead of
 * being carried in the x5c is answered as one that fails to verify, as the MBSF does not fetch a URL of the requester. */

#include <openssl/bn.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <cstdio>
#include <ctime>
#include <memory>
#include <optional>
#include <string>

#include "ClientCredentialsRules.hh"
#include "CcaTestSupport.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace cca = mbsf::clientcredentials;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

static const std::string MBSF_AUD = "\"MBSF\"";

int main()
{
    Pki pki;
    const int64_t now = pki.now;
    const std::string good = sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, MBSF_AUD, 60, pki));

    /* the verification of the CCA */
    {
        std::string why;
        const auto a = cca::verify(good, pki.anchors, "MBSF", now, &why);
        check(a && a->subject == CONSUMER, "a CCA that is signed by the key of a certificate that leads to the trust anchor, names this NF type and the NF instance ID of that certificate verifies, and its subject is the consumer: " + why);
    }
    check(!cca::verify(good, nullptr, "MBSF", now), "a CCA is not verified without a trust anchor");
    {
        std::string tampered(good);
        tampered[good.find('.') + 5] = tampered[good.find('.') + 5] == 'A' ? 'B' : 'A';
        check(!cca::verify(tampered, pki.anchors, "MBSF", now), "a CCA whose payload was changed after it was signed does not verify (the signature of the JWS)");
    }
    {
        const std::string wrong_key = sign(pki.other_ca_key.key, x5cHeader(pki.leaf), claims(CONSUMER, MBSF_AUD, 60, pki));
        check(!cca::verify(wrong_key, pki.anchors, "MBSF", now), "a CCA that is signed by another key than the one of the certificate it carries does not verify (the signature of the JWS)");
    }
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, MBSF_AUD, -1, pki)), pki.anchors, "MBSF", now), "a CCA past its expiration time does not verify");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), "{\"sub\":\"" + std::string(CONSUMER) + "\",\"aud\":\"MBSF\"}"), pki.anchors, "MBSF", now), "a CCA with no expiration time does not verify");
    check(!!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, MBSF_AUD, 60, pki, false)), pki.anchors, "MBSF", now), "a CCA with no timestamp (iat) verifies, as the producer may validate it");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, "\"SMF\"", 60, pki)), pki.anchors, "MBSF", now), "a CCA for the audience of another NF type does not verify");
    check(!!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(CONSUMER, "[\"NRF\",\"MBSF\"]", 60, pki)), pki.anchors, "MBSF", now), "a CCA whose audience lists the NRF and this NF type verifies");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf), claims(OTHER_NF, MBSF_AUD, 60, pki)), pki.anchors, "MBSF", now), "a CCA whose subject is not the NF instance ID of the certificate does not verify");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.expired_leaf), claims(CONSUMER, MBSF_AUD, 60, pki)), pki.anchors, "MBSF", now), "a CCA signed with a certificate that has expired does not verify");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.other_leaf), claims(CONSUMER, MBSF_AUD, 60, pki)), pki.anchors, "MBSF", now), "a CCA signed with a certificate that does not lead to the trust anchor does not verify");
    check(!cca::verify(sign(pki.leaf_key.key, "{\"alg\":\"ES256\",\"typ\":\"JWT\",\"x5u\":\"https://consumer.example/cert.pem\"}", claims(CONSUMER, MBSF_AUD, 60, pki)), pki.anchors, "MBSF", now),
          "a CCA whose certificate is named by an x5u does not verify, the MBSF does not fetch it");
    check(!cca::verify(sign(pki.leaf_key.key, x5cHeader(pki.leaf, "none"), claims(CONSUMER, MBSF_AUD, 60, pki)), pki.anchors, "MBSF", now), "a CCA that does not name ES256 does not verify");
    check(!cca::verify("not-a-jws", pki.anchors, "MBSF", now), "a header value that is no JWS does not verify");
    check(!cca::verify(good + ".extra", pki.anchors, "MBSF", now), "a JWS with a fourth part does not verify");

    /* the answers */
    const std::optional<std::string> none;
    check(!cca::reject(none, none, none, none, pki.anchors, "MBSF", now), "a request with neither header is let through");
    check(!cca::reject(good, none, none, none, pki.anchors, "MBSF", now), "a request with a CCA that verifies and no access token is let through");
    check(!cca::reject(good, none, std::string(CONSUMER), none, pki.anchors, "MBSF", now), "a CCA that verifies and an access token of the same subject is let through");
    {
        const auto r = cca::reject(std::string("garbage"), none, none, none, pki.anchors, "MBSF", now);
        check(r && std::string(r->cause) == "CCA_VERIFICATION_FAILURE", "a CCA that does not verify is answered with the cause CCA_VERIFICATION_FAILURE");
    }
    {
        const auto r = cca::reject(good, none, std::string(OTHER_NF), none, pki.anchors, "MBSF", now);
        check(r && std::string(r->cause) == "TOKEN_CCA_MISMATCH", "a subject of the access token that is not the subject of the CCA is answered with the cause TOKEN_CCA_MISMATCH");
    }
    {
        const auto r = cca::reject(std::string("garbage"), none, std::string(OTHER_NF), none, pki.anchors, "MBSF", now);
        check(r && std::string(r->cause) == "CCA_VERIFICATION_FAILURE", "the verification of the CCA comes before the comparison with the access token");
    }
    const std::string source = sign(pki.leaf_key.key, x5cHeader(pki.source_leaf), claims(SOURCE_NF, MBSF_AUD, 60, pki));
    check(!cca::reject(good, source, std::string(CONSUMER), std::string(SOURCE_NF), pki.anchors, "MBSF", now), "a CCA and a source NF CCA that verify and agree with the access token are let through");
    check(!cca::reject(good, source, std::string(CONSUMER), none, pki.anchors, "MBSF", now), "a source NF CCA is let through when the access token has no sourceNfInstanceId claim");
    {
        const auto r = cca::reject(good, std::string("garbage"), none, none, pki.anchors, "MBSF", now);
        check(r && std::string(r->cause) == "SOURCE_NF_CCA_VERIFICATION_FAILURE", "a source NF CCA that does not verify is answered with the cause SOURCE_NF_CCA_VERIFICATION_FAILURE");
    }
    {
        const auto r = cca::reject(good, source, std::string(CONSUMER), std::string(OTHER_NF), pki.anchors, "MBSF", now);
        check(r && std::string(r->cause) == "TOKEN_SOURCE_NF_CCA_MISMATCH", "a sourceNfInstanceId of the access token that is not the subject of the source NF CCA is answered with the cause TOKEN_SOURCE_NF_CCA_MISMATCH");
    }
    {
        const auto r = cca::reject(none, source, none, std::string(SOURCE_NF), pki.anchors, "MBSF", now);
        check(!r, "a source NF CCA alone that verifies and agrees with the sourceNfInstanceId of the access token is let through");
    }
    check(std::string(cca::HEADER) == "3gpp-Sbi-Client-Credentials" && std::string(cca::SOURCE_NF_HEADER) == "3gpp-Sbi-Source-NF-Client-Credentials", "the names of the two headers are those of TS 29.500");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
