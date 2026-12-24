/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the expiry time that the MBSF suggests in the StatusSubscribe to the MBSTF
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

/* Case 04e4b002ceaf, the optional content of the StatusSubscribe request that the MBSF makes.
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: “an expiry time suggested by the NF Service Consumer, representing the time span during which the subscription is desired to be kept active; and”
 *
 * TS 29.581 V19.3.0 clause 5.2.2.6.2: “Notification Correlation ID;”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.10-1: “When present in the subscription creation request, it shall indicate the time up to which the subscription is desired to be kept active and after which the subscribed events shall stop generating notifications.”
 *
 * The MBSF wants the notifications of a Distribution Session for as long as its Ingest Session is provisioned, so it suggests the end of the schedule of the Ingest
 * Session; with no end, or one that has passed, it suggests none. The Notification Correlation ID was sent already, and stays. */

#include <chrono>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "DistSessionSubscriptionRules.hh"
#include "MbstfStatusSubscriptionRules.hh"
#include "openapi/model/CJson.hh"
#include "utilities.hh"

using fiveg_mag_reftools::CJson;
namespace distsessionsubscription = com::fiveg_mag::ref_tools::mbsf::distsessionsubscription;
namespace mbstfstatussubscription = com::fiveg_mag::ref_tools::mbsf::mbstfstatussubscription;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string string_of(const CJson &json, const char *name)
{
    CJson member(json.getObjectItemCaseSensitive(name));
    return member.isString() ? std::string(member) : std::string("<not a string>");
}

int main(int, char *[])
{
    using clock = std::chrono::system_clock;
    const clock::time_point now(std::chrono::floor<std::chrono::seconds>(clock::now()));
    const clock::time_point end(now + std::chrono::hours(2));

    /* the end of the schedule is the time suggested */
    {
        const std::optional<std::string> suggested(mbstfstatussubscription::suggestedExpiryTime(end, now));
        CHECK(suggested.has_value(), "an Ingest Session whose schedule ends later has a time suggested");
        CHECK(suggested && *suggested == com::fiveg_mag::ref_tools::mbsf::time_point_to_iso8601_utc_str(end), "which is the end of the schedule");
    }
    /* none when there is no end, or it has passed */
    CHECK(!mbstfstatussubscription::suggestedExpiryTime(std::nullopt, now), "a schedule with no end has none suggested");
    CHECK(!mbstfstatussubscription::suggestedExpiryTime(now, now), "nor does one that ends now");
    CHECK(!mbstfstatussubscription::suggestedExpiryTime(now - std::chrono::minutes(1), now), "nor one that has ended");

    /* the subscription of the StatusSubscribe carries the time and the correlation id */
    {
        const std::optional<std::string> suggested(mbstfstatussubscription::suggestedExpiryTime(end, now));
        CJson json(distsessionsubscription::make("http://mbsf.example:7777/n", "ing-1/key-1", nullptr, suggested)->toJSON(true));
        CHECK(string_of(json, "expiryTime") == *suggested, "the subscription has the expiryTime suggested");
        CHECK(string_of(json, "notifyCorrelationId") == "ing-1/key-1", "and the notifyCorrelationId");
        const std::string content(mbstfstatussubscription::requestContent(distsessionsubscription::make("http://mbsf.example:7777/n", "ing-1/key-1", nullptr, suggested)));
        CHECK(content.find("\"expiryTime\"") != std::string::npos && content.find("\"notifyCorrelationId\"") != std::string::npos,
              "the StatusSubscribe content holds both");
    }
    /* no time suggested, no attribute */
    {
        CJson json(distsessionsubscription::make("http://mbsf.example:7777/n", "c", nullptr)->toJSON(true));
        CHECK(json.getObjectItemCaseSensitive("expiryTime").isNull(), "with none suggested the expiryTime is left out");
        CJson empty(distsessionsubscription::make("http://mbsf.example:7777/n", "c", nullptr, std::string(""))->toJSON(true));
        CHECK(empty.getObjectItemCaseSensitive("expiryTime").isNull(), "and an empty one is not sent");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
