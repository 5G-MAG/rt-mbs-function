/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the 3gpp-Sbi-Callback header of a StatusNotify request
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

/* Case dd7eba51b822, the HTTP custom headers of the notifications of the MBSF.
 *
 * TS 29.580 V19.6.0 clause 6.1.2.3: “The mandatory HTTP custom header fields specified in clause 5.2.3.2 of 3GPP TS 29.500 [4] shall be supported, and the optional HTTP custom header fields specified in clause 5.2.3.3 of 3GPP TS 29.500 [4] may be supported.”
 * TS 29.500 V19.7.1 clause 6.10.7: “Notification and callback requests that are sent using indirect communication shall include a 3gpp-Sbi-Callback header including the name of the notification or callback service operation (see Annex B) and the API major version if higher than 1.”
 *
 * The value is the API name of the heading of annex A.3 of TS 29.580 (Nmbsf_MBSUserDataIngestSession), an underscore and the name of the callback in its OpenAPI file
 * (mbsUserDataIngestSessionStatusNotif), which is what annex B of TS 29.500 gives for a callback that its table B-1 does not list; the major version of the API is 1, so
 * there is no apiversion parameter. The MBSF cannot tell direct from indirect communication, so every notification carries it. What goes on the wire is the request
 * that the Open5GS client is given: this test does not send it. */

#include <cstdio>
#include <memory>
#include <string>

#include "ogs-core.h"
#include "ogs-sbi.h" // include before "common.hh" to ensure correct logging domain

#include "common.hh"
#include "StatusNotifyCallbackRules.hh"

MBSF_NAMESPACE_USING;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

int main()
{
    ogs_core_initialize();
    /* what ogs_sbi_request_new() needs of the library: the log domain of its errors and the pool of the requests */
    ogs_log_install_domain(&__ogs_sbi_domain, "sbi", ogs_core()->log.level);
    ogs_sbi_message_init(8, 8);

    const std::string body = R"({"eventNotifs": []})";
    const std::string uri = "http://127.0.0.1:7777/notify";
    const auto request = statusnotify::newRequest(uri, "nmbsf-mbs-ud-ingest/1.2.2", body);
    check(!!request && !!request->ogsSBIRequest(), "the notification request is built");
    if (!request || !request->ogsSBIRequest()) return 1;

    const std::string callback = request->headerValue("3gpp-Sbi-Callback", "(none)");
    check(callback == "Nmbsf_MBSUserDataIngestSession_mbsUserDataIngestSessionStatusNotif",
          "the 3gpp-Sbi-Callback header names the API and the callback operation of the Nmbsf_MBSUserDataIngestSession API (got " + callback + ")");
    const bool present = callback != "(none)";
    check(present && request->headerValue("3GPP-SBI-CALLBACK", "(none)") == callback, "the header is found whatever the case of its name");
    check(present && callback.find("apiversion") == std::string::npos, "the header has no apiversion parameter, the major version of the API being 1");
    check(present && callback.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos,
          "the value has only the characters of cbtype (letters, digits, hyphen and underscore)");

    /* what the notification was before the header: the same request, whose other parts must not change */
    check(std::string(request->ogsSBIRequest()->h.method) == "POST", "the notification is a POST");
    check(std::string(request->ogsSBIRequest()->h.uri) == uri, "the notification goes to the URI it was given");
    check(request->ogsSBIRequest()->http.content_length == body.size() && std::string(request->ogsSBIRequest()->http.content) == body, "the body is the one it was given");
    check(request->headerValue("Content-Type", "(none)") == "application/json", "the content type is JSON");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
