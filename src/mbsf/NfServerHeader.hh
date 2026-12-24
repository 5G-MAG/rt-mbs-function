#ifndef _MBS_F_NF_SERVER_HEADER_HH_
#define _MBS_F_NF_SERVER_HEADER_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the Server header on an answer that no API handler made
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

#include <optional>
#include <string>

#include <strings.h>

#include "ogs-sbi.h"

#include "common.hh"
#include "NfServerHeaderRules.hh"

MBSF_NAMESPACE_START

namespace nfserverheader {

/** The value of the header at this moment: the NF type and the NF Instance ID of the MBSF, or the product of the server where the configuration asks for the extended form or
 * the MBSF has no NF Instance ID yet.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2. */
inline std::string currentValue()
{
    std::optional<std::string> nf_instance_id;
    if (ogs_sbi_self() && ogs_sbi_self()->nf_instance && ogs_sbi_self()->nf_instance->id) nf_instance_id = std::string(ogs_sbi_self()->nf_instance->id);
    return value(mode(), nf_instance_id, product());
}

/** Whether the response has a Server header, whatever the case of its name. */
inline bool present(const ogs_sbi_response_t *response)
{
    if (!response || !response->http.headers) return false;
    for (ogs_hash_index_t *hi = ogs_hash_first(response->http.headers); hi; hi = ogs_hash_next(hi)) {
        const char *key = static_cast<const char *>(ogs_hash_this_key(hi));
        if (key && ogs_hash_this_key_len(hi) == 6 && strncasecmp(key, "server", 6) == 0) return true;
    }
    return false;
}

/** Gives the response the Server header of the MBSF unless it has one, for the answers that do not come from NfServer::newResponse(): the Open5GS server layer
 * identifies itself on an answer that has none.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2.2. */
inline void setOn(ogs_sbi_response_t *response)
{
    if (!response || present(response)) return;
    ogs_sbi_header_set(response->http.headers, "Server", currentValue().c_str());
}

} /* namespace nfserverheader */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_NF_SERVER_HEADER_HH_ */
