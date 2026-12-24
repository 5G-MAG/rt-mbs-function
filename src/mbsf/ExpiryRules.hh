#ifndef _MBS_F_EXPIRY_RULES_HH_
#define _MBS_F_EXPIRY_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the expiry of an MBS User Data Ingest Session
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

#include <chrono>
#include <optional>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** When an MBS User Data Ingest Session that has active periods comes to an end, and when its release can go ahead.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS. UserDataIngSession applies them at the timer tick of the end of its schedule.
 */
namespace expiry {

/** Whether the Ingest Session is due for release: its schedule has no transition left and it has a last active period.
 *
 * @p has_next_transition whether the schedule still has a transition to make; @p last_period_end the end of the last time period of actPeriods, absent for an
 * Ingest Session that is active until further notice or by a repetition rule, which has no end.
 * Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.2.2.
 */
inline bool due(bool has_next_transition, const std::optional<std::chrono::system_clock::time_point> &last_period_end)
{
    return !has_next_transition && last_period_end.has_value();
}

/** Whether a Distribution Session transitions to DEACTIVATING at the tick of the end of the schedule: it is ACTIVE, and the Ingest Session is due for release.
 *
 * @p schedule_ended the result of due() for the Ingest Session; @p active the Distribution Session is ACTIVE.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1.
 */
inline bool deactivatesAtEnd(bool schedule_ended, bool active)
{
    return schedule_ended && active;
}

/** Whether a Distribution Session is deactivated before it is released because the Application Provider destroys it, or its Ingest Session, earlier than the end of
 * the schedule: it is ACTIVE, no release or establishment is under way for it (one that is has its own deactivation), and the MBSTF holds it.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1.
 */
inline bool deactivatesBeforeRemoval(bool active, bool release_idle, bool at_mbstf)
{
    return active && release_idle && at_mbstf;
}

/** Where a Distribution Session of the Ingest Session stands. */
struct Progress {
    bool provisioned;       /* the MB-SMF and the MBSTF have answered its creation */
    bool requestInFlight;   /* a request to the MBSTF for it has not ended */
    bool releasing;         /* it is being released or established again */
};

/** The standing of a Distribution Session. A Distribution Session that has been released (INACTIVE, with nothing at the MBSTF or at the MB-SMF, as after a severe
 * error) is not one that is being released or established, so it does not hold the release of the Ingest Session back.
 *
 * @p release_active the release cycle of the Distribution Session is not idle; @p released it has run to its end and the Distribution Session is waiting.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1.
 */
inline Progress progress(bool provisioned, bool request_in_flight, bool release_active, bool released)
{
    return Progress{provisioned, request_in_flight, release_active && !released};
}

/** Whether the release of the Ingest Session can go ahead: none of its Distribution Sessions is still being created, has a request outstanding at the MBSTF,
 * or is being released or established, so that nothing is deleted under an answer that is still to come.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1.
 */
inline bool canBeReleased(const std::vector<Progress> &distribution_sessions)
{
    for (const auto &progress : distribution_sessions) {
        if (!progress.provisioned || progress.requestInFlight || progress.releasing) return false;
    }
    return true;
}

} // namespace expiry

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_EXPIRY_RULES_HH_ */
