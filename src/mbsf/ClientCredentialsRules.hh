#ifndef _MBS_F_CLIENT_CREDENTIALS_RULES_HH_
#define _MBS_F_CLIENT_CREDENTIALS_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the Client Credentials Assertion of a request to the Nmbsf APIs
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <cctype>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <openssl/bn.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include "sbi/openapi/external/cJSON.h"

#include "common.hh"

MBSF_NAMESPACE_START

/** The verification of the Client Credentials Assertion (CCA) that a consumer sends in the 3gpp-Sbi-Client-Credentials header (and, for the source NF of a request made on
 * its behalf, in the 3gpp-Sbi-Source-NF-Client-Credentials header), and the answers of TS 29.500 clause 6.7.5 to a CCA that fails. Pure functions on the values given, with
 * OpenSSL for the signature and the certificate.
 *
 * The CCA is a JWS Compact Serialization with ES256, the algorithm that TS 33.210 clause 6.3.3.1 requires to be supported, and carries the certificate chain of the key that
 * signed it in x5c. The one with an x5u (a reference to a resource for the certificate) is not dereferenced: the MBSF does not fetch a URL that the requester names from inside the
 * handling of the request, so it cannot verify such an assertion and answers it as one that fails to verify.
 */
namespace clientcredentials {

/** The name of the header of the CCA of the consumer. */
inline const char *const HEADER = "3gpp-Sbi-Client-Credentials";
/** The name of the header of the CCA of the source NF. */
inline const char *const SOURCE_NF_HEADER = "3gpp-Sbi-Source-NF-Client-Credentials";

/** The causes of TS 29.500 table 5.2.7.2-1 that a CCA gives, all with the status 403. */
inline const char *const CAUSE_VERIFICATION_FAILURE = "CCA_VERIFICATION_FAILURE";
inline const char *const CAUSE_SOURCE_NF_VERIFICATION_FAILURE = "SOURCE_NF_CCA_VERIFICATION_FAILURE";
inline const char *const CAUSE_TOKEN_MISMATCH = "TOKEN_CCA_MISMATCH";
inline const char *const CAUSE_TOKEN_SOURCE_NF_MISMATCH = "TOKEN_SOURCE_NF_CCA_MISMATCH";

/** The NF instance ID that a verified CCA carries as its subject. */
struct Assertion {
    std::string subject;
};

/** The answer to a request whose CCA does not hold: the cause of the ProblemDetails and what is wrong, for the detail and the log. */
struct Rejection {
    const char *cause;
    std::string detail;
};

namespace detail {

inline int b64Value(char c, bool url)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == (url ? '-' : '+')) return 62;
    if (c == (url ? '_' : '/')) return 63;
    return -1;
}

/** The octets of a base64 text (the alphabet of RFC 4648 clause 5 for \p url, clause 4 with its padding for the x5c of RFC 7515 clause 4.1.6), or nothing on a character of another kind. */
inline std::optional<std::string> b64Decode(const std::string &text, bool url)
{
    std::string out;
    unsigned buffer = 0;
    int bits = 0;
    size_t used = 0;
    for (char c : text) {
        if (c == '=') break;
        const int v = b64Value(c, url);
        if (v < 0) return std::nullopt;
        buffer = (buffer << 6) | static_cast<unsigned>(v);
        bits += 6;
        used++;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((buffer >> bits) & 0xff));
        }
    }
    if (used % 4 == 1) return std::nullopt;
    return out;
}

struct JsonDeleter { void operator()(cJSON *j) const { cJSON_Delete(j); } };
using Json = std::unique_ptr<cJSON, JsonDeleter>;

struct X509Deleter { void operator()(X509 *x) const { X509_free(x); } };
using Cert = std::unique_ptr<X509, X509Deleter>;

