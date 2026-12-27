/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the expiry of an MBS User Data Ingest Session at the end of its last active period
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

/* Cases 2b5559a1375d, e9c637c989dd and f7ea1a9aedf6, what becomes of an MBS User Data Ingest Session, and with it its MBS Distribution Sessions, when the
 * active periods the Application Provider gave are over.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “If the provisioned end date–time of the parent MBS User Data Ingest Session is in the past, the MBS Distribution Session shall immediately expire and shall transition to a state in which it is no longer provisioned.”
 * TS 26.502 V19.6.0 clause 4.6.1: “At the provisioned end date–time of the parent MBS User Data Ingest Session (or immediately if the MBS Distribution Session or its parent MBS User Data Ingest Session are destroyed by the MBS Application Provider earlier than the provisioned end date–time) an MBS Distribution Session in the ACTIVE state shall transition into the DEACTIVATNG state and the deactivation procedure described in steps 4a to 4d inclusive shall be followed.”
 * TS 26.502 V19.6.0 clause 4.6.1: “Once the deactivation procedure is complete, the expired MBS Distribution Session shall transition automatically to a state in which it is no longer provisioned.”
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: “If the active period(s) of the MBS User Data Ingest Session is/are provided using the "actPeriods" attribute, then at the end of the last time period provided within the "actPeriods" attribute, the MBS User Data Ingest Session is automatically released and deleted by the MBSF.”
 *
 * The state model has no state for a Distribution Session that is no longer provisioned, so the stage 3 statement is what says what that is: the Ingest Session
 * is released and deleted by the MBSF, as when the Application Provider deletes it, which follows steps 4a to 4d (the announcement goes with the Ingest Session,
 * the MBSTF is deactivated at the end of the period and the Distribution Session released there, and the resources at the MB-SMF are released). The statement
 * is for actPeriods; active periods that repeat by a rule never come to an end, and an Ingest Session without active periods is active until further notice.
 *
 * Release has to wait for the creation of the Distribution Sessions to be over and for the MBSTF to have nothing outstanding for them, or the Ingest Session
 * would be deleted under a create that is still being answered; these are the rules of expiry::canBeReleased() and of expiry::due(), which
 * UserDataIngSession applies at the timer tick of the end of its schedule. */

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

    /* When the end of the schedule is a release. */
    CHECK(expiry::due(false, end), "no transition left and a last period: the Ingest Session is due for release");
    CHECK(!expiry::due(true, end), "a transition is still to come: it is not due");
    CHECK(!expiry::due(false, std::nullopt), "no last period, active until further notice or by a repetition rule: it never is");
    CHECK(!expiry::due(true, std::nullopt), "no last period and a transition to come: it is not due");

    /* When the release can go ahead. */
    {
        std::vector<expiry::Progress> none;
        CHECK(expiry::canBeReleased(none), "no Distribution Session to wait for");

        std::vector<expiry::Progress> settled{{true, false, false}, {true, false, false}};
        CHECK(expiry::canBeReleased(settled), "every Distribution Session is created and nothing is outstanding");

        std::vector<expiry::Progress> creating{{true, false, false}, {false, false, false}};
        CHECK(!expiry::canBeReleased(creating), "one Distribution Session is still being created");

        std::vector<expiry::Progress> in_flight{{true, true, false}};
        CHECK(!expiry::canBeReleased(in_flight), "a request to the MBSTF for a Distribution Session has not ended");

        std::vector<expiry::Progress> releasing{{true, false, true}};
        CHECK(!expiry::canBeReleased(releasing), "a Distribution Session is being released or established");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
