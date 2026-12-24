/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the redirection of a notification of the MBSTF (Nmb2 StatusNotify), as the NF service consumer that answers it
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

/* Cases 581a33703f68 (the 3gpp-Sbi-Target-Nf-Id header), 0d508544fb81 (the RedirectResponse of the 307), 2947b0156c46 (the RedirectResponse of the 308) and
 * 264dcc4df8b7 (the Location header). The MBSF receives the notifications of the MBSTF at the notification URI it gave with the subscription, and is the NF service
 * consumer that a notification can be redirected by. It answered only 204 or an error: the redirections that mbsf.redirects names applied to its services
 * (Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession) and the notification endpoint was left out.
 *
 * TS 29.581 V19.3.0 Table 6.1.5.2.3.1-2: “Temporary redirection.”
 *
 * TS 29.581 V19.3.0 Table 6.1.5.2.3.1-2: “Permanent redirection.”
 *
 * TS 29.581 V19.3.0 Table 6.1.5.2.3.1-3: “A URI pointing to the endpoint of the NF service consumer to which the notification should be sent. For the case, when a request is redirected to the same target resource via a different SCP, see clause 6.10.9.1 in 3GPP TS 29.500 [4].”
 *
 * TS 29.581 V19.3.0 Table 6.1.5.2.3.1-3: “Identifier of the target NF (service) instance ID towards which the request is redirected”
 *
 * The specifications say that a notification may be redirected and not when, so the operator names the notifications that are redirected: an entry of
 * mbsf.redirects with the key notification set to true applies to the notifications that the MBSF receives, and an entry without it applies to the services as
 * before, so no entry of an existing configuration changes what it covers. The Location is the request target at the apiRoot of the entry, which is the
 * endpoint of the same notification at the alternative NF service consumer instance. */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "openapi/model/CJson.hh"

#include "RedirectRules.hh"

namespace rd = com::fiveg_mag::ref_tools::mbsf::redirect;
using fiveg_mag_reftools::CJson;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

static rd::Entry entry(const std::string &api_root, int status, bool notification, const std::string &path = std::string(),
                       const std::optional<rd::TargetNf> &target = std::nullopt)
{
    rd::Entry result;
    result.apiRoot = api_root;
    result.status = status;
    result.pathPrefix = path;
    result.target = target;
    result.notification = notification;
    return result;
}

int main()
{
    const std::string notify("/notify/ing-1/dist-1");
    const std::string service("/nmbsf-mbs-ud-ingest/v1/mbs-ud-ingest-sessions/ing-1");
    const rd::TargetNf target{"54804518-4191-46b3-955c-ac631f953ed8", std::nullopt};

    /* An entry applies to the services unless it says that it is for the notifications: the configuration of the redirection of the services is unchanged. */
    check(!rd::Entry().notification, "an entry is for the services of the MBSF unless it says otherwise");
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, false)};
        check(rd::decide(entries, "GET", service).has_value(), "an entry of the services redirects a request to a service as before");
        check(!rd::decide(entries, "POST", notify, true), "and it redirects no notification");
    }

    /* The 307 and the Location. */
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, true)};
        const std::optional<rd::Decision> decision(rd::decide(entries, "POST", notify, true));
        check(decision && decision->status == 307, "an entry of the notifications answers a notification with its status, the 307");
        check(decision && decision->location == "http://127.0.0.59:7777" + notify,
              "the Location is the endpoint of the same notification at the alternative NF service consumer instance, the request target at the apiRoot");
        check(!rd::decide(entries, "GET", service), "an entry of the notifications redirects no request to a service");
        check(!rd::decide(entries, "POST", notify), "the decision for a service request is not made with the entries of the notifications");
    }

    /* The 308. */
    {
        const std::vector<rd::Entry> entries{entry("https://mbsf2.example.net:8443/base", 308, true)};
        const std::optional<rd::Decision> decision(rd::decide(entries, "POST", notify + "?x=1", true));
        check(decision && decision->status == 308, "an entry whose status is 308 answers a notification with the permanent redirection");
        check(decision && decision->location == "https://mbsf2.example.net:8443/base" + notify + "?x=1", "the Location keeps the query and the path of the apiRoot");
    }

    /* The 3gpp-Sbi-Target-Nf-Id header, which is optional. */
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, true, std::string(), target)};
        const std::optional<rd::Decision> decision(rd::decide(entries, "POST", notify, true));
        check(decision && decision->targetNfIdHeader && *decision->targetNfIdHeader == "nfinst=54804518-4191-46b3-955c-ac631f953ed8",
              "an entry that names the instance gives the 3gpp-Sbi-Target-Nf-Id header of the answer");
        const std::vector<rd::Entry> bare{entry("http://127.0.0.59:7777", 307, true)};
        const std::optional<rd::Decision> none(rd::decide(bare, "POST", notify, true));
        check(none && !none->targetNfIdHeader, "an entry that does not leaves the header out, as it is optional");
    }

    /* The path of an entry applies to the notifications too, and the first entry that matches decides. */
    {
        const std::vector<rd::Entry> entries{entry("http://a:1", 307, false), entry("http://b:1", 307, true, "/notify/ing-2"), entry("http://c:1", 308, true, "/notify")};
        const std::optional<rd::Decision> first(rd::decide(entries, "POST", "/notify/ing-2/dist-1", true));
        check(first && first->location.rfind("http://b:1/", 0) == 0, "an entry with a path redirects the notifications below it, and an entry of the services is passed over");
        const std::optional<rd::Decision> later(rd::decide(entries, "POST", notify, true));
        check(later && later->status == 308 && later->location.rfind("http://c:1/", 0) == 0, "a later entry decides for the notifications the first does not name");
    }

    /* The content of the answer is a RedirectResponse, the same data type for the 307 and for the 308. */
    {
        const CJson body(CJson::parse(rd::responseContent()));
        check(body.isObject() && body.arraySize() == 0, "the RedirectResponse of the answer holds no attribute, its cause being for an SCP and a SEPP");
    }

    /* The key of the configuration. */
    check(rd::parseNotificationFlag("true") == std::optional<bool>(true) && rd::parseNotificationFlag("false") == std::optional<bool>(false),
          "the key notification of an entry is true or false");
    check(!rd::parseNotificationFlag("") && !rd::parseNotificationFlag("yes") && !rd::parseNotificationFlag("1"), "any other value is refused");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
