/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: DEACTIVATING on a severe error unit test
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

/* Covers the decisions in severeerror (SevereErrorHold.hh) that DistributionSessionInfo::processEvents() and UserDataIngSession take when the MBSTF
 * reports an error for a Distribution Session that is ACTIVE. The daemon needs a live Open5GS, so what is checked here is the decision, not the messages.
 *
 * Case fcb1b76192ac, the transition to DEACTIVATING. The MBSTF notifies the error:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “If the MBSTF encounters any error conditions when the MBS Distribution Session is in the ACTIVE state it shall notify the MBSF by invoking the MBS Distribution Session notification procedure defined by the Nmbstf service at reference point Nmb2 per clause 5.4.”
 *
 * and the MBSF decides on its severity:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “If the MBSF determines that the error is of such a severity that the MBS Distribution Session cannot continue, it shall transition to the DEACTIVATING state.”
 *
 * The specification leaves the judgement to the MBSF. The MBSF here judges a DATA_INGEST_FAILURE or a SERVICE_MANAGEMENT_FAILURE reported while its state
 * for the Distribution Session is ACTIVE to be severe. Those are the failure events of the MBSTF:
 *
 * TS 29.581 V19.3.0 Table 6.1.6.3.7-1: “MBSTF failed to ingest data from AF/AS”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.3.7-1: “MBS distribution session failed to start”
 *
 * A failure while the Distribution Session is not ACTIVE is the failure of its establishment, and that stays as it was:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “Any successfully reserved resources in the MBS System shall be released and the MBS Distribution Session shall return to the INACTIVE state.”
 *
 * Case 83c39c5dd2fe, step 4a. The Distribution Session that is DEACTIVATING, or INACTIVE after the failure, is not advertised:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “The MBSF shall stop advertising the MBS Distribution Session by means of an MBS User Service Announcement.”
 *
 * Case ea9d58513119, step 4b. The deactivation is what goes to the MBSTF, and the MBSTF keeps it for the rest of the active period:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “The MBSF shall inform the MBSTF of this state transition by invoking the MBS Distribution Session deactivation procedure on the Nmbstf service at reference point Nmb2 using the procedures defined in clause 5.4 of the present document.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “As a result, the MBSTF shall cease sending MBS data packets to the MB-UPF at reference point Nmb9.”
 *
 * The MBSF takes the state of a Distribution Session from the schedule of the Ingest Session, so a plain INACTIVE or DEACTIVATING would be put back to ACTIVE
 * by the next timer tick or update of the same active period, and the MBSTF would be told to send again. The error holds the Distribution Session back until
 * the schedule leaves ACTIVE, so the next active period starts as the specification says it does:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “3. At the provisioned start date–time of the parent MBS User Data Ingest Session (or immediately if the start date–time is in the past at the point of provisioning) the MBS Distribution Session shall transition into the ACTIVE state.”
 *
 * Steps 4c and 4d, the release in the MBSTF and at the MB-SMF, which end DEACTIVATING, are covered by test_80dfb60d20ab_09081d7e0aed_release_and_reestablish.cc.
 * What is simulated here is the decisions of the schedule, which end in INACTIVE once the deactivation has been issued, as they do once the release is done.
 */

#include <cstdio>
#include <string>

#include "SevereErrorHold.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::mbsf::DistSessionEventType;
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

/* What the daemon does with one Distribution Session, using only the decisions of severeerror, in the order the daemon takes them: _changeDistSessionState()
 * on every timer tick and update, and DistributionSessionInfo::processEvents() on an error report of the MBSTF. The schedule is that of an Ingest Session
 * with active periods, which gives the state of the moment whatever the Distribution Session is in, or of one that is always active, which gives the state
 * the Distribution Session itself has (the Application Provider's own, ACTIVE when it gave none). */
struct Session {
    bool always_active = false;
    severeerror::State schedule_now = DistSessionState::VAL_INACTIVE;
    severeerror::State info = DistSessionState::VAL_INACTIVE;           /* the state of the Distribution Session as the Application Provider sees it */
    severeerror::State last_requested = DistSessionState::VAL_INACTIVE; /* what was last sent to the MBSTF */
    bool hold = false;
    int sent_to_mbstf = 0;
    int sent_active_to_mbstf = 0;
    severeerror::State last_on_the_wire = DistSessionState::NO_VAL;

    severeerror::State schedule() const { return always_active ? info : schedule_now; }

