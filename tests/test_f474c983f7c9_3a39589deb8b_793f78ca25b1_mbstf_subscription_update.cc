/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBSF updates its subscription to the notifications of the MBSTF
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

/* Cases f474c983f7c9 (the HTTP PATCH of the update), 793f78ca25b1 (the request to the individual subscription resource, with an array of PatchItem) and
 * 3a39589deb8b (the operation that the MBSF invokes on the MBSTF to modify its status subscription). The MBSF subscribed at the MBSTF and removed the
 * subscription again, and never changed one that it held: when the MBSTF gave the subscription an expiry time, the subscription lapsed.
 *
 * TS 26.502 V19.6.0 clause 7.3.2.8: “Description: Invoked by the MBSF on the MBSTF to modify an existing status subscription.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.3: “When the StatusSubscribe service operation is used for updating a subscription, the NF Service Consumer (e.g. MBSF) shall update its subscription to MBSTF notifications by using the HTTP PATCH method as shown in Figure 5.2.2.6.3-1.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.3: “The NF Service Consumer shall send a PATCH request to update the individual subscription resource in the MBSTF (/dist-sessions/{distSessionRef}/subscriptions/{subscriptionId}).”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.3: “The message body contains an array(PatchItem), where each PatchItem type indicates a requested change to the DistSessionSubscription data structure (see clause 6.1.6.2.10).”
 *
 * What the update carries is what the clause lists: the notification URI and the new expiration time. The change is a replace of the attribute of the
 * DistSessionSubscription, with the JSON Pointer of that attribute as the path (IETF RFC 6902), and the content has at least one item:
 *
 * TS 29.581 V19.3.0 Table 6.1.3.5.3.2-2: “It shall contain the list of changes to be made to the Status Subscription (i.e. DistSessionSubscription data type), according to the JSON PATCH format specified in IETF RFC 6902 [16].”
 *
 * The answer is the 200 with the updated subscription, which gives the expiry time that now holds:
 *
 * TS 29.581 V19.3.0 Table 6.1.3.5.3.2-3: “Upon success, a response body shall be returned containing the updated Status Subscription.”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.10-1: “When present in a subscription response, it shall indicate the expiry time after which the subscription becomes invalid.”
 *
 * When the MBSF uses the operation. The specifications give the means and not the moment, so the MBSF uses it for the one change that it has a reason to make:
 * it extends a subscription whose expiry time the MBSTF gave, before the subscription becomes invalid, by the lifetime that the MBSTF granted in the first place.
 * The renewal is made when a fifth of the granted lifetime is left (and at least one second before the expiry). The MBSF has no reason to change the notification
 * URI of a subscription, which stays the same over the life of the Distribution Session, so the content function takes it for the operation and the MBSF does
 * not use it. */

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>

#include "openapi/model/CJson.hh"

#include "IngSessionBodyRules.hh"
#include "MbstfStatusSubscriptionRules.hh"
#include "utilities.hh"

namespace mss = com::fiveg_mag::ref_tools::mbsf::mbstfstatussubscription;
namespace ib = com::fiveg_mag::ref_tools::mbsf::ingbody;
using fiveg_mag_reftools::CJson;
using com::fiveg_mag::ref_tools::mbsf::time_point_to_iso8601_utc_str;
using std::chrono::seconds;
using sys_tp = std::chrono::system_clock::time_point;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

static const sys_tp T0(std::chrono::sys_seconds(seconds(1798113600)));  /* 2026-12-24T12:00:00Z */

