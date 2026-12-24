/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the replica of a Distribution Session is created INACTIVE in the MBSTF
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

/* Case a869d7a1acf0, step 1 of the life-cycle of an MBS Distribution Session. The state that the replica has when the MBSF creates it in the MBSTF is the one of the rules in
 * ReplicaState.hh, and the MBSF moves it to the state of the schedule once the MBSTF has answered.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “An MBS Distribution Session shall be in the INACTIVE state when it is first provisioned in the MBSF by the MBS Application Provider. The MBSF shall provision a corresponding MBS Distribution Session entity in the MBSTF. This replica of the MBS Distribution Session shall also be in the INACTIVE state.”
 *
 * The creation in the MBSTF carries the state, as the Nmb2 DistSession has it as a mandatory attribute, so the creation carries INACTIVE and not nothing, TS 29.581 V19.3.0 Table 6.1.6.2.4-1: “The current state of the MBS Distribution Session (see clause 4.6.1 of 3GPP TS 26.502)”
 *
 * The move that follows, step 2 and step 3 of the same clause:
 *
 * - TS 26.502 V19.6.0 clause 4.6.1: “Shortly before the provisioned start date–time of the parent MBS User Data Ingest Session (or immediately if the start date–time is in the past at the point of provisioning) the MBS Distribution Session shall transition into the ESTABLISHED state.”
 *
 * - TS 26.502 V19.6.0 clause 4.6.1: “The MBSF shall inform the MBSTF of this state transition by invoking the MBS Distribution Session activation procedure on the Nmbstf service at reference point Nmb2, as specified in clause 5.4 of the present document.”
 *
 * The Distribution Session of the announcement channel is the MBSF's own and not one that an Application Provider provisioned, so it is created in the state it is to be in. */

#include <cstdio>
#include <string>
#include <utility>

#include "ReplicaState.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace rs = mbsf::replicastate;
using reftools::mbsf::DistSessionState;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

int main()
{
    const std::pair<DistSessionState::Enum, const char *> states[] = {
        {DistSessionState::VAL_INACTIVE, "INACTIVE"}, {DistSessionState::VAL_ESTABLISHED, "ESTABLISHED"},
        {DistSessionState::VAL_ACTIVE, "ACTIVE"}, {DistSessionState::VAL_DEACTIVATING, "DEACTIVATING"}};
    for (const auto &[wanted, name] : states) {
        check(rs::atCreate(wanted, true) == DistSessionState::VAL_INACTIVE, std::string("the replica of a Distribution Session that an Application Provider provisioned is created INACTIVE, whatever its schedule gives (") + name + ")");
        check(rs::atCreate(wanted, false) == wanted, std::string("the Distribution Session of the MBSF itself is created in the state it is to be in (") + name + ")");
    }

    check(rs::needsMove(DistSessionState::VAL_ESTABLISHED, DistSessionState::VAL_INACTIVE), "a replica created INACTIVE whose schedule gives ESTABLISHED is moved to ESTABLISHED");
    check(rs::needsMove(DistSessionState::VAL_ACTIVE, DistSessionState::VAL_INACTIVE), "a replica created INACTIVE whose schedule gives ACTIVE is moved to ACTIVE");
    check(!rs::needsMove(DistSessionState::VAL_INACTIVE, DistSessionState::VAL_INACTIVE), "a replica created INACTIVE whose schedule gives INACTIVE is not moved");
    check(!rs::needsMove(DistSessionState::VAL_ACTIVE, DistSessionState::VAL_ACTIVE), "a replica that is in the state of its schedule is not moved");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
