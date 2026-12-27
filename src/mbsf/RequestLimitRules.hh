#ifndef _MBS_F_REQUEST_LIMIT_RULES_HH_
#define _MBS_F_REQUEST_LIMIT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the size limit of the JSON body of a request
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

#include <cstddef>
#include <optional>
#include <string>

#include "ogs-sbi.h"

#include "openapi/model/ProblemCause.hh"
#include "common.hh"

MBSF_NAMESPACE_START

/** The size that the JSON body of a request may have, and the answer to a request whose body is larger. */
namespace requestlimit {

/** The largest JSON body that is taken when no maximum is configured.
 *
 * Basis: 3GPP TS 29.501 V19.5.0, clause 6.2.
 */
static constexpr std::size_t kMaxJsonBodySize = 16000000;

/** The maximum that applies: the one that mbsf.maxRequestBodySize gives, or the one of the specification when none is configured. */
inline std::size_t maximum(const std::optional<std::size_t> &configured)
{
    return configured.value_or(kMaxJsonBodySize);
}

/** The cause of the 413 for a body that is too large. The common list of causes has no entry for this application error, so it is registered here.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.7.2.
 */
inline const fiveg_mag_reftools::ProblemCause &maxJsonSizeExceeded()
{
    static const fiveg_mag_reftools::ProblemCause &cause = fiveg_mag_reftools::ProblemCause::registerCause(
        "MAX_JSON_SIZE_EXCEEDED", OGS_SBI_HTTP_STATUS_PAYLOAD_TOO_LARGE, "Content Too Large",
        "The request is rejected because the size of the JSON body exceeds the allowed maximum.");
    return cause;
}

} // namespace requestlimit

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_REQUEST_LIMIT_RULES_HH_ */
