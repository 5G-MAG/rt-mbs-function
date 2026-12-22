/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: activity status reported to the MB-SMF unit test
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

/* Covers mbsmfactivity::activityStatus(), the activity status the MBSF reports to the MB-SMF for a Distribution Session, which
 * sendMbsmfActivityStatus() sends on every change of state and populate_mb_smf_mbs_session() puts in the create and the update of the MBS Session.
 *
 * Case 82f25ab88c57. A Distribution Session is ESTABLISHED for actPeriodEstablishedStateDuration before its active period starts (a UE that uses
 * power saving wakes up at the scheduled activation time, not before), so reporting ACTIVE for ESTABLISHED would have the MB-SMF activate a multicast
 * MBS Session, and page, before that time:
 *
 * TS 23.247 V19.3.0 clause 6.16: “If the AF sends data using an multicast MBS Session at a scheduled activation time, it shall first activate the multicast MBS Session at that scheduled activation time.”
 *
 * The text is about a multicast MBS Session, so what the MBSF reports for a broadcast MBS Session is left as it was.
 */

#include <cstdio>
#include <string>

#include "MbsmfActivityStatus.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::mbsf::DistSessionState;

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

int main(int argc, char *argv[])
{
    using mbsmfactivity::activityStatus;
    const auto MULTICAST = MBS_SERVICE_TYPE_MULTICAST;
    const auto BROADCAST = MBS_SERVICE_TYPE_BROADCAST;

    /* A multicast MBS Session is reported ACTIVE only while the Distribution Session is ACTIVE. */
    check(activityStatus(MULTICAST, DistSessionState::VAL_ACTIVE) == MBS_SESSION_ACTIVITY_STATUS_ACTIVE,
          "82f25ab88c57 a multicast Distribution Session that is ACTIVE is reported ACTIVE");
    check(activityStatus(MULTICAST, DistSessionState::VAL_ESTABLISHED) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a multicast Distribution Session that is ESTABLISHED is reported INACTIVE, not activated before its time");
    check(activityStatus(MULTICAST, DistSessionState::VAL_INACTIVE) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a multicast Distribution Session that is INACTIVE is reported INACTIVE");
    check(activityStatus(MULTICAST, DistSessionState::VAL_DEACTIVATING) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a multicast Distribution Session that is DEACTIVATING is reported INACTIVE");

    /* The move from ESTABLISHED to ACTIVE at the start of the active period changes what is reported, so the MB-SMF is sent an update then. */
    check(activityStatus(MULTICAST, DistSessionState::VAL_ESTABLISHED) != activityStatus(MULTICAST, DistSessionState::VAL_ACTIVE),
          "82f25ab88c57 a multicast Distribution Session going from ESTABLISHED to ACTIVE changes the status reported, so it is sent to the MB-SMF");

    /* A broadcast MBS Session is reported as it was: ACTIVE and ESTABLISHED both ACTIVE. */
    check(activityStatus(BROADCAST, DistSessionState::VAL_ACTIVE) == MBS_SESSION_ACTIVITY_STATUS_ACTIVE,
          "82f25ab88c57 a broadcast Distribution Session that is ACTIVE is reported ACTIVE as before");
    check(activityStatus(BROADCAST, DistSessionState::VAL_ESTABLISHED) == MBS_SESSION_ACTIVITY_STATUS_ACTIVE,
          "82f25ab88c57 a broadcast Distribution Session that is ESTABLISHED is reported ACTIVE as before");
    check(activityStatus(BROADCAST, DistSessionState::VAL_INACTIVE) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a broadcast Distribution Session that is INACTIVE is reported INACTIVE as before");
    check(activityStatus(BROADCAST, DistSessionState::VAL_DEACTIVATING) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a broadcast Distribution Session that is DEACTIVATING is reported INACTIVE as before");

    /* A state with no value reads as not active, for either type. */
    check(activityStatus(MULTICAST, DistSessionState::NO_VAL) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE &&
              activityStatus(BROADCAST, DistSessionState::NO_VAL) == MBS_SESSION_ACTIVITY_STATUS_INACTIVE,
          "82f25ab88c57 a Distribution Session with no state is reported INACTIVE, multicast or broadcast");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
