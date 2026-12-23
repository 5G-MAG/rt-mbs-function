#ifndef _MBS_F_ANY_UE_IND_RULES_HH_
#define _MBS_F_ANY_UE_IND_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the indication that any UE may join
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

#include <cctype>
#include <optional>
#include <string>

#include "common.hh"
#include "MBSMFMBSSession.hh"

MBSF_NAMESPACE_START

/** The Indication that any UE may join of the MBS Session Context that the MBSF gives the MB-SMF for a Distribution Session (TS 26.502 table 4.5.9-2).
 *
 * The indication comes from the restricted membership flag of the Distribution Session, which is for the multicast service type only. An omitted flag is
 * "false", so a Multicast Distribution Session without it is open to any UE and has to be given as such: leaving the indication out is the other value.
 */
namespace anyueind {

/** Gives @p session the indication that any UE may join, for a Distribution Session of the service type @p user_service_type (MULTICAST or BROADCAST,
 * without regard to case) whose restrictedFlag is @p restricted_flag; for a Broadcast Distribution Session nothing is given.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3.
 */
inline void give(MBSMFMBSSession &session, const std::string &user_service_type, const std::optional<bool> &restricted_flag)
{
    static const std::string multicast("MULTICAST");
    if (user_service_type.size() != multicast.size()) return;
    for (size_t idx = 0; idx < multicast.size(); idx++) {
        if (std::toupper(static_cast<unsigned char>(user_service_type[idx])) != multicast[idx]) return;
    }
    /* The setter takes the restricted flag and gives the library the opposite of it, which is the indication. */
    session.setAnyUeInd(restricted_flag.value_or(false));
}

} // namespace anyueind

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ANY_UE_IND_RULES_HH_ */
