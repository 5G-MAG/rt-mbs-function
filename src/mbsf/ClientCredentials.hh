#ifndef _MBS_F_CLIENT_CREDENTIALS_HH_
#define _MBS_F_CLIENT_CREDENTIALS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the Client Credentials Assertion at the Nmbsf APIs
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

/* The MBSF is the NF service producer of the Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession APIs. A request of a consumer to one of them may carry a Client Credentials
 * Assertion, and then the MBSF verifies it (ClientCredentialsRules.hh) in the server callback, next to the check of the access token (AccessToken.hh): a request with neither
 * header, a notification, and a request to something that is no API of a service are not touched. The trust anchors for the certificate of the consumer are the file named by
 * mbsf.clientCredentialsTrustAnchors, a PEM file with one or more certificates; without it no assertion can be verified, and one that arrives is answered as one that fails to verify.
 */

#include <ctime>
#include <memory>
#include <optional>
#include <string>

#include <openssl/x509.h>

#include "ogs-sbi.h"

#include "common.hh"
#include "ClientCredentialsRules.hh"
#include "StreamProblem.hh"

MBSF_NAMESPACE_START

namespace clientcredentials {

/** The store of the trust anchors of the assertions, kept for the life of the process; null when none is configured. */
inline X509_STORE *&anchorStore()
{
    static X509_STORE *store = nullptr;
    return store;
}

/** Reads the trust anchors from \p file (mbsf.clientCredentialsTrustAnchors) and keeps them; what is wrong with the file, or an empty string. An empty file name leaves it as it is,
 * without anchors. */
inline std::string configureTrustAnchors(const std::string &file)
{
    if (file.empty()) return std::string();
    X509_STORE *store = X509_STORE_new();
    if (!store || X509_STORE_load_file(store, file.c_str()) != 1) {
        X509_STORE_free(store);
        return "cannot be read as a PEM file of certificates";
    }
    X509_STORE_free(anchorStore());
    anchorStore() = store;
    return std::string();
}

/** The claim \p name of the payload of a JWS whose signature verifies with the key of the issuer of the access tokens of this NF, or nothing when there is no key, the token does not
 * verify, or the claim is not there. */
inline std::optional<std::string> verifiedTokenClaim(const char *authorization, const char *name)
{
    if (!authorization || ogs_strncasecmp(authorization, "Bearer ", 7) != 0) return std::nullopt;
    const char *token = authorization + 7;
    while (*token == ' ') token++;
    ogs_sbi_oauth2_key_t *key = ogs_sbi_oauth2_issuer_key();
    if (!key) return std::nullopt;
    char *payload = nullptr;
    if (ogs_sbi_oauth2_jws_verify(key, nullptr, token, &payload, nullptr) != OGS_OK) return std::nullopt;
    detail::Json json(cJSON_Parse(payload));
    ogs_free(payload);
    if (!json) return std::nullopt;
    const cJSON *claim = cJSON_GetObjectItemCaseSensitive(json.get(), name);
    if (!cJSON_IsString(claim)) return std::nullopt;
    return std::string(claim->valuestring);
}

/** For the server callback: answers a request to an API of a service whose Client Credentials Assertion does not hold with the 403 and the cause of TS 29.500 clause 6.7.5.2 on
 * the stream of the request, and returns true, so that the request does not go on. \p data is the stream id that the server hands to its callback.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.7.5.2. */
inline bool rejected(ogs_sbi_request_t *request, void *data)
{
    const char *cca_value = ogs_sbi_oauth2_header_get(request->http.headers, HEADER);
    const char *source_value = ogs_sbi_oauth2_header_get(request->http.headers, SOURCE_NF_HEADER);
    if (!cca_value && !source_value) return false;

    char service[64], version[16];
    if (!ogs_sbi_oauth2_request_service(request, service, sizeof(service), version, sizeof(version))) return false;

    const char *authorization = ogs_sbi_oauth2_header_get(request->http.headers, "Authorization");
    const OpenAPI_nf_type_e own_type = ogs_sbi_self()->nf_instance ? ogs_sbi_self()->nf_instance->nf_type : OpenAPI_nf_type_MBSF;
    const std::optional<Rejection> rejection = reject(
        cca_value ? std::optional<std::string>(cca_value) : std::nullopt, source_value ? std::optional<std::string>(source_value) : std::nullopt,
        verifiedTokenClaim(authorization, "sub"), verifiedTokenClaim(authorization, "sourceNfInstanceId"), anchorStore(), OpenAPI_nf_type_ToString(own_type),
        static_cast<int64_t>(std::time(nullptr)));
    if (!rejection) return false;

    ogs_warn("[%s] Client Credentials Assertion rejected [%d] %s: %s", service, OGS_SBI_HTTP_STATUS_FORBIDDEN, rejection->cause, rejection->detail.c_str());
    return streamproblem::send(data, OGS_SBI_HTTP_STATUS_FORBIDDEN, "Forbidden", rejection->cause, rejection->detail, service);
}

} // namespace clientcredentials

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_CLIENT_CREDENTIALS_HH_ */
