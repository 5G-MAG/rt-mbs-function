/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBSF as consumer of the Nmbstf subscription and retrieval operations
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

/* Cases whose rows these tests prove as well:
 * Case a4a1a3b9dfb6:
 * TS 26.502 V19.6.0 clause 7.3.2.5: "Description: Invoked by MBSF on the MBSTF when it needs to monitor at least one event relevant to the MBS Distribution session. The MBSF may subscribe to multiple events in a subscription."
 * Case cedd15f84e3f:
 * TS 26.502 V19.6.0 clause 7.3.2.5: "Description: Invoked by MBSF on the MBSTF when it needs to monitor at least one event relevant to the MBS Distribution session. The MBSF may subscribe to multiple events in a subscription."
 * Case d960b69ecb94:
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: "The NF Service Consumer (e.g. MBSF) shall subscribe to MBSTF service notifications by using the HTTP POST method as shown in Figure 5.2.2.6.2-1."
 * Case 22e99869defd:
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: "1. The NF Service Consumer shall send a POST request (StatusSubscribeReqData) to the resource URI representing the subscriptions collection resource in the MBSTF. The content of the POST request shall contain:"
 */

/* Cases 30078b417184 (StatusSubscribe), a0140d3e0b48 and 50212b4d1702 (StatusUnsubscribe) and 2949c6cf4a4d (Retrieve): the MBSF as the NF Service Consumer of the
 * MBSTF. The MBSF put the subscription to the events of a Distribution Session in the creation of the Distribution Session and used no other operation.
 *
 * TS 26.502 V19.6.0 clause 5.3: “The MBSF subscribes to status events from the MBSTF relating to the MBS Distribution Session just created by invoking the Nmbstf_MBSDistributionSessionStatusSubscribe service operation at reference point Nmb2.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: “The NF Service Consumer (e.g. MBSF) shall subscribe to MBSTF service notifications by using the HTTP POST method as shown in Figure 5.2.2.6.2-1.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: “The NF Service Consumer shall send a POST request (StatusSubscribeReqData) to the resource URI representing the subscriptions collection resource in the MBSTF.”
 *
 * With mbsf.mbstfStatusSubscription set to separate, the MBSF now makes that request after the MBSTF has created the Distribution Session, and leaves the
 * subscription out of the creation. The default stays create, which TS 29.581 provides for as well:
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.10-1: “NOTE: When an MBS distribution session status subscription is created separately (i.e. after) an MBS distribution session creation, the Location header returned in the MBS distribution session status subscription creation response contains the URI of the created subscription.”
 *
 * What the MBSTF answers is read by mbstfstatussubscription::readSubscribeAnswer(): the Location of the created resource gives the subscription to remove, and the
 * events that the answer reports are those of a notification.
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: “the expiry time after which the subscription becomes invalid.”
 *
 * TS 29.581 V19.3.0 Table 6.1.3.4.3.1-5: “Contains the URI of the newly created resource, according to the structure: {apiRoot}/nmbstf-distSession/<apiVersion>/dist-sessions/{distSessionRef}/subscriptions/{subscriptionId}”
 *
 * The StatusUnsubscribe, which the MBSF made for no subscription, is now made when the Distribution Session is released, before its release at the MBSTF:
 *
 * TS 29.581 V19.3.0 clause 5.2.2.7.1: “The NF Service Consumer (e.g. MBSF) shall unsubscribe from MBSTF notifications by using the HTTP DELETE method as shown in Figure 5.2.2.7.1-1.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.7.1: “The NF Service Consumer shall send a DELETE request to the resource URI representing the individual subscription document resource in the MBSTF.”
 *
 * The Retrieve, which the MBSF never made, is made after an update of the Distribution Session that the MBSTF refused or did not answer, as the MBSF then does not
 * know what the MBSTF holds. The state in the answer is the state the MBSF goes on from.
 *
 * TS 29.581 V19.3.0 clause 5.2.2.5.1: “The NF Service Consumer (e.g. MBSF) shall retrieve an MBS Distribution session in the MBSTF by using the HTTP GET method as shown in Figure 5.2.2.5.1-1.”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.5.1: “The NF Service Consumer shall send a GET request to the resource representing the MBS distribution session (distSessionRef).”
 *
 * What is not done. The event set of the subscription does not change over the life of a Distribution Session (it is the six events that the MBSF handles, from
 * distsessionsubscription::make()), so no subscription is replaced for a change of it. No clause says when the MBSF is to retrieve a Distribution Session: TS 26.502
 * clause 7.3.2.2 only describes the operation, and the trigger above is the MBSF's own. */

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "openapi/model/CJson.hh"