int main()
{
    /* The resource that the PATCH goes to is that of the individual subscription. */
    {
        const std::vector<std::string> path(mss::subscriptionResource("d1", "s1"));
        check(path.size() == 4 && path[0] == "dist-sessions" && path[1] == "d1" && path[2] == "subscriptions" && path[3] == "s1",
              "the update goes to /dist-sessions/{distSessionRef}/subscriptions/{subscriptionId}");
    }

    /* The new expiration time is one PatchItem, a replace of /expiryTime. */
    {
        const std::string content(mss::updateContent(std::nullopt, std::string("2026-12-24T13:00:00Z")));
        const CJson body(CJson::parse(content));
        check(body.isArray() && body.arraySize() == 1, "an update of the expiry time is an array of one PatchItem");
        if (body.isArray() && body.arraySize() == 1) {
            const CJson item(body.index(0));
            check(item.isObject(), "the PatchItem is an object");
            check(item.getObjectItemCaseSensitive("op").isString() && std::string(item.getObjectItemCaseSensitive("op")) == "replace", "the operation is replace");
            check(item.getObjectItemCaseSensitive("path").isString() && std::string(item.getObjectItemCaseSensitive("path")) == "/expiryTime",
                  "the path is the JSON Pointer of the expiryTime attribute");
            check(item.getObjectItemCaseSensitive("value").isString() && std::string(item.getObjectItemCaseSensitive("value")) == "2026-12-24T13:00:00Z",
                  "the value is the new expiry time");
        }
    }

    /* The notification URI is one PatchItem, a replace of /notifyUri. */
    {
        const std::string content(mss::updateContent(std::string("http://mbsf.example:7777/nmbsf-notify/v1/x"), std::nullopt));
        const CJson body(CJson::parse(content));
        check(body.isArray() && body.arraySize() == 1, "an update of the notification URI is an array of one PatchItem");
        if (body.isArray() && body.arraySize() == 1) {
            const CJson item(body.index(0));
            check(std::string(item.getObjectItemCaseSensitive("op")) == "replace", "the operation on the notification URI is replace");
            check(std::string(item.getObjectItemCaseSensitive("path")) == "/notifyUri", "the path is the JSON Pointer of the notifyUri attribute");
            check(std::string(item.getObjectItemCaseSensitive("value")) == "http://mbsf.example:7777/nmbsf-notify/v1/x", "the value is the new notification URI");
        }
    }

    /* Both changes are two items, in the order in which the clause lists them. */
    {
        const CJson body(CJson::parse(mss::updateContent(std::string("http://mbsf.example/n"), std::string("2026-12-24T13:00:00Z"))));
        check(body.isArray() && body.arraySize() == 2, "both changes are an array of two PatchItem");
        if (body.isArray() && body.arraySize() == 2) {
            check(std::string(body.index(0).getObjectItemCaseSensitive("path")) == "/notifyUri", "the notification URI comes first");
            check(std::string(body.index(1).getObjectItemCaseSensitive("path")) == "/expiryTime", "the new expiration time comes second");
        }
    }

    /* The array has at least one item (cardinality 1..N), so no change is no content. */
    check(mss::updateContent(std::nullopt, std::nullopt).empty(), "no change is no PATCH content");

    /* The 200 answer carries the updated subscription. */
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(200, "{\"eventList\":[\"SESSION_ACTIVATED\"],\"expiryTime\":\"2026-12-24T14:00:00Z\"}"));
        check(answer.updated, "a 200 is an update");
        check(answer.expiryTime && *answer.expiryTime == "2026-12-24T14:00:00Z", "the expiry time of the updated subscription is read");
        check(!answer.gone, "a 200 does not say the subscription is gone");
    }
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(200, "{\"eventList\":[\"SESSION_ACTIVATED\"]}"));
        check(answer.updated && !answer.expiryTime, "an updated subscription with no expiry time is an update with no expiry time");
    }
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(200, "not json"));
        check(answer.updated && !answer.expiryTime, "the subscription is updated whether or not the content can be read");
    }
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(200, std::string()));
        check(answer.updated && !answer.expiryTime, "a 200 with no content is an update");
    }

    /* A 404 means the MBSTF no longer holds the subscription, so it is to be made again, and any other status is a failure of the update. */
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(404, std::string()));
        check(!answer.updated && answer.gone, "a 404 means the subscription is gone");
    }
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(400, std::string()));
        check(!answer.updated && !answer.gone && answer.problem.find("400") != std::string::npos, "another status is a failure that names the status");
    }
    {
        const mss::UpdateAnswer answer(mss::readUpdateAnswer(204, std::string()));
        check(!answer.updated, "a 204 is not the answer to the update, which is a 200 with the subscription");
    }

    /* The lifetime that the MBSTF granted is the time from now to the expiry time. */
    {
        const std::optional<seconds> lifetime(mss::grantedLifetime("2026-12-24T13:00:00Z", T0));
        check(lifetime && *lifetime == seconds(3600), "an expiry time an hour ahead is a lifetime of an hour");
    }
    check(!mss::grantedLifetime("2026-12-24T14:00:00+02:00", T0), "an offset names the instant it says: 14:00 at +02:00 is 12:00Z, which is now and not ahead");
    {
        const std::optional<seconds> lifetime(mss::grantedLifetime("2026-12-24T15:00:00+02:00", T0));
        check(lifetime && *lifetime == seconds(3600), "an offset is applied to the expiry time (15:00 at +02:00 is 13:00Z)");
    }
    check(!mss::grantedLifetime("2026-12-24T11:00:00Z", T0), "an expiry time in the past has no lifetime to renew");
    check(!mss::grantedLifetime("tomorrow", T0), "an expiry time that cannot be read has no lifetime to renew");

    /* The renewal is made when a fifth of the lifetime is left, and at least a second before the expiry. */
    {
        const sys_tp expiry(T0 + seconds(3600));
        check(mss::renewalTime(expiry, seconds(3600)) == T0 + seconds(3600 - 720), "a subscription of an hour is renewed 12 minutes before its expiry");
        check(mss::renewalTime(expiry, seconds(3)) == expiry - seconds(1), "a short subscription is renewed one second before its expiry");
        check(mss::renewalTime(expiry, seconds(10)) == expiry - seconds(2), "a subscription of ten seconds is renewed two seconds before its expiry");
    }

    /* The expiry time that the renewal asks for is the lifetime that was granted, from now. */
    {
        const std::string asked(mss::renewedExpiryTime(T0 + seconds(2880), seconds(3600)));
        const std::optional<sys_tp> instant(ib::instantOf(asked));
        check(instant && *instant == T0 + seconds(2880 + 3600), "the renewal asks for the granted lifetime again, counted from the time of the renewal");
        check(asked == time_point_to_iso8601_utc_str(T0 + seconds(2880 + 3600)), "the expiry time is written as a UTC DateTime");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
