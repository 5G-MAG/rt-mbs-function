/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS-5 URL in the USER_SER_AD notification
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

/* Case bc10a06218b8 (ProjectTrackers card 266). The MBSF announced the publication of the MBS User Service Announcement bundle by a USER_SER_AD notification
 * whose statusAddInfo gave the URL at MBS-1 and never the one at MBS-5, which for a VIA_MBS_5 service was only in the response to the PUT or PATCH
 * (mbsUserServiceAnmtUrl).
 *
 * TS 26.502 V19.6.0 clause 5.2: “3a The MBSF announces publication of the MBS User Service Announcement bundle to the MBS Application Provider by means of an asynchronous notification that, depending on the provisioned advertisement modes(s), may include URL(s) from which the MBS User Service Announcement bundle can be retrieved via reference point MBS-1 (option 4a below) and/or via reference point MBS-5 (option 4b below).”
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: “Represents additional information on the reported MBS User Data Ingest Session Status event within the”
 *
 * The URLs are given by bundleurl::notificationUrls(): the one at MBS-1 and the one at MBS-5, each when the service has it, one in each notification (the
 * statusAddInfo is a single string, and the notification of the MBS-1 URL was one per URL already). The MBS-5 URL is built by bundleurl::mbs5Url() from the
 * authority of the co-located server and the external service identifier, as the MBS-5 API of TS 26.517 has it:
 *
 * TS 26.517 V19.3.0 clause 9.2.2: “{apiRoot}/3gpp-mbs-user-service-discovery/{apiVersion}/”
 *
 * What the notification carries is the EventNotification that eventnotification::make() builds, which the test builds as the handler does. The handler needs a
 * live Open5GS and is run by the end-to-end tests, not here.
 *
 * What is not done. TS 26.517 V19.3.0 clause 8A.2 names an attribute mbsUserServiceAnmtUrlExt of the EventNotification, which TS 29.580 V19.6.0 does not define;
 * the URL goes in statusAddInfo as before. */

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "AnnouncementBundleUrl.hh"
#include "EventNotificationRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/Event.h"

using namespace com::fiveg_mag::ref_tools::mbsf;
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

/** The notification that the handler makes for the USER_SER_AD event with @p url. */
static CJson notification(const std::string &url)
{
    std::shared_ptr<reftools::mbsf::Event> event(new reftools::mbsf::Event());
    *event = reftools::mbsf::Event::VAL_USER_SER_AD;
    return eventnotification::make(event, "2026-12-24T10:00:00Z", std::nullopt, url, nullptr)->toJSON(true);
}

int main()
{
    const std::string authority("127.0.0.60:7780");
    const std::string mbs1(bundleurl::mbs1Url(authority, "ing-1"));
    const std::string mbs5(bundleurl::mbs5Url(authority, "urn:example:service-1"));

    /* The MBS-5 URL. */
    check(mbs5 == "http://127.0.0.60:7780/3gpp-mbs-user-service-discovery/v1/user-service-descriptions/urn%3Aexample%3Aservice-1",
          "the MBS-5 URL is the API base path of the co-located server with the escaped external service identifier");
    check(bundleurl::mbs5Url(authority, "a", true).rfind("https://", 0) == 0, "it is https where the co-located server has a certificate");
    check(bundleurl::mbs5Url(authority, "a b/c").find("a%20b%2Fc") != std::string::npos, "an identifier is escaped for a path segment");

    /* Which URLs the notification gives. */
    {
        const std::vector<std::string> urls(bundleurl::notificationUrls(std::nullopt, mbs5));
        check(urls.size() == 1 && urls[0] == mbs5, "a VIA_MBS_5 service has the MBS-5 URL in the notification");
    }
    {
        const std::vector<std::string> urls(bundleurl::notificationUrls(mbs1, std::nullopt));
        check(urls.size() == 1 && urls[0] == mbs1, "a service announced at MBS-1 only has the MBS-1 URL, as before");
    }
    {
        const std::vector<std::string> urls(bundleurl::notificationUrls(mbs1, mbs5));
        check(urls.size() == 2 && urls[0] == mbs1 && urls[1] == mbs5, "a service with both modes gives both, the MBS-1 URL first");
    }
    check(bundleurl::notificationUrls(std::nullopt, std::nullopt).empty() && bundleurl::notificationUrls(std::string(), std::string()).empty(),
          "a service with neither gives none, and no notification is made");
    check(bundleurl::notificationUrls(mbs5, mbs5).size() == 1, "the same URL is not given twice");

    /* The body of the notification. */
    {
        const CJson json(notification(mbs5));
        check(json.getObjectItemCaseSensitive("statusEvent").isString() && std::string(json.getObjectItemCaseSensitive("statusEvent")) == "USER_SER_AD",
              "the notification is of the event USER_SER_AD");
        check(json.getObjectItemCaseSensitive("statusAddInfo").isString() && std::string(json.getObjectItemCaseSensitive("statusAddInfo")) == mbs5,
              "its statusAddInfo is the MBS-5 URL");
    }
    {
        const CJson json(notification(mbs1));
        check(json.getObjectItemCaseSensitive("statusAddInfo").isString() && std::string(json.getObjectItemCaseSensitive("statusAddInfo")) == mbs1,
              "the one for the MBS-1 URL is as it was");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
