#ifndef _MBS_F_STREAM_PROBLEM_HH_
#define _MBS_F_STREAM_PROBLEM_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: an error answer on the stream of a request, from the server callback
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

#include <cstring>
#include <string>

#include "ogs-sbi.h"

#include "common.hh"
#include "NfServerHeader.hh"

MBSF_NAMESPACE_START

namespace streamproblem {

/** The answer with the status and a ProblemDetails of the title, the cause and the detail, with the Server header of the MBSF.
 * The answer is made here, so it is the MBSF that identifies itself in it and not the Open5GS server layer that sends it.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2.2. */
inline ogs_sbi_response_t *build(int status, const char *title, const char *cause, const std::string &detail)
{
    ogs_sbi_response_t *response = ogs_sbi_response_new();
    ogs_assert(response);
    response->status = status;
    cJSON *problem = cJSON_CreateObject();
    ogs_assert(problem);
    cJSON_AddStringToObject(problem, "title", title);
    cJSON_AddNumberToObject(problem, "status", status);
    cJSON_AddStringToObject(problem, "detail", detail.c_str());
    cJSON_AddStringToObject(problem, "cause", cause);
    response->http.content = cJSON_PrintUnformatted(problem);
    ogs_assert(response->http.content);
    response->http.content_length = strlen(response->http.content);
    cJSON_Delete(problem);
    ogs_sbi_header_set(response->http.headers, OGS_SBI_CONTENT_TYPE, OGS_SBI_CONTENT_PROBLEM_TYPE);
    nfserverheader::setOn(response);
    return response;
}

/** Answers the request whose stream id is \p data with the status and a ProblemDetails of the title, the cause and the detail, as the check of an access token does in the
 * Open5GS library (the request never reaches the state machine); false when the stream is gone or the answer cannot be sent.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.7.2. */
inline bool send(void *data, int status, const char *title, const char *cause, const std::string &detail, const char *what)
{
    ogs_sbi_stream_t *stream = static_cast<ogs_sbi_stream_t *>(ogs_sbi_stream_find_by_id(OGS_POINTER_TO_UINT(data)));
    if (!stream) {
        ogs_error("STREAM has already been removed [%d]", static_cast<int>(OGS_POINTER_TO_UINT(data)));
        return false;
    }
    ogs_sbi_response_t *response = build(status, title, cause, detail);
    if (!ogs_sbi_server_send_response(stream, response)) {
        ogs_error("Cannot send the rejection of a request [%s]", what);
        return false;
    }
    return true;
}

} // namespace streamproblem

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_STREAM_PROBLEM_HH_ */