inline bool equalNoCase(const std::string &a, const std::string &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

/** Whether the certificate holds a URI-ID "urn:uuid:" with the NF instance ID in its subjectAltName.
 * Basis: 3GPP TS 33.310 V19.5.0, clause 6.1.3. */
inline bool certificateNamesNfInstance(X509 *cert, const std::string &nf_instance_id)
{
    GENERAL_NAMES *names = static_cast<GENERAL_NAMES *>(X509_get_ext_d2i(cert, NID_subject_alt_name, nullptr, nullptr));
    if (!names) return false;
    bool found = false;
    for (int i = 0; i < sk_GENERAL_NAME_num(names) && !found; i++) {
        const GENERAL_NAME *name = sk_GENERAL_NAME_value(names, i);
        if (name->type != GEN_URI) continue;
        const ASN1_IA5STRING *uri = name->d.uniformResourceIdentifier;
        std::string text(reinterpret_cast<const char *>(ASN1_STRING_get0_data(uri)), static_cast<size_t>(ASN1_STRING_length(uri)));
        const std::string prefix("urn:uuid:");
        /* The example of the clause has a blank after the colon. */
        if (text.compare(0, prefix.size(), prefix) != 0) continue;
        size_t start = prefix.size();
        while (start < text.size() && text[start] == ' ') start++;
        found = equalNoCase(text.substr(start), nf_instance_id);
    }
    GENERAL_NAMES_free(names);
    return found;
}

/** Whether an ES256 signature (R and S, 32 octets each, RFC 7518 clause 3.4) over the signing input verifies with the public key of the certificate. */
inline bool signatureVerifies(X509 *cert, const std::string &signing_input, const std::string &raw)
{
    if (raw.size() != 64) return false;
    EVP_PKEY *key = X509_get0_pubkey(cert);
    if (!key || EVP_PKEY_get_base_id(key) != EVP_PKEY_EC) return false;
    char group[32] = {0};
    size_t group_len = 0;
    if (!EVP_PKEY_get_utf8_string_param(key, "group", group, sizeof(group), &group_len) || std::strcmp(group, "prime256v1") != 0) return false;
    ECDSA_SIG *sig = ECDSA_SIG_new();
    if (!sig) return false;
    BIGNUM *r = BN_bin2bn(reinterpret_cast<const unsigned char *>(raw.data()), 32, nullptr);
    BIGNUM *s = BN_bin2bn(reinterpret_cast<const unsigned char *>(raw.data()) + 32, 32, nullptr);
    if (!r || !s || !ECDSA_SIG_set0(sig, r, s)) {
        BN_free(r);
        BN_free(s);
        ECDSA_SIG_free(sig);
        return false;
    }
    unsigned char *der = nullptr;
    const int der_len = i2d_ECDSA_SIG(sig, &der);
    ECDSA_SIG_free(sig);
    if (der_len <= 0) return false;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    bool ok = ctx && EVP_DigestVerifyInit(ctx, nullptr, EVP_sha256(), nullptr, key) == 1 &&
              EVP_DigestVerify(ctx, der, static_cast<size_t>(der_len), reinterpret_cast<const unsigned char *>(signing_input.data()), signing_input.size()) == 1;
    EVP_MD_CTX_free(ctx);
    OPENSSL_free(der);
    return ok;
}

/** Whether the audience claim, an NF type or an array of NF types, names \p own_nf_type. */
inline bool audienceNames(const cJSON *aud, const std::string &own_nf_type)
{
    if (cJSON_IsString(aud)) return own_nf_type == aud->valuestring;
    if (!cJSON_IsArray(aud)) return false;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, aud) {
        if (cJSON_IsString(item) && own_nf_type == item->valuestring) return true;
    }
    return false;
}

} // namespace detail

/** The verification of a CCA at the NF service producer, step by step as TS 33.501 says: the signature of the JWS is validated, the expiration time is validated (the timestamp
 * iat is not: the NF service producer may validate it), the audience claim has to match the own NF type, and the NF instance ID of the consumer in the CCA has to match the one in the
 * certificate that signed it. The certificate (the first of the x5c) has to lead to one of the trust anchors, which the specification leaves to the profile of TS 33.310.
 *
 * Basis: 3GPP TS 33.501 V19.7.0, clause 13.3.8.3.
 *
 * @param assertion       The CCA, the value of the header.
 * @param anchors         The store of the trust anchors for the certificate chain of the signer; none: nothing can be verified.
 * @param own_nf_type     The NF type of this NF, as the audience claim writes it ("MBSF").
 * @param now             Seconds since the epoch.
 * @param why             Where the reason of a failure is put, when not null.
 * @return                The subject of the CCA, or nothing when it does not verify.
 */