#include "DistSessionSubscriptionRules.hh"
#include "MbstfStatusSubscriptionRules.hh"

namespace mss = com::fiveg_mag::ref_tools::mbsf::mbstfstatussubscription;
namespace dss = com::fiveg_mag::ref_tools::mbsf::distsessionsubscription;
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
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

/** The serialisation without its layout, so that members can be looked for as written. */
static std::string compact(const std::string &json)
{
    std::string result;
    for (char ch : json) if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') result.push_back(ch);
    return result;
}

static bool contains(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

int main(int, char *[])
{
    /* Where the subscription is made. */
    check(mss::parseMode("create") == mss::Mode::WITH_CREATE, "create puts the subscription in the creation");
    check(mss::parseMode("separate") == mss::Mode::SEPARATE, "separate makes the subscription with a request of its own");
    check(!mss::parseMode("Separate").has_value() && !mss::parseMode("").has_value() && !mss::parseMode("both").has_value(), "any other value is not a mode");

    /* The resources of the three operations. */
    const std::string dist("2d4f7a1c-0a52-4fbb-9d3e-5a2f0c1e7b11");
    check(mss::distSessionResource(dist) == std::vector<std::string>({"dist-sessions", dist}), "the Retrieve reads the resource of the Distribution Session");
    check(mss::collectionResource(dist) == std::vector<std::string>({"dist-sessions", dist, "subscriptions"}), "a4a1a3b9dfb6 d960b69ecb94 22e99869defd the StatusSubscribe posts to the subscriptions of it");
    check(mss::subscriptionResource(dist, "s-17") == std::vector<std::string>({"dist-sessions", dist, "subscriptions", "s-17"}),
          "the StatusUnsubscribe deletes the individual subscription");

    /* The content of the StatusSubscribe: the subscription of the Distribution Session in a StatusSubscribeReqData. */
    {
        const std::string content(compact(mss::requestContent(dss::make("http://127.0.0.58:7778/notify/ing/key", "ing/key", "6b1c0f3e-8a24-4e0c-b5d7-1c2d3e4f5a6b"))));
        check(contains(content, "\"subscription\":{"), "a4a1a3b9dfb6 22e99869defd the content is a StatusSubscribeReqData with the subscription");
        check(contains(content, "\"eventList\":[") && contains(content, "\"SESSION_ACTIVATED\"") && contains(content, "\"DATA_INGEST_SESSION_ESTABLISHED\""),
              "cedd15f84e3f 22e99869defd it lists the events to be notified");
        check(contains(content, "\"notifyUri\":\"http://127.0.0.58:7778/notify/ing/key\""), "22e99869defd it gives the notification URI");
        check(contains(content, "\"notifyCorrelationId\":\"ing/key\""), "22e99869defd and the notification correlation id");
        check(contains(content, "\"nfcInstanceId\":\"6b1c0f3e-8a24-4e0c-b5d7-1c2d3e4f5a6b\""), "and the NF Instance ID of the MBSF");
        check(!contains(content, "distSessionSubscUri"), "and nothing that the MBSTF alone gives");
    }

    /* The identifier of the subscription from the Location of the 201. */
    {
        const std::string base("http://127.0.0.51:7777/nmbstf-distsession/v1/dist-sessions/" + dist + "/subscriptions/");
        check(mss::subscriptionIdFromLocation(base + "s-17", dist) == "s-17", "an absolute Location gives the subscription");
        check(mss::subscriptionIdFromLocation("/nmbstf-distsession/v1/dist-sessions/" + dist + "/subscriptions/s-17", dist) == "s-17", "so does a relative one");
        check(mss::subscriptionIdFromLocation(base + "s-17/", dist) == "s-17", "a trailing slash is not part of it");
        check(mss::subscriptionIdFromLocation(base + "s-17?x=1#top", dist) == "s-17", "nor are a query or a fragment");
        check(mss::subscriptionIdFromLocation("http://127.0.0.51:7777/dist-sessions/" + dist + "/subscriptions/s-17", dist) == "s-17", "an API root with no prefix is read");
        check(mss::subscriptionIdFromLocation("http://127.0.0.51:7777/nmbstf-distsession/v1/dist-sessions/other/subscriptions/s-17", dist).empty(),
              "a subscription of another Distribution Session is not its subscription");
        check(mss::subscriptionIdFromLocation(base, dist).empty() && mss::subscriptionIdFromLocation("", dist).empty(), "no identifier is no subscription");
        check(mss::subscriptionIdFromLocation(base + "s-17/extra", dist).empty(), "a resource below the subscription is not it");
        check(mss::subscriptionIdFromLocation("http://127.0.0.51:7777/nmbstf-distsession/v1/dist-sessions/" + dist, dist).empty(),
              "the Distribution Session itself is not a subscription");
    }

    /* The answer to the StatusSubscribe. */
    {
        const std::string location("http://127.0.0.51:7777/nmbstf-distsession/v1/dist-sessions/" + dist + "/subscriptions/s-17");
        const std::string with_reports(
            "{\"subscription\":{\"eventList\":[\"SESSION_ACTIVATED\"],\"expiryTime\":\"2027-01-01T00:00:00Z\"},"
            "\"reportList\":{\"eventReportList\":[{\"eventType\":\"DATA_INGEST_SESSION_ESTABLISHED\",\"timeStamp\":\"2026-12-24T10:00:00Z\"}]}}");

        mss::SubscribeAnswer answer(mss::readSubscribeAnswer(201, location.c_str(), with_reports, dist));
        check(answer.created && answer.subscriptionId == "s-17", "d960b69ecb94 a 201 with the Location of the subscription is a created subscription");
        check(answer.expiryTime == std::optional<std::string>("2027-01-01T00:00:00Z"), "its expiry time is the one the MBSTF gave");
        check(answer.reports.has_value() && contains(compact(answer.reports->serialise()), "DATA_INGEST_SESSION_ESTABLISHED"),
              "the events the answer reports are kept, to be processed as a notification");

        answer = mss::readSubscribeAnswer(201, location.c_str(), "{\"subscription\":{\"eventList\":[\"SESSION_ACTIVATED\"]}}", dist);
        check(answer.created && !answer.expiryTime.has_value() && !answer.reports.has_value(), "an answer with no expiry time and no events is read as such");

        answer = mss::readSubscribeAnswer(201, location.c_str(), "", dist);
        check(answer.created && answer.subscriptionId == "s-17", "an answer with no content is a created subscription");

        answer = mss::readSubscribeAnswer(201, location.c_str(), "not json", dist);
        check(answer.created, "content that cannot be read does not take the subscription away");

        answer = mss::readSubscribeAnswer(201, nullptr, with_reports, dist);
        check(!answer.created && !answer.problem.empty(), "a 201 with no Location is not a created subscription");

        answer = mss::readSubscribeAnswer(201, "http://127.0.0.51:7777/somewhere/else", with_reports, dist);
        check(!answer.created && !answer.problem.empty(), "a Location that is not a subscription of the Distribution Session is not either");

        answer = mss::readSubscribeAnswer(404, location.c_str(), "", dist);
        check(!answer.created && contains(answer.problem, "404"), "a refusal is not a created subscription, and says what the status was");

        answer = mss::readSubscribeAnswer(200, location.c_str(), with_reports, dist);
        check(!answer.created, "only a 201 is");
    }

    /* The answer to the StatusUnsubscribe. */
    check(mss::unsubscribed(204), "a 204 removes the subscription");
    check(mss::unsubscribed(404), "a 404 means the MBSTF no longer holds it, which is what was asked");
    check(!mss::unsubscribed(500) && !mss::unsubscribed(200) && !mss::unsubscribed(307), "any other answer leaves it");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
