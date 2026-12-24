/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: a Distribution Session is announced when it is ESTABLISHED or ACTIVE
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

/* Case 74efeee59d3d: the MBSF built the announcement of an Ingest Session only once every one of its Distribution Sessions was ESTABLISHED or ACTIVE, so a
 * Distribution Session that was ESTABLISHED while another was not yet had no announcement.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: "An MBS Distribution Session Announcement (see clause 4.5.8 below) shall be associated with an MBS Distribution Session when the latter is in the ESTABLISHED or ACTIVE state."
 *
 * TS 26.502 V19.6.0 clause 4.6.1: "Otherwise, the MBSF shall advertise the successfully established MBS Distribution Session to MBSF Clients (either directly via MBS-5, or indirectly via MBS-8, depending on the provisioned advertisement mode) by means of an MBS User Service Announcement that it has compiled."
 *
 * What the Application Provider is given in the answer to its request is not what this test is about: TS 29.580 V19.6.0 clause 6.2.6.2.2 lets the announcement
 * be present in it only if all the Distribution Sessions are ESTABLISHED or ACTIVE, which is a condition on that attribute and leaves the announcement of each
 * Distribution Session as above, and announcementmodes::responseAttributes() keeps that condition (test_announcement_modes).
 */

#include <cstdio>
#include <string>
#include <vector>

#include "SessionAnnouncementRules.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using State = severeerror::State;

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

static const State INACTIVE = reftools::mbsf::DistSessionState::VAL_INACTIVE;
static const State ESTABLISHED = reftools::mbsf::DistSessionState::VAL_ESTABLISHED;
static const State ACTIVE = reftools::mbsf::DistSessionState::VAL_ACTIVE;
static const State DEACTIVATING = reftools::mbsf::DistSessionState::VAL_DEACTIVATING;

using sessionannouncement::Member;

int main(int argc, char *argv[])
{
    /* Two Distribution Sessions of one Ingest Session: the first is ESTABLISHED, the second is not yet. */
    {
        const std::vector<Member> members = {{ESTABLISHED, false, false}, {INACTIVE, false, false}};
        check(sessionannouncement::described(members[0]), "the ESTABLISHED Distribution Session is described in the announcement");
        check(!sessionannouncement::described(members[1]), "the Distribution Session that has not been ESTABLISHED is not");
        check(sessionannouncement::anyAdvertised(members), "an announcement is made when one of the Distribution Sessions is ESTABLISHED");
        check(!sessionannouncement::allAdvertised(members), "not every Distribution Session is advertised yet");
    }

    /* Then the second is ESTABLISHED as well, or ACTIVE. */
    {
        const std::vector<Member> members = {{ACTIVE, false, true}, {ESTABLISHED, false, false}};
        check(sessionannouncement::described(members[0]) && sessionannouncement::described(members[1]), "both are described once both are ESTABLISHED or ACTIVE");
        check(sessionannouncement::allAdvertised(members), "every Distribution Session is advertised");
    }

    /* A Distribution Session that was announced stays in the announcement when the schedule has it INACTIVE or DEACTIVATING, as the announcement was kept
       between the active periods before. */
    {
        const std::vector<Member> members = {{INACTIVE, false, true}, {DEACTIVATING, false, true}};
        check(sessionannouncement::described(members[0]) && sessionannouncement::described(members[1]), "a Distribution Session that was announced stays described between the active periods");
        check(!sessionannouncement::anyAdvertised(members), "no Distribution Session is advertised at that point, so the announcement is not rebuilt");
    }

    /* A Distribution Session that has never been ESTABLISHED has nothing to announce. */
    {
        const std::vector<Member> members = {{INACTIVE, false, false}, {INACTIVE, false, false}};
        check(!sessionannouncement::described(members[0]) && !sessionannouncement::described(members[1]), "no Distribution Session of an Ingest Session that has not been established is described");
        check(!sessionannouncement::anyAdvertised(members), "and no announcement is made");
    }

    /* One that the MBSF stopped after a severe error, or is releasing or establishing again, is left out whatever it was. */
    {
        const std::vector<Member> members = {{ACTIVE, true, true}, {ACTIVE, false, true}};
        check(!sessionannouncement::described(members[0]), "a Distribution Session that is withheld is not described");
        check(sessionannouncement::described(members[1]), "the other one is");
        check(sessionannouncement::anyAdvertised(members) && !sessionannouncement::allAdvertised(members), "the announcement is made for the one that is advertised");
    }

    /* A single Distribution Session behaves as before. */
    {
        check(sessionannouncement::anyAdvertised({{ESTABLISHED, false, false}}) && sessionannouncement::allAdvertised({{ESTABLISHED, false, false}}), "a sole ESTABLISHED Distribution Session is announced");
        check(!sessionannouncement::anyAdvertised({{INACTIVE, false, false}}), "a sole INACTIVE one that was never established is not");
        check(!sessionannouncement::anyAdvertised({}), "no Distribution Session, no announcement");
    }

    /* The announced state of a Distribution Session is remembered from the first time it is advertised. */
    {
        check(sessionannouncement::announcedBefore(false, ESTABLISHED, false), "ESTABLISHED marks it as announced");
        check(sessionannouncement::announcedBefore(false, ACTIVE, false), "ACTIVE marks it as announced");
        check(!sessionannouncement::announcedBefore(false, INACTIVE, false), "INACTIVE does not");
        check(!sessionannouncement::announcedBefore(false, ESTABLISHED, true), "a withheld Distribution Session is not marked");
        check(sessionannouncement::announcedBefore(true, INACTIVE, false), "a mark stays once it is made");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
