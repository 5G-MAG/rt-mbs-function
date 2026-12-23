#ifndef _MBS_F_STATUS_NOTIFY_CALLBACK_RULES_HH_
#define _MBS_F_STATUS_NOTIFY_CALLBACK_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the StatusNotify request of an MBS User Data Ingest Session Status Subscription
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

#include <memory>
#include <string>

#include "ogs-sbi.h"

#include "common.hh"
#include "Open5GSSBIRequest.hh"

MBSF_NAMESPACE_START

/** The notification that the MBSF sends to the notification URI of an MBS User Data Ingest Session Status Subscription. */
namespace statusnotify {

/** The 3gpp-Sbi-Callback type of the notification: the API name of the heading of annex A.3 of TS 29.580, an underscore and the name of the callback in its
 * OpenAPI file (mbsUserDataIngestSessionStatusNotif). The major version of the API is 1, so the value has no apiversion parameter.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause B.
 */
inline const char *callbackType()
{
    return "Nmbsf_MBSUserDataIngestSession_mbsUserDataIngestSessionStatusNotif";
}

/** The POST request that carries a status notification to @p uri, with @p body (MBSUserDataIngStatNotif as JSON). */
inline std::shared_ptr<Open5GSSBIRequest> newRequest(const std::string &uri, const std::string &api_version, const std::string &body)
{
    static const std::string post_method(OGS_SBI_HTTP_METHOD_POST);
    std::shared_ptr<Open5GSSBIRequest> request(new Open5GSSBIRequest(post_method, uri, api_version, body, OGS_SBI_CONTENT_JSON_TYPE));
    /* The receiver may be reached through an SCP or a SEPP, and tells the notification from the others it is given by this header field.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.1 and annex B. */
    ogs_sbi_header_set(request->ogsSBIRequest()->http.headers, "3gpp-Sbi-Callback", callbackType());
    return request;
}

} // namespace statusnotify

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_STATUS_NOTIFY_CALLBACK_RULES_HH_ */