    void send(severeerror::State state)
    {
        last_requested = state;
        last_on_the_wire = state;
        sent_to_mbstf++;
        if (state == DistSessionState::VAL_ACTIVE) sent_active_to_mbstf++;
    }

    /* the timer tick and every update: the state the schedule gives now */
    void tick(severeerror::State schedule_state)
    {
        schedule_now = schedule_state;
        if (hold && !severeerror::holdStillNeeded(schedule())) hold = false;
        const auto want = severeerror::effectiveState(schedule(), hold);
        if (want != last_requested) {
            info = want;
            send(want);
        }
    }

    /* the Application Provider of an Ingest Session that is always active asks for a state */
    void ask(severeerror::State state)
    {
        info = state;
        tick(state);
    }

    /* an error report of the MBSTF */
    void report(severeerror::Event event)
    {
        if (!severeerror::isSevere(event, info)) {
            info = DistSessionState::VAL_INACTIVE;   /* the existing behaviour: back to INACTIVE */
            return;
        }
        hold = true;
        info = severeerror::STATE_ON_SEVERE_ERROR;                       /* DEACTIVATING: 4a and 4b are carried out */
        send(severeerror::effectiveState(schedule(), hold));             /* 4b: the deactivation to the MBSTF */
        info = severeerror::STATE_ONCE_DEACTIVATION_ISSUED;              /* 4c and 4d done: INACTIVE (the release is not simulated here) */
    }
};

