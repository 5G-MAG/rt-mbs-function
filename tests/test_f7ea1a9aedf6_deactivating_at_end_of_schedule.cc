/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: an ACTIVE Distribution Session is DEACTIVATING when the schedule of its Ingest Session ends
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

/* Case f7ea1a9aedf6, the end of the provisioned period of an Ingest Session. The MBSF took the Distribution Sessions from ACTIVE to INACTIVE at the end of the
 * last active period and deleted the Ingest Session after that, so that none of them was DEACTIVATING while the deactivation went on. And an Ingest Session whose
 * Distribution Session had been released after a severe error (RELEASED, which holds nothing at the MBSTF or the MB-SMF) was held back from the release for ever,
 * as every Distribution Session that was not NONE counted as one that was being released.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “an MBS Distribution Session in the ACTIVE state shall transition into the DEACTIVATNG state and the deactivation procedure described in steps 4a to 4d inclusive shall be followed.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “Once the deactivation procedure is complete, the expired MBS Distribution Session shall transition automatically to a state in which it is no longer provisioned.”
 *
 * expiry::deactivatesAtEnd() is the first: a Distribution Session that is ACTIVE when the schedule has no transition left and the Ingest Session has a last active
 * period is DEACTIVATING, and the announcement is withdrawn (step 4a), the MB-SMF is told it is not active, and the MBSTF is deactivated (step 4b). Its release at
 * the MBSTF and at the MB-SMF (steps 4c and 4d) and its removal are those of the release of the Ingest Session, which expiry::canBeReleased() lets go ahead
 * once nothing is outstanding. expiry::progress() is the second: a Distribution Session that has been released is not one that is being released. The reading of
 * the spelling DEACTIVATNG in the first quotation is that of DEACTIVATING, the name of the state. */

#include <chrono>
#include <cstdio>
#include <optional>
#include <vector>

#include "ExpiryRules.hh"

namespace expiry = com::fiveg_mag::ref_tools::mbsf::expiry;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

using TimePoint = std::chrono::system_clock::time_point;

int main(int, char *[])
{
    const TimePoint end(std::chrono::seconds(1000));

    /* An ACTIVE Distribution Session at the end of the schedule. */
    const bool ended = expiry::due(false, end);
    CHECK(expiry::deactivatesAtEnd(ended, true), "ACTIVE at the end of the schedule: it transitions to DEACTIVATING");
    CHECK(!expiry::deactivatesAtEnd(ended, false), "a Distribution Session that is not ACTIVE has nothing to deactivate");
    CHECK(!expiry::deactivatesAtEnd(expiry::due(true, end), true), "an end of one active period with another to come is not the end of the schedule");
    CHECK(!expiry::deactivatesAtEnd(expiry::due(false, std::nullopt), true), "an Ingest Session with no last active period has no end");
    CHECK(!expiry::deactivatesAtEnd(false, true), "while the schedule goes on it stays ACTIVE");

    /* A Distribution Session that has been released holds nothing, and does not hold the release of the Ingest Session back. */
    {
        const expiry::Progress settled(expiry::progress(true, false, false, false));
        CHECK(settled.provisioned && !settled.requestInFlight && !settled.releasing, "a running Distribution Session is not being released");
        const expiry::Progress under_way(expiry::progress(true, false, true, false));
        CHECK(under_way.releasing, "one that is being released or established is");
        const expiry::Progress released(expiry::progress(true, false, true, true));
        CHECK(!released.releasing, "one that has been released is not");
        CHECK(expiry::canBeReleased({settled, released}), "the Ingest Session can be released with a running one and a released one");
        CHECK(!expiry::canBeReleased({settled, under_way}), "and not while one is being released");
        const expiry::Progress waiting(expiry::progress(true, true, true, true));
        CHECK(waiting.requestInFlight && !expiry::canBeReleased({waiting}), "a request outstanding at the MBSTF still holds it back");
        const expiry::Progress creating(expiry::progress(false, false, false, false));
        CHECK(!expiry::canBeReleased({creating}), "and so does a Distribution Session that is still being created");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
