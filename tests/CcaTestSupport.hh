#ifndef _MBS_F_TEST_CCA_SUPPORT_HH_
#define _MBS_F_TEST_CCA_SUPPORT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: tests: Client Credentials Assertions to sign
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

/* What the tests of the Client Credentials Assertion share: a certificate authority and the certificates of NF instances that it signed (the NF instance ID in the subjectAltName
 * as a URI-ID with a URN, TS 33.310 clause 6.1.3), and the signing of a JWS with ES256 that carries the certificate in its x5c. The keys and certificates exist for the tests alone. */

#include <openssl/bn.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <cstdlib>
#include <ctime>
#include <string>

inline const char *const CONSUMER = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";
inline const char *const SOURCE_NF = "bbbbbbbb-cccc-4ddd-8eee-ffffffffffff";
inline const char *const OTHER_NF = "cccccccc-dddd-4eee-8fff-000000000000";

inline std::string base64(const std::string &bytes, bool url)
{
    static const char std_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    const char *alphabet = url ? url_alphabet : std_alphabet;
    std::string out;
    size_t i = 0;
    for (; i + 2 < bytes.size(); i += 3) {
        const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) | (static_cast<unsigned char>(bytes[i + 1]) << 8) | static_cast<unsigned char>(bytes[i + 2]);
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63]; out += alphabet[(v >> 6) & 63]; out += alphabet[v & 63];
    }
    if (i + 1 == bytes.size()) {
        const unsigned v = static_cast<unsigned char>(bytes[i]) << 16;
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63];
        if (!url) out += "==";
    } else if (i + 2 == bytes.size()) {
        const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) | (static_cast<unsigned char>(bytes[i + 1]) << 8);
        out += alphabet[(v >> 18) & 63]; out += alphabet[(v >> 12) & 63]; out += alphabet[(v >> 6) & 63];
        if (!url) out += "=";
    }
    return out;
}

struct Pkey {
    EVP_PKEY *key;
    Pkey() : key(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256")) {}
    ~Pkey() { EVP_PKEY_free(key); }
    Pkey(const Pkey &) = delete;
    Pkey &operator=(const Pkey &) = delete;
};

/* A certificate for \p key signed by \p issuer_key (itself when \p issuer is null), valid from \p not_before to \p not_after (seconds since the epoch), with the URI-ID of
 * the NF instance in its subjectAltName when \p nf_instance_id is not empty. */
inline X509 *makeCertificate(EVP_PKEY *key, const char *common_name, EVP_PKEY *issuer_key, X509 *issuer, const std::string &nf_instance_id, bool ca, time_t not_before, time_t not_after)
{
    X509 *x = X509_new();
    X509_set_version(x, 2);
    ASN1_INTEGER_set(X509_get_serialNumber(x), static_cast<long>(std::rand()) + 1);
    X509_NAME *name = X509_get_subject_name(x);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>(common_name), -1, -1, 0);
    X509_set_issuer_name(x, issuer ? X509_get_subject_name(issuer) : name);
    ASN1_TIME_set(X509_getm_notBefore(x), not_before);
    ASN1_TIME_set(X509_getm_notAfter(x), not_after);
    X509_set_pubkey(x, key);
    X509V3_CTX ctx;
    X509V3_set_ctx_nodb(&ctx);
    X509V3_set_ctx(&ctx, issuer ? issuer : x, x, nullptr, nullptr, 0);
    X509_EXTENSION *basic = X509V3_EXT_conf_nid(nullptr, &ctx, NID_basic_constraints, ca ? "critical,CA:TRUE" : "CA:FALSE");
    X509_add_ext(x, basic, -1);
    X509_EXTENSION_free(basic);
    if (!nf_instance_id.empty()) {
        const std::string uri = "URI:urn:uuid:" + nf_instance_id;
        X509_EXTENSION *san = X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, uri.c_str());
        X509_add_ext(x, san, -1);
        X509_EXTENSION_free(san);
    }
    X509_sign(x, issuer_key ? issuer_key : key, EVP_sha256());
    return x;
}

