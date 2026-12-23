#ifndef _MBS_F_ACCESS_TOKEN_HH_
#define _MBS_F_ACCESS_TOKEN_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: OAuth 2.0 access tokens at the Nmbsf APIs
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* The MBSF is the NF service producer of the Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession APIs, and a consumer of the services of the MB-SMF and of the
 * MBSTF. The check of an access token at a producer, and the request for a token at a consumer, are those of the Open5GS SBI library (lib/sbi/oauth2.h), which
 * the NRF of Open5GS shares, so the token that the NRF issues is the one that is checked here. Both are off unless the oauth2 section of the configuration of
 * the NF says otherwise (require_token for the producer, use_token for the consumer). The library calls the check itself in ogs_sbi_server_handler(), which the MBSF
 * does not use: its server callback is its own, and calls rejected() below. The request for a token is made by ogs_sbi_client_send_request(), which every request
 * to the MB-SMF and the MBSTF goes through.
 */

#include <format>
#include <string>

#include "ogs-sbi.h"

#include "common.hh"

MBSF_NAMESPACE_START

namespace accesstoken {

/** Whether this MBSF is set to reject a request to an API of its services that has no valid access token (oauth2.require_token). */
inline bool required()
{
    return ogs_sbi_oauth2_config()->require_token;
}

/** What is wrong with the configuration of the check of access tokens, or an empty string. An MBSF that is set to require a token has to be able to verify
 * its signature, that is it needs the public key (or the certificate) of the NRF that issues the tokens, and without it every request of an API that a
 * token protects would be refused with 401 and nothing but the rejections in the log: so it is refused at start, as one with TLS settings that cannot be used is.
 * The key is the issuer_public_key of the oauth2 section of \p section (an EC key on P-256, for ES256, or a certificate that holds one). The specifications do not
 * say what a producer does with a configuration that it cannot use; that it is refused at start is this implementation's choice.
 * Basis: 3GPP TS 33.501 V19.7.0, clause 13.4.1.1.2. */
inline std::string configProblem(const char *section)
{
    if (!required()) return std::string();
    const char *file = ogs_sbi_oauth2_config()->issuer_public_key;
    if (!file || !*file)
        return std::format("{}.oauth2.require_token is set but {}.oauth2.issuer_public_key is not: there is no key to verify the access tokens with", section, section);
    if (!ogs_sbi_oauth2_issuer_key())
        return std::format("{}.oauth2.issuer_public_key \"{}\" cannot be used: it holds no EC P-256 public key or certificate", section, file);
    return std::string();
}

/** For the server callback: answers a request that carries no valid access token, when the MBSF is set to require one, with the 401 or 403 and the challenge of
 * TS 29.500 on the stream of the request, and returns true, so that the request does not go on. A request that no token protects (it is not for the API of
 * a service, or it is a notification) returns false. \p data is the stream id that the server hands to its callback.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.7.3. */
inline bool rejected(ogs_sbi_request_t *request, void *data)
{
    return required() && ogs_sbi_oauth2_server_reject(request, data);
}

} // namespace accesstoken

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ACCESS_TOKEN_HH_ */
