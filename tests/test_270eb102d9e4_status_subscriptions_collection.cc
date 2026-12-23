/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the collection of the status subscriptions lists the active ones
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

/* Case 270eb102d9e4, the GET of the collection of MBS User Data Ingest Session Status Subscriptions.
 *
 * TS 29.580 V19.6.0 clause 6.2.3.4.3.1: “The GET method allows an NF service consumer (e.g. AF, NEF) to retrieve all the active MBS User Data Ingest Session Status Subscriptions managed by the MBSF.”
 *
 * A subscription whose Ingest Session was deleted stayed in the MBSF until a request named it, so the collection listed subscriptions that are no longer active
 * and whose own resource answers 404. statsubsccollection::inactive() names the ones to take out of the collection, from the answer of the subscription to
 * whether its Ingest Session is still there. */

#include <cstdio>
#include <map>
#include <memory>
#include <string>

#include "StatSubscCollectionRules.hh"

namespace statsubsccollection = com::fiveg_mag::ref_tools::mbsf::statsubsccollection;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

struct FakeSubscription {
    bool ingestSessionIsThere;
    bool hasIngestSession() const { return ingestSessionIsThere; }
};

int main()
{
    std::map<std::string, std::shared_ptr<FakeSubscription>> subscriptions;
    const auto has_session = [](const FakeSubscription &subscription) { return subscription.hasIngestSession(); };

    CHECK(statsubsccollection::inactive(subscriptions, has_session).empty(), "an empty collection has nothing to take out");

    subscriptions["s1"] = std::make_shared<FakeSubscription>(FakeSubscription{true});
    subscriptions["s2"] = std::make_shared<FakeSubscription>(FakeSubscription{true});
    CHECK(statsubsccollection::inactive(subscriptions, has_session).empty(), "270eb102d9e4 subscriptions whose Ingest Session is there are all listed");

    subscriptions["s3"] = std::make_shared<FakeSubscription>(FakeSubscription{false});
    {
        const auto gone = statsubsccollection::inactive(subscriptions, has_session);
        CHECK(gone.size() == 1 && gone.front() == "s3", "270eb102d9e4 the subscription whose Ingest Session is gone is the one taken out");
    }

    subscriptions["s1"]->ingestSessionIsThere = false;
    {
        const auto gone = statsubsccollection::inactive(subscriptions, has_session);
        CHECK(gone.size() == 2 && gone[0] == "s1" && gone[1] == "s3", "a subscription whose Ingest Session goes later is taken out then");
    }

    subscriptions["s4"] = nullptr;
    CHECK(statsubsccollection::inactive(subscriptions, has_session).size() == 2, "an empty entry is not named");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