inline std::optional<Assertion> verify(const std::string &assertion, X509_STORE *anchors, const std::string &own_nf_type, int64_t now, std::string *why = nullptr)
{
    auto fail = [&](const char *reason) -> std::optional<Assertion> { if (why) *why = reason; return std::nullopt; };

    const size_t first = assertion.find('.');
    const size_t second = first == std::string::npos ? std::string::npos : assertion.find('.', first + 1);
    if (first == std::string::npos || second == std::string::npos || assertion.find('.', second + 1) != std::string::npos)
        return fail("the CCA is not a JWS in the compact serialization");
    const std::optional<std::string> header_text = detail::b64Decode(assertion.substr(0, first), true);
    const std::optional<std::string> payload_text = detail::b64Decode(assertion.substr(first + 1, second - first - 1), true);
    const std::optional<std::string> signature = detail::b64Decode(assertion.substr(second + 1), true);
    if (!header_text || !payload_text || !signature) return fail("the CCA is not base64url");

    detail::Json header(cJSON_Parse(header_text->c_str()));
    detail::Json payload(cJSON_Parse(payload_text->c_str()));
    if (!header || !payload || !cJSON_IsObject(header.get()) || !cJSON_IsObject(payload.get())) return fail("the CCA is not JSON");

    const cJSON *alg = cJSON_GetObjectItemCaseSensitive(header.get(), "alg");
    if (!cJSON_IsString(alg) || std::strcmp(alg->valuestring, "ES256") != 0) return fail("the algorithm of the CCA is not ES256");

    const cJSON *x5c = cJSON_GetObjectItemCaseSensitive(header.get(), "x5c");
    if (!cJSON_IsArray(x5c) || cJSON_GetArraySize(x5c) < 1) {
        return fail(cJSON_GetObjectItemCaseSensitive(header.get(), "x5u") ? "the certificate of the CCA is named by an x5u, which is not dereferenced" :
                                                                            "the CCA carries no certificate chain");
    }
    std::vector<detail::Cert> chain;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, x5c) {
        const std::optional<std::string> der = cJSON_IsString(item) ? detail::b64Decode(item->valuestring, false) : std::nullopt;
        if (!der) return fail("the certificate chain of the CCA is not base64");
        const unsigned char *p = reinterpret_cast<const unsigned char *>(der->data());
        detail::Cert cert(d2i_X509(nullptr, &p, static_cast<long>(der->size())));
        if (!cert) return fail("a certificate of the CCA cannot be read");
        chain.push_back(std::move(cert));
    }

    if (!anchors) return fail("there is no trust anchor to verify the certificate of the CCA with");
    STACK_OF(X509) *untrusted = sk_X509_new_null();
    for (size_t i = 1; i < chain.size(); i++) sk_X509_push(untrusted, chain[i].get());
    X509_STORE_CTX *ctx = X509_STORE_CTX_new();
    bool chain_ok = ctx && X509_STORE_CTX_init(ctx, anchors, chain[0].get(), untrusted) == 1;
    if (chain_ok) {
        X509_STORE_CTX_set_time(ctx, 0, static_cast<time_t>(now));
        chain_ok = X509_verify_cert(ctx) == 1;
    }
    X509_STORE_CTX_free(ctx);
    sk_X509_free(untrusted);
    if (!chain_ok) return fail("the certificate of the CCA does not lead to a trust anchor");

    if (!detail::signatureVerifies(chain[0].get(), assertion.substr(0, second), *signature)) return fail("the signature of the CCA does not verify");

    const cJSON *exp = cJSON_GetObjectItemCaseSensitive(payload.get(), "exp");
    if (!cJSON_IsNumber(exp)) return fail("the CCA has no expiration time");
    if (static_cast<double>(now) >= exp->valuedouble) return fail("the CCA has expired");

    if (!detail::audienceNames(cJSON_GetObjectItemCaseSensitive(payload.get(), "aud"), own_nf_type)) return fail("the audience of the CCA is not this NF type");

    const cJSON *sub = cJSON_GetObjectItemCaseSensitive(payload.get(), "sub");
    if (!cJSON_IsString(sub) || !*sub->valuestring) return fail("the CCA has no subject");
    if (!detail::certificateNamesNfInstance(chain[0].get(), sub->valuestring)) return fail("the NF instance ID of the CCA is not the one of the certificate");

    return Assertion{sub->valuestring};
}

/** What the MBSF answers a request that carries a CCA, a source NF CCA or both, and possibly an access token: nothing when all that is there holds, otherwise the 403 of TS 29.500
 * clause 6.7.5. The CCA of the consumer is verified first, the one of the source NF next, then the subject of the access token is compared with that of the CCA, and the
 * source NF instance ID of the token with that of the source NF CCA. A request without either header is let through, as one is not obliged to send a CCA.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.7.5.2.
 *
 * @param cca                  The value of 3gpp-Sbi-Client-Credentials, when the request has the header.
 * @param source_nf_cca        The value of 3gpp-Sbi-Source-NF-Client-Credentials, when the request has the header.
 * @param token_subject        The subject claim of the access token of the request, when it has one that was verified.
 * @param token_source_nf      The sourceNfInstanceId claim of that access token, when it has one.
 */
inline std::optional<Rejection> reject(const std::optional<std::string> &cca, const std::optional<std::string> &source_nf_cca, const std::optional<std::string> &token_subject,
                                       const std::optional<std::string> &token_source_nf, X509_STORE *anchors, const std::string &own_nf_type, int64_t now)
{
    std::string why;
    std::optional<Assertion> consumer;
    std::optional<Assertion> source;
    if (cca) {
        consumer = verify(*cca, anchors, own_nf_type, now, &why);
        if (!consumer) return Rejection{CAUSE_VERIFICATION_FAILURE, "The 3gpp-Sbi-Client-Credentials header does not verify: " + why};
    }
    if (source_nf_cca) {
        source = verify(*source_nf_cca, anchors, own_nf_type, now, &why);
        if (!source) return Rejection{CAUSE_SOURCE_NF_VERIFICATION_FAILURE, "The 3gpp-Sbi-Source-NF-Client-Credentials header does not verify: " + why};
    }
    if (consumer && token_subject && detail::equalNoCase(*token_subject, consumer->subject) == false)
        return Rejection{CAUSE_TOKEN_MISMATCH, "The subject claim of the access token is not the subject claim of the 3gpp-Sbi-Client-Credentials"};
    if (source && token_source_nf && detail::equalNoCase(*token_source_nf, source->subject) == false)
        return Rejection{CAUSE_TOKEN_SOURCE_NF_MISMATCH, "The sourceNfInstanceId claim of the access token is not the subject claim of the 3gpp-Sbi-Source-NF-Client-Credentials"};
    return std::nullopt;
}

} // namespace clientcredentials

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_CLIENT_CREDENTIALS_RULES_HH_ */
