#ifndef _MBS_F_TMGI_ALLOCATION_RULES_HH_
#define _MBS_F_TMGI_ALLOCATION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the TMGI of a Distribution Session allocated with Nmbsmf_TMGI_Allocate before its MBS Session is created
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
#include <string>

#include "common.hh"
#include "TmgiRelease.hh"

MBSF_NAMESPACE_START

/** The two ways to give an MBS Distribution Session the TMGI it needs when the MBS Application Provider nominated no MBS Session ID.
 *
 * TS 29.580 V19.6.0 clause 5.3.2.2.2 has the MBSF request the TMGI as part of the creation of the MBS Session at the MB-SMF, which is the default here
 * (WITH_SESSION). TS 26.502 V19.6.0 clause 5.3 step 6 has the MBSF allocate it before, with the Nmbsmf_TMGI_Allocate service operation, and then create the
 * MBS Session with it in step 7 (FIRST). The two clauses are not worded to agree, and each is followed by the deployments that choose it, so the choice is
 * the operator's (mbsf.tmgiAllocation).
 *
 * Pure functions on the values they are given, so that the choice can be exercised without a live Open5GS.
 */
namespace tmgiallocation {

enum class Mode {
    WITH_SESSION,
    FIRST
};

/** The mode named by the configuration value "withSession" or "first", nothing for any other value. */
inline std::optional<Mode> parseMode(const std::string &value)
{
    if (value == "withSession") return Mode::WITH_SESSION;
    if (value == "first") return Mode::FIRST;
    return std::nullopt;
}

/** Whether the MBSF allocates the TMGI with Nmbsmf_TMGI_Allocate before it creates the MBS Session of a Distribution Session.
 *
 * @param mode                    The configured mode.
 * @param mbs_session_id_nominated The MBS Application Provider nominated an MBS Session ID for the Distribution Session in its creation.
 *
 * The step is for a Distribution Session that has no MBS Session ID, whatever the mode. A location dependent session that nominated an SSM address keeps the
 * TMGI request of its MBS Session creation, as the TMGI is not its identifier then.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 5.3.
 */
inline bool allocateFirst(Mode mode, bool mbs_session_id_nominated)
{
    return mode == Mode::FIRST && !mbs_session_id_nominated;
}

/** How long the MBSF waits for the MB-SMF to answer an Nmbsmf_TMGI_Allocate request that it made before an MBS Session, given the time that the SBI client
 * waits for any answer. The service consumer library reports the time out of the request itself, and an error answer to the allocation of a new TMGI it
 * does not report at all, so the MBSF stops waiting a little after the client does.
 */
inline std::chrono::microseconds answerLimit(std::chrono::microseconds client_wait)
{
    return client_wait + std::chrono::seconds(2);
}

/** Whether the MB-SMF is overdue with its answer to the allocation requested at @p requested. */
inline bool overdue(const std::chrono::steady_clock::time_point &requested, const std::chrono::steady_clock::time_point &now,
                    std::chrono::microseconds limit)
{
    return now - requested >= limit;
}

/** Whether the MBSF gives the TMGI it allocated back to the MB-SMF when it drops its MBS Session.
 *
 * @param allocated_first     The TMGI is the one that the MBSF allocated before the MBS Session.
 * @param created_at_mbsmf    The MBS Session was created at the MB-SMF. Its release is what de-allocates the TMGI then (TmgiRelease.hh), and where it never
 *                            was, nothing but the MBSF can give the TMGI back.
 * @param location_dependent  The MBS Session is one of the parts of a location dependent service.
 * @param session_is_over     The MBSF will not create the MBS Session again.
 *
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.4.
 */
inline bool deallocateUnused(bool allocated_first, bool created_at_mbsmf, bool location_dependent, bool session_is_over)
{
    return !created_at_mbsmf && tmgirelease::deallocateAtDeletion(allocated_first, location_dependent, session_is_over);
}

} // namespace tmgiallocation

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

#endif /* _MBS_F_TMGI_ALLOCATION_RULES_HH_ */
