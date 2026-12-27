/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the entity of a provisioned Distribution Session is INACTIVE until the MBSTF has created its replica
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Case a869d7a1acf0, the state of the MBS Distribution Session entity of the MBSF.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “An MBS Distribution Session shall be in the INACTIVE state when it is first provisioned in the MBSF by the MBS Application Provider.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “The MBSF shall provision a corresponding MBS Distribution Session entity in the MBSTF. This replica of the MBS Distribution Session shall also be in the INACTIVE state.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “If either of these procedures fail, a suitable error shall be returned to the MBSF. Any successfully reserved resources in the MBS System shall be released and the MBS Distribution Session shall return to the INACTIVE state.”
 *
 * The entity of the MBSF took the state of the schedule at the provisioning, so the answer to the provisioning said ESTABLISHED or ACTIVE and the MB-SMF was given an activity
 * status before the MBSTF had created anything. The entity is held INACTIVE now (the answer says so), and moves to the state of the schedule once the MBSTF has created
 * the replica, when the MB-SMF is given the activity status and the subscribers are told. The sequence is run here with fake peers: the pure rules of EntityState.hh, which
 * the daemon applies with its own peers in UserDataIngSession::moveReplicasToSchedule(), where the entity is stored, the MB-SMF is given the activity status and the subscribers
 * are told. That the daemon calls them in that order for a live MB-SMF and a live MBSTF is covered by the compile and by the regression of the suite only, as no
 * test runs the daemon with them. */

#include <cstdio>
#include <string>
#include <vector>

#include "EntityState.hh"

namespace es = com::fiveg_mag::ref_tools::mbsf::entitystate;
namespace rs = reftools::mbsf;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

static const es::State INACTIVE = rs::DistSessionState::VAL_INACTIVE;
static const es::State ESTABLISHED = rs::DistSessionState::VAL_ESTABLISHED;
static const es::State ACTIVE = rs::DistSessionState::VAL_ACTIVE;
static const es::State NONE = rs::DistSessionState::NO_VAL;

struct FakePeers : es::Peers {
    std::vector<std::string> calls;
    es::State stored = NONE;
    void store(es::State s) override { calls.push_back("store"); stored = s; }
    void activityAtMbsmf(es::State s) override { calls.push_back(s == ACTIVE ? "mbsmf ACTIVE" : s == ESTABLISHED ? "mbsmf ESTABLISHED" : "mbsmf other"); }
    void notifySubscribers(es::State) override { calls.push_back("notify"); }
};

int main()
{
    /* What the entity holds at the provisioning, and what the answer to it says */
    check(es::stored(true, ACTIVE) == INACTIVE, "held, with the schedule at ACTIVE: the entity holds INACTIVE, and so does the answer to the provisioning");
    check(es::stored(true, ESTABLISHED) == INACTIVE, "held, with the schedule at ESTABLISHED: INACTIVE");
    check(es::stored(false, ACTIVE) == ACTIVE, "not held, as the Distribution Session of the announcement channel: the state of the schedule");

    /* The schedule is asked with what the Application Provider asked for while the entity is held */
    const es::State asked = INACTIVE, entity = INACTIVE;
    check(es::scheduleInput(true, ACTIVE, entity) == ACTIVE, "held: the schedule gets the state that was asked, not the INACTIVE of the entity");
    check(es::scheduleInput(false, asked, ACTIVE) == ACTIVE, "not held: the schedule gets the state of the entity");

    /* A Distribution Session with no schedule: provisioned, the MBSTF creates the replica, the entity moves to ACTIVE */
    {
        bool held = true;
        es::State state = es::stored(held, ACTIVE);
        FakePeers peers;
        check(state == INACTIVE, "the answer to the provisioning shows INACTIVE");
        check(!es::moveToSchedule(held, state, ACTIVE, false, false, false, peers) && held && state == INACTIVE && peers.calls.empty(), "before the MBSTF has created the replica nothing moves, nothing is told");
        check(es::moveToSchedule(held, state, ACTIVE, true, false, false, peers), "once the replica is created the entity moves");
        check(!held && state == ACTIVE && peers.stored == ACTIVE, "it is no longer held and holds the state of the schedule");
        check(peers.calls.size() == 3 && peers.calls[0] == "store" && peers.calls[1] == "mbsmf ACTIVE" && peers.calls[2] == "notify", "it is stored, then the MB-SMF is given the activity status, then the subscribers are told");
        peers.calls.clear();
        check(!es::moveToSchedule(held, state, ACTIVE, true, false, false, peers) && peers.calls.empty(), "a second time nothing happens: the entity is not held any more");
    }

    /* A schedule that has not started: the entity moves to ESTABLISHED */
    {
        bool held = true;
        es::State state = INACTIVE;
        FakePeers peers;
        check(es::moveToSchedule(held, state, ESTABLISHED, true, false, false, peers) && state == ESTABLISHED && peers.calls.size() == 3 && peers.calls[1] == "mbsmf ESTABLISHED", "a schedule that is shortly before its start puts the entity at ESTABLISHED");
    }

    /* A schedule that is not near its start, or an Application Provider that asked for INACTIVE: the entity stays INACTIVE, and is no longer held */
    {
        bool held = true;
        es::State state = INACTIVE;
        FakePeers peers;
        check(!es::moveToSchedule(held, state, INACTIVE, true, false, false, peers) && !held && state == INACTIVE && peers.calls.empty(), "a schedule that asks for INACTIVE: no move, nobody is told, and the entity is released from the hold");
    }

    /* The MBSTF did not create the replica: the Distribution Session stays INACTIVE, and the MB-SMF is not given an activity status */
    {
        bool held = true;
        es::State state = INACTIVE;
        FakePeers peers;
        check(!es::moveToSchedule(held, state, ACTIVE, true, true, false, peers) && held && state == INACTIVE && peers.calls.empty(), "the creation failed: the entity stays INACTIVE and held, nothing is told");
        check(!es::moveToSchedule(held, state, ACTIVE, false, false, false, peers) && held && state == INACTIVE && peers.calls.empty(), "and so it does when the MBSTF has given no identifier");
    }

    /* A Distribution Session that is released or established again has its own steps */
    {
        bool held = true;
        es::State state = INACTIVE;
        FakePeers peers;
        check(!es::moveToSchedule(held, state, ACTIVE, true, false, true, peers) && held && state == INACTIVE && peers.calls.empty(), "in a release or a new establishment the move is left to those steps");
    }

    check(es::movesToSchedule(true, true, false, false), "held, created, not failed, not in release: it moves");
    check(!es::movesToSchedule(false, true, false, false), "not held: it does not");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