int main(int argc, char *argv[])
{
    using severeerror::isSevere;
    using severeerror::effectiveState;
    using severeerror::holdStillNeeded;
    using severeerror::holdReleasedByUpdate;
    using severeerror::advertised;
    const auto INACTIVE = DistSessionState::VAL_INACTIVE;
    const auto ESTABLISHED = DistSessionState::VAL_ESTABLISHED;
    const auto ACTIVE = DistSessionState::VAL_ACTIVE;
    const auto DEACTIVATING = DistSessionState::VAL_DEACTIVATING;
    const auto NO_VAL = DistSessionState::NO_VAL;
    const auto DATA_INGEST_FAILURE = DistSessionEventType::VAL_DATA_INGEST_FAILURE;
    const auto SERVICE_MANAGEMENT_FAILURE = DistSessionEventType::VAL_SERVICE_MANAGEMENT_FAILURE;

    /* fcb1b76192ac: a failure of the MBSTF in the ACTIVE state is of a severity that stops the session, and the state entered is DEACTIVATING. */
    check(isSevere(DATA_INGEST_FAILURE, ACTIVE),
          "fcb1b76192ac a DATA_INGEST_FAILURE reported while the Distribution Session is ACTIVE is severe");
    check(isSevere(SERVICE_MANAGEMENT_FAILURE, ACTIVE),
          "fcb1b76192ac a SERVICE_MANAGEMENT_FAILURE reported while the Distribution Session is ACTIVE is severe");
    check(severeerror::STATE_ON_SEVERE_ERROR == DEACTIVATING,
          "fcb1b76192ac the state the MBSF transitions to on a severe error is DEACTIVATING");

    /* Not ACTIVE: the failure of the establishment, which keeps its behaviour (return to INACTIVE). */
    bool never_severe_when_not_active = true;
    for (auto state : {INACTIVE, ESTABLISHED, DEACTIVATING, NO_VAL}) {
        if (isSevere(DATA_INGEST_FAILURE, state) || isSevere(SERVICE_MANAGEMENT_FAILURE, state)) never_severe_when_not_active = false;
    }
    check(never_severe_when_not_active,
          "fcb1b76192ac a failure reported while the Distribution Session is INACTIVE, ESTABLISHED, DEACTIVATING or without state is not severe");

    /* Only the two failures count. The other events of the MBSTF are not errors. */
    bool other_events_not_severe = true;
    for (auto event : {DistSessionEventType::NO_VAL, DistSessionEventType::VAL_SESSION_DEACTIVATED, DistSessionEventType::VAL_SESSION_ACTIVATED,
                       DistSessionEventType::VAL_DATA_INGEST_SESSION_ESTABLISHED, DistSessionEventType::VAL_DATA_INGEST_SESSION_TERMINATED}) {
        if (isSevere(event, ACTIVE)) other_events_not_severe = false;
    }
    check(other_events_not_severe,
          "fcb1b76192ac SESSION_ACTIVATED, SESSION_DEACTIVATED, DATA_INGEST_SESSION_ESTABLISHED and DATA_INGEST_SESSION_TERMINATED are not severe errors");

    /* ea9d58513119: what goes to the MBSTF is INACTIVE (the deactivation), whatever the schedule says for the rest of the active period. */
    check(effectiveState(ACTIVE, true) == INACTIVE,
          "ea9d58513119 a Distribution Session held back by a severe error is sent to the MBSTF as INACTIVE while the schedule says ACTIVE");
    check(effectiveState(ACTIVE, false) == ACTIVE,
          "ea9d58513119 a Distribution Session that is not held back is sent as the schedule says, ACTIVE");
    check(effectiveState(DEACTIVATING, true) == INACTIVE,
          "ea9d58513119 a hold also turns the DEACTIVATING that an always active Ingest Session reads back from the Distribution Session into INACTIVE on the wire");
    check(effectiveState(ESTABLISHED, true) == ESTABLISHED && effectiveState(INACTIVE, true) == INACTIVE && effectiveState(NO_VAL, true) == NO_VAL,
          "ea9d58513119 the hold changes nothing else, the other states are as the schedule gives them");
    check(effectiveState(ESTABLISHED, false) == ESTABLISHED && effectiveState(INACTIVE, false) == INACTIVE,
          "ea9d58513119 without a hold the schedule's states are not changed");

    /* The hold lasts while the schedule says ACTIVE and ends when it leaves ACTIVE. */
    check(holdStillNeeded(ACTIVE) && holdStillNeeded(DEACTIVATING),
          "ea9d58513119 the hold is still needed while the schedule says ACTIVE, or reads DEACTIVATING while the deactivation is carried out");
    check(!holdStillNeeded(INACTIVE) && !holdStillNeeded(ESTABLISHED) && !holdStillNeeded(NO_VAL),
          "ea9d58513119 the hold is released as soon as the schedule leaves ACTIVE, so the next active period starts fresh");

    /* The Application Provider's own update of the state replaces the MBSF's decision. */
    check(holdReleasedByUpdate(ACTIVE, INACTIVE),
          "ea9d58513119 an update that asks for ACTIVE while the stored state is INACTIVE releases the hold");
    check(!holdReleasedByUpdate(INACTIVE, INACTIVE),
          "ea9d58513119 an update that repeats the stored state INACTIVE does not release the hold");
    check(!holdReleasedByUpdate(NO_VAL, INACTIVE),
          "ea9d58513119 an update that gives no state does not release the hold");

    /* The state leaves DEACTIVATING without waiting for an answer of the MBSTF. */
    check(severeerror::STATE_ONCE_DEACTIVATION_ISSUED == INACTIVE,
          "ea9d58513119 the state is INACTIVE once the deactivation has been sent, it does not wait for the answer of the MBSTF");
    check(severeerror::STATE_ONCE_DEACTIVATION_ISSUED == effectiveState(ACTIVE, true),
          "ea9d58513119 the state after the deactivation is the state the schedule is held at, so no tick or update has more to send");

    /* 83c39c5dd2fe: the Distribution Session that failed is left out of the announcement, the others stay. */
    check(advertised(ACTIVE, false) && advertised(ESTABLISHED, false),
          "83c39c5dd2fe a Distribution Session that is ESTABLISHED or ACTIVE and not held back is advertised");
    check(!advertised(ACTIVE, true) && !advertised(ESTABLISHED, true),
          "83c39c5dd2fe a Distribution Session held back by a severe error is not advertised, whatever its state is");
    check(!advertised(DEACTIVATING, false) && !advertised(INACTIVE, false) && !advertised(NO_VAL, false),
          "83c39c5dd2fe a Distribution Session that is DEACTIVATING, INACTIVE or without state is not advertised");

    /* The whole course of one active period with a failure in it, as the daemon takes it. */
    {
        Session s;
        s.tick(INACTIVE);
        s.tick(ESTABLISHED);
        s.tick(ACTIVE);
        check(s.info == ACTIVE && s.last_requested == ACTIVE && s.sent_active_to_mbstf == 1,
              "ea9d58513119 the Distribution Session is ACTIVE and the MBSTF is sent ACTIVE once, when the active period starts");

        s.report(DATA_INGEST_FAILURE);
        check(s.hold && s.info == INACTIVE && s.last_requested == INACTIVE,
              "fcb1b76192ac after a DATA_INGEST_FAILURE in the active period the Distribution Session is held back and INACTIVE, and the MBSTF is sent INACTIVE");

        const int sent = s.sent_to_mbstf;
        s.tick(ACTIVE);
        s.tick(ACTIVE);
        s.tick(ACTIVE);
        check(s.info == INACTIVE && s.sent_to_mbstf == sent && s.sent_active_to_mbstf == 1 && s.hold,
              "ea9d58513119 further ticks and updates of the same active period do not activate it again, nothing more is sent, the MBSTF stays ceased");

        s.tick(INACTIVE);
        check(!s.hold && s.info == INACTIVE && s.sent_to_mbstf == sent,
              "ea9d58513119 when the schedule leaves ACTIVE the hold is released, with nothing to send as the MBSTF already has INACTIVE");

        s.tick(ESTABLISHED);
        s.tick(ACTIVE);
        check(s.info == ACTIVE && s.sent_active_to_mbstf == 2,
              "ea9d58513119 the next active period starts as the schedule says: ESTABLISHED, then ACTIVE sent to the MBSTF again");
    }

    /* The same with a SERVICE_MANAGEMENT_FAILURE, and with an update that asks for ACTIVE in the same active period. */
    {
        Session s;
        s.tick(ACTIVE);
        s.report(SERVICE_MANAGEMENT_FAILURE);
        check(s.hold && s.info == INACTIVE,
              "fcb1b76192ac after a SERVICE_MANAGEMENT_FAILURE in the active period the Distribution Session is held back and INACTIVE");
        if (holdReleasedByUpdate(ACTIVE, s.info)) s.hold = false;
        s.tick(ACTIVE);
        check(s.info == ACTIVE && s.sent_active_to_mbstf == 2,
              "ea9d58513119 the Application Provider that asks for ACTIVE again after the failure gets it, the MBSF does not keep the decision against it");
    }

    /* An Ingest Session that is always active takes the state from the Distribution Session itself, which the deactivation passes through DEACTIVATING. */
    {
        Session s;
        s.always_active = true;
        s.ask(ACTIVE);
        s.report(DATA_INGEST_FAILURE);
        check(s.info == INACTIVE && s.last_on_the_wire == INACTIVE && s.hold,
              "ea9d58513119 an always active Distribution Session that fails is sent INACTIVE to the MBSTF, not DEACTIVATING, and is INACTIVE");
        const int sent = s.sent_to_mbstf;
        s.tick(INACTIVE);
        check(!s.hold && s.info == INACTIVE && s.sent_to_mbstf == sent,
              "ea9d58513119 an always active Distribution Session stays INACTIVE after the failure until the Application Provider asks for ACTIVE");
        s.ask(ACTIVE);
        check(s.info == ACTIVE && s.last_on_the_wire == ACTIVE,
              "ea9d58513119 and it is sent ACTIVE when the Application Provider asks for it");
    }

    /* 0a9ffbcf9e93: the MBSF rescinds the MBS User Service Announcement of a Distribution Session in the middle of its active period, for an operational
     * reason, the severe error that the MBSTF reports (UserDataIngSession::stopAdvertisingAfterSevereError() clears the announcement and its URL and
     * rebuilds or withdraws the bundle by the decision advertised()). It announces the Distribution Session again when the next active period starts.
     *
     * TS 26.502 V19.6.0 clause 5.4: “The MBSF may rescind an MBS User Service Announcement at any time for operational reasons.”
     */
    {
        Session s;
        s.tick(ESTABLISHED);
        s.tick(ACTIVE);
        check(advertised(s.info, s.hold),
              "0a9ffbcf9e93 the ACTIVE Distribution Session of an active period is advertised in the MBS User Service Announcement");
        s.report(DATA_INGEST_FAILURE);
        check(!advertised(s.info, s.hold),
              "0a9ffbcf9e93 the announcement is rescinded when the MBSTF reports the error, with the active period still running");
        s.tick(ACTIVE);
        check(!advertised(s.info, s.hold) && !advertised(ESTABLISHED, s.hold) && !advertised(ACTIVE, s.hold),
              "0a9ffbcf9e93 and it stays rescinded for the rest of the active period, whatever state the schedule gives");
        s.tick(INACTIVE);
        s.tick(ESTABLISHED);
        check(advertised(s.info, s.hold),
              "0a9ffbcf9e93 the Distribution Session is advertised again when the next active period begins");
    }

    /* A failure while not ACTIVE is the failure of the establishment: back to INACTIVE, no hold, as before. */
    {
        Session s;
        s.tick(ESTABLISHED);
        s.report(DATA_INGEST_FAILURE);
        check(!s.hold && s.info == INACTIVE,
              "fcb1b76192ac a failure while ESTABLISHED returns the Distribution Session to INACTIVE and holds nothing back");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
