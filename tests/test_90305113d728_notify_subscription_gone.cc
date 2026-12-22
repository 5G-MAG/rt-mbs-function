/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the answer of a notification receiver that has no such subscription, unit test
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

/* Covers notifyoutcome::classify(), which says what the answer of the notification receiver of an MBS User Data Ingest Session Status Subscription (the
 * notifUri) means for the subscription. The MBSF took every answer outside 2xx to be a failed delivery, tried the same notification once more and kept
 * the subscription, so a receiver that had said that it holds no such subscription was notified for as long as the Ingest Session lived. The handler needs
 * a live Open5GS and is not run by the test: what it does with the subscription is a function of the status and the content of the answer, and classify()
 * is that function.
 *
 * Case 90305113d728 (ProjectTrackers card 612), the notifications of the Nmbsf_MBSUserDataIngestSession API. TS 29.580 V19.6.0 table 6.2.5.2.3.1-2 gives the
 * answers of the receiver (204, 307, 308 and the mandatory error codes of TS 29.500) and says nothing of what the producer does with its subscription, so the
 * rule is that of TS 29.500, which applies unless an API specifies otherwise.
 *
 * TS 29.500 V19.7.1 clause 6.2.3: “An NF Service Producer that sends a notification request should consider that the subscription is no longer valid and terminate the subscription, if it receives any of the following response codes and application errors:”
 *
 * TS 29.500 V19.7.1 clause 6.2.3: “- "400 Bad Request" with the application error "RESOURCE_CONTEXT_NOT_FOUND"; or”
 *
 * TS 29.500 V19.7.1 clause 6.2.3: “- "404 Not Found" with the application error "SUBSCRIPTION_NOT_FOUND".”
 *
 * The other 404 answers are left to the retry that was there: TS 29.500 says only that the producer "may" terminate on them.
 *
 * TS 29.500 V19.7.1 clause 6.2.3: “An NF Service Producer should not keep on sending notification requests to an NF service consumer and may consider that the subscription is no longer valid and terminate the subscription, if it receives one or more "404 Not Found" responses without application errors or with other application errors.”
 */

#include "NotificationOutcome.hh"

#include <cstdio>
#include <cstring>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using notifyoutcome::Outcome;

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

static Outcome outcome(int status, const std::string &content)
{
    return notifyoutcome::classify(status, content.empty() ? nullptr : content.c_str(), content.size());
}

static std::string problem(int status, const std::string &cause)
{
    return "{\"title\":\"x\",\"status\":" + std::to_string(status) + ",\"cause\":\"" + cause + "\"}";
}

int main()
{
    check(outcome(404, problem(404, "SUBSCRIPTION_NOT_FOUND")) == Outcome::SUBSCRIPTION_GONE,
          "90305113d728 404 with the application error SUBSCRIPTION_NOT_FOUND ends the subscription");
    check(outcome(400, problem(400, "RESOURCE_CONTEXT_NOT_FOUND")) == Outcome::SUBSCRIPTION_GONE,
          "90305113d728 400 with the application error RESOURCE_CONTEXT_NOT_FOUND ends the subscription");

    check(outcome(204, "") == Outcome::DELIVERED, "90305113d728 204 is a delivered notification");
    check(outcome(200, "") == Outcome::DELIVERED, "90305113d728 any 2xx is a delivered notification");

    /* The codes of the two rules with another cause, or with none, are not the receiver saying that it has no such subscription. */
    check(outcome(404, "") == Outcome::FAILED, "90305113d728 404 without a body leaves the subscription (the producer may end it, and does not)");
    check(outcome(404, problem(404, "CONTEXT_NOT_FOUND")) == Outcome::FAILED, "90305113d728 404 with another application error leaves the subscription");
    check(outcome(400, problem(400, "SUBSCRIPTION_NOT_FOUND")) == Outcome::FAILED, "90305113d728 400 with SUBSCRIPTION_NOT_FOUND is not one of the two answers");
    check(outcome(404, problem(404, "RESOURCE_CONTEXT_NOT_FOUND")) == Outcome::FAILED, "90305113d728 404 with RESOURCE_CONTEXT_NOT_FOUND is not one of the two answers");
    check(outcome(400, problem(400, "INVALID_MSG_FORMAT")) == Outcome::FAILED, "90305113d728 400 with another application error leaves the subscription");
    check(outcome(503, problem(503, "SUBSCRIPTION_NOT_FOUND")) == Outcome::FAILED, "90305113d728 the cause does not matter for a status that is neither 400 nor 404");
    check(outcome(500, "") == Outcome::FAILED, "90305113d728 500 is a failed delivery");
    check(outcome(307, "") == Outcome::FAILED, "90305113d728 307 is not a delivered notification (redirects are not followed)");

    /* A body that is not a ProblemDetails is no cause. */
    check(outcome(404, "not json") == Outcome::FAILED, "90305113d728 404 with a body that is not JSON leaves the subscription");
    check(outcome(404, "[]") == Outcome::FAILED, "90305113d728 404 with a JSON array leaves the subscription");
    check(outcome(404, "{\"cause\":7}") == Outcome::FAILED, "90305113d728 404 with a cause that is not a string leaves the subscription");
    check(outcome(404, "{\"title\":\"x\"}") == Outcome::FAILED, "90305113d728 404 with a ProblemDetails without a cause leaves the subscription");
    check(notifyoutcome::classify(404, nullptr, 0) == Outcome::FAILED, "90305113d728 404 with no content at all leaves the subscription");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
