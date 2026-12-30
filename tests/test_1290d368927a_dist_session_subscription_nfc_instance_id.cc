/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the NF Instance ID of the MBSF in the status subscription it makes at the MBSTF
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
 * Case cedd15f84e3f:
 * TS 26.502 V19.6.0 clause 7.3.2.5: "Description: Invoked by MBSF on the MBSTF when it needs to monitor at least one event relevant to the MBS Distribution session. The MBSF may subscribe to multiple events in a subscription."
 */

/* Case 1290d368927a, the nfcInstanceId of the DistSessionSubscription that the MBSF, as the NF service consumer, makes with the creation of a Distribution
 * Session at the MBSTF.
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.10-1: “nfcInstanceId | NfInstanceId | C | 0..1 | NF Instance ID of the NF Service Consumer This IE shall be present, when the NF Instance ID is available. Write-Only: true”
 * TS 29.581 V19.3.0 Table 6.1.6.2.10-1: “notifyUri | Uri | M | 1 | URI where the NF service consumer requests to receive notifications. Write-Only: true”
 *
 * The NF Instance ID the MBSF has is its own, the one it registers at the NRF with, so distsessionsubscription::make() takes it as it stands. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <string>

#include "DistSessionSubscriptionRules.hh"
#include "openapi/model/CJson.hh"

using fiveg_mag_reftools::CJson;
namespace distsessionsubscription = com::fiveg_mag::ref_tools::mbsf::distsessionsubscription;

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
    const char *own_id = "0b8c1f2e-4a3d-11ef-9a1b-5f2d6c7e8a90";

    /* The MBSF has an NF Instance ID: the MBSTF is told it. */
    {
        CJson json(distsessionsubscription::make("http://mbsf.example:7777/nmbsf-notify/v1/notify", "ing-1/key-1", own_id)->toJSON(true));
        CHECK(string_of(json, "nfcInstanceId") == own_id, "the NF Instance ID of the MBSF is in the subscription as nfcInstanceId");
        CHECK(string_of(json, "notifyUri") == "http://mbsf.example:7777/nmbsf-notify/v1/notify", "notifyUri is the one given");
        CHECK(string_of(json, "notifyCorrelationId") == "ing-1/key-1", "notifyCorrelationId is the one given");
        CJson events(json.getObjectItemCaseSensitive("eventList"));
        CHECK(events.isArray() && events.arraySize() == 6, "cedd15f84e3f the six events of a Distribution Session are subscribed");
    }

    /* Available only when it is: with none the attribute is left out, it is not an empty string. */
    {
        CJson none(distsessionsubscription::make("http://mbsf.example:7777/n", "c", nullptr)->toJSON(true));
        CHECK(none.getObjectItemCaseSensitive("nfcInstanceId").isNull(), "with no NF Instance ID nfcInstanceId is left out");
        CJson empty(distsessionsubscription::make("http://mbsf.example:7777/n", "c", "")->toJSON(true));
        CHECK(empty.getObjectItemCaseSensitive("nfcInstanceId").isNull(), "an empty NF Instance ID is not sent as one");
        CHECK(string_of(none, "notifyUri") == "http://mbsf.example:7777/n", "the rest of the subscription is as it was");
    }

    /* No correlation id is none. */
    {
        CJson json(distsessionsubscription::make("http://mbsf.example:7777/n", "", own_id)->toJSON(true));
        CHECK(json.getObjectItemCaseSensitive("notifyCorrelationId").isNull(), "an empty correlation id is left out");
        CHECK(string_of(json, "nfcInstanceId") == own_id, "and the NF Instance ID is still there");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