inline std::string derOf(X509 *x)
{
    unsigned char *der = nullptr;
    const int len = i2d_X509(x, &der);
    std::string out(reinterpret_cast<char *>(der), static_cast<size_t>(len));
    OPENSSL_free(der);
    return out;
}

/* The JWS Compact Serialization of \p payload with the header \p header_json, signed with ES256 by \p key. */
inline std::string sign(EVP_PKEY *key, const std::string &header_json, const std::string &payload)
{
    const std::string signing_input = base64(header_json, true) + "." + base64(payload, true);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestSignInit(ctx, nullptr, EVP_sha256(), nullptr, key);
    size_t der_len = 0;
    EVP_DigestSign(ctx, nullptr, &der_len, reinterpret_cast<const unsigned char *>(signing_input.data()), signing_input.size());
    std::string der(der_len, '\0');
    EVP_DigestSign(ctx, reinterpret_cast<unsigned char *>(der.data()), &der_len, reinterpret_cast<const unsigned char *>(signing_input.data()), signing_input.size());
    EVP_MD_CTX_free(ctx);
    const unsigned char *p = reinterpret_cast<const unsigned char *>(der.data());
    ECDSA_SIG *sig = d2i_ECDSA_SIG(nullptr, &p, static_cast<long>(der_len));
    unsigned char raw[64];
    const BIGNUM *r = nullptr, *s = nullptr;
    ECDSA_SIG_get0(sig, &r, &s);
    BN_bn2binpad(r, raw, 32);
    BN_bn2binpad(s, raw + 32, 32);
    ECDSA_SIG_free(sig);
    return signing_input + "." + base64(std::string(reinterpret_cast<char *>(raw), 64), true);
}

struct Pki {
    Pkey ca_key, leaf_key, other_ca_key;
    X509 *ca = nullptr, *leaf = nullptr, *source_leaf = nullptr, *expired_leaf = nullptr, *other_ca = nullptr, *other_leaf = nullptr;
    X509_STORE *anchors = nullptr;
    time_t now = std::time(nullptr);
    Pki()
    {
        ca = makeCertificate(ca_key.key, "Test CA", nullptr, nullptr, std::string(), true, now - 3600, now + 86400);
        leaf = makeCertificate(leaf_key.key, "consumer", ca_key.key, ca, CONSUMER, false, now - 3600, now + 86400);
        source_leaf = makeCertificate(leaf_key.key, "source", ca_key.key, ca, SOURCE_NF, false, now - 3600, now + 86400);
        expired_leaf = makeCertificate(leaf_key.key, "old", ca_key.key, ca, CONSUMER, false, now - 7200, now - 3600);
        other_ca = makeCertificate(other_ca_key.key, "Other CA", nullptr, nullptr, std::string(), true, now - 3600, now + 86400);
        other_leaf = makeCertificate(leaf_key.key, "stranger", other_ca_key.key, other_ca, CONSUMER, false, now - 3600, now + 86400);
        anchors = X509_STORE_new();
        X509_STORE_add_cert(anchors, ca);
    }
    ~Pki()
    {
        X509_STORE_free(anchors);
        X509_free(ca); X509_free(leaf); X509_free(source_leaf); X509_free(expired_leaf); X509_free(other_ca); X509_free(other_leaf);
    }
    Pki(const Pki &) = delete;
    Pki &operator=(const Pki &) = delete;
};

inline std::string x5cHeader(X509 *cert, const std::string &alg = "ES256")
{
    return "{\"alg\":\"" + alg + "\",\"typ\":\"JWT\",\"x5c\":[\"" + base64(derOf(cert), false) + "\"]}";
}

inline std::string claims(const std::string &sub, const std::string &aud, long exp_offset, const Pki &pki, bool with_iat = true)
{
    std::string json = "{\"sub\":\"" + sub + "\",\"aud\":" + aud + ",\"exp\":" + std::to_string(static_cast<long>(pki.now) + exp_offset);
    if (with_iat) json += ",\"iat\":" + std::to_string(static_cast<long>(pki.now));
    return json + "}";
}


#endif /* _MBS_F_TEST_CCA_SUPPORT_HH_ */
