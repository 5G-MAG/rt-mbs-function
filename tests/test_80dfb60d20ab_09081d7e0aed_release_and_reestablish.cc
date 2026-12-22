/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: release and re-establishment of a Distribution Session unit test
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

/* Covers sessionrelease::ReleaseCycle (SessionRelease.hh), the sequence the MBSF follows for an MBS Distribution Session after a severe error and at the
 * next active period. The cycle is driven by answers that arrive one at a time and it sends through Peers, so here the peers are a fake MBSTF and a fake
 * MB-SMF that keep what they hold and answer when the test says so (an answer, a refusal or a timeout). The daemon needs a live Open5GS and is not run
 * by the test: what is checked is the order of the requests, what is waited for, what each peer holds, and the TMGI.
 *
 * Case 80dfb60d20ab, step 4c, the release in the MBSTF, after the MBSTF has ceased sending (step 4b):
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “c. The MBSF shall release the MBS Distribution Session in the MBSTF by invoking the MBS Distribution Session release procedure on the Nmbstf service at reference point Nmb2 using the procedures defined in clause 5.4 of the present document.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “As a result, the MBSTF shall stop ingesting data at reference point Nmb8 from the upstream data source.”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “As a result of this procedure, the MBSTF shall automatically transition to the INACTIVE state.”
 *
 * Case 09081d7e0aed, step 4d, the release at the MB-SMF, after which the Distribution Session is INACTIVE:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “d. The MBSF shall release resources in the MBS System associated with the MBS Distribution Session by interacting with the MB-SMF at reference point Nmb1 using the procedures defined in clause 7.1.1 of TS 23.247 [5].”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “As a result of this procedure, the MBSF shall automatically transition to the INACTIVE state.”
 *
 * The Distribution Session is provisioned by the Application Provider and stays so. The next active period establishes it again, with the two steps of its
 * first establishment, the MB-SMF first and then the MBSTF:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “a. The MBSF shall reserve resources for the MBS Distribution Session in the MBS System by interacting with the MB-SMF at reference point Nmb1 using the procedures defined in clause 7.1.1 of TS 23.247 [5].”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “b. The MBSF shall establish the MBS Distribution Session in the MBSTF by invoking the MBS Distribution Session establishment procedure on the Nmbstf service at reference point Nmb2 using the procedures defined in clause 5.4 of the present document.”
 *
 * and, if either fails:
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “Any successfully reserved resources in the MBS System shall be released and the MBS Distribution Session shall return to the INACTIVE state.”
 *
 * The TMGI of a broadcast MBS Session is not deallocated by the release of the MBS Session, which is a procedure of its own, so the MBS Session is
 * established again under the TMGI it had:
 *
 * TS 23.247 V19.3.0 clause 7.3.2: “It is possible for AF to stop MBS Session but keep TMGI allocated.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.4: “11. [Optional] AF requests NEF/MBSF to de-allocate TMGI(s),”
 *
 * TS 29.532 V19.3.0 clause 5.3.2.2.1: “- MBS Session ID (source specific IP multicast address or TMGI) and/or TMGI allocation request indication;”
 */

#include <cstdio>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "SessionRelease.hh"
#include "SevereErrorHold.hh"


using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::mbsf::DistSessionState;
using sessionrelease::Stage;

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

/* A fake MBSTF: it holds Distribution Sessions by identifier and answers a request when the test says so. */
struct FakeMbstf {
    enum class Kind { POST, PATCH, DELETE };
    struct Request { Kind kind; std::string id; };

    std::vector<std::string> held;
    std::deque<Request> pending;
    std::vector<std::string> calls;
    int next_id = 1;

    bool holds(const std::string &id) const
    {
        for (const auto &h : held) if (h == id) return true;
        return false;
    }
    bool patchPending() const
    {
        for (const auto &r : pending) if (r.kind == Kind::PATCH) return true;
        return false;
    }
};

/* A fake MB-SMF: it holds at most one MBS Session of the Distribution Session, and TMGIs allocated apart from it. */
struct FakeMbsmf {
    enum class Kind { CREATE, RELEASE };
    struct Request { Kind kind; bool keep_tmgi; };

    bool has_session = false;
    std::optional<std::string> session_tmgi;
    std::vector<std::string> tmgis_allocated;
    std::deque<Request> pending;
    std::vector<std::string> calls;
    int next_tmgi = 1;
    bool broadcast = true;
};

/* The world the cycle sends into: both fakes, and what the MBSF itself keeps of the Distribution Session. */
struct World : sessionrelease::Peers {
    FakeMbstf mbstf;
    FakeMbsmf mbsmf;
    std::string mbstf_id;               /* the identifier the MBSF has registered for the MBSTF session, empty when none */
    DistSessionState::Enum state = DistSessionState::VAL_ACTIVE;
    bool advertised = true;
    int released_count = 0;
    int established_count = 0;
    int failure_count = 0;
    std::vector<std::string> order;     /* every request that was sent, in order, across both peers */

    /* The Distribution Session as the daemon first made it: an MBS Session at the MB-SMF under a TMGI it allocated, and a Distribution Session in the MBSTF. */
    void provision()
    {
        mbsmf.has_session = true;
        if (mbsmf.broadcast) {
            mbsmf.session_tmgi = "TMGI-" + std::to_string(mbsmf.next_tmgi++);
            mbsmf.tmgis_allocated.push_back(*mbsmf.session_tmgi);
        }
        mbstf_id = "dist-" + std::to_string(mbstf.next_id++);
        mbstf.held.push_back(mbstf_id);
        state = DistSessionState::VAL_ACTIVE;
        advertised = true;
    }

    /* Step 4b as the daemon sends it: a PATCH of the state to the MBSTF. */
    void sendDeactivation()
    {
        mbstf.pending.push_back({FakeMbstf::Kind::PATCH, mbstf_id});
        mbstf.calls.push_back("PATCH " + mbstf_id + " INACTIVE");
        order.push_back("MBSTF PATCH INACTIVE");
        state = DistSessionState::VAL_DEACTIVATING;
        advertised = false;
    }

    /* sessionrelease::Peers */
    bool mbstfRequestInFlight() override { return mbstf.patchPending(); }

    bool releaseInMbstf() override
    {
        if (mbstf_id.empty()) return false;
        mbstf.pending.push_back({FakeMbstf::Kind::DELETE, mbstf_id});
        mbstf.calls.push_back("DELETE " + mbstf_id);
        order.push_back("MBSTF DELETE");
        return true;
    }

    bool releaseAtMbsmf() override
    {
        if (!mbsmf.has_session) return false;
        mbsmf.pending.push_back({FakeMbsmf::Kind::RELEASE, false});
        mbsmf.calls.push_back("RELEASE");
        order.push_back("MB-SMF RELEASE");
        return true;
    }

    void released() override
    {
        released_count++;
        mbstf_id.clear();
        state = DistSessionState::VAL_INACTIVE;
    }

    bool createAtMbsmf(bool keep_tmgi) override
    {
        mbsmf.pending.push_back({FakeMbsmf::Kind::CREATE, keep_tmgi});
        mbsmf.calls.push_back(keep_tmgi ? "CREATE with the TMGI it had" : "CREATE");
        order.push_back("MB-SMF CREATE");
        return true;
    }

    bool createInMbstf() override
    {
        mbstf.pending.push_back({FakeMbstf::Kind::POST, std::string()});
        mbstf.calls.push_back("POST");
        order.push_back("MBSTF POST");
        return true;
    }

    void established() override
    {
        established_count++;
        advertised = true;
        state = DistSessionState::VAL_ESTABLISHED;
    }

    void establishmentFailed() override { failure_count++; state = DistSessionState::VAL_INACTIVE; }

    /* What the peers answer. Each pops the oldest request of that peer and reports to the cycle as the daemon does. */
    void mbstfAnswers(sessionrelease::ReleaseCycle &cycle)
    {
        if (mbstf.pending.empty()) {
            check(false, "an answer of the MBSTF is due and no request was sent to it");
            return;
        }
        FakeMbstf::Request r = mbstf.pending.front();
        mbstf.pending.pop_front();
        switch (r.kind) {
        case FakeMbstf::Kind::PATCH:
            cycle.progress(*this);
            break;
        case FakeMbstf::Kind::DELETE: {
            std::vector<std::string> kept;
            for (const auto &h : mbstf.held) if (h != r.id) kept.push_back(h);
            mbstf.held = kept;
            cycle.mbstfReleaseEnded(*this);
            break;
        }
        case FakeMbstf::Kind::POST:
            mbstf_id = "dist-" + std::to_string(mbstf.next_id++);
            mbstf.held.push_back(mbstf_id);
            cycle.mbstfCreated(*this);
            break;
        }
    }

    /* The MBSTF does not answer: the request is gone from the registry, and the daemon tells the cycle. */
    void mbstfTimesOut(sessionrelease::ReleaseCycle &cycle)
    {
        if (mbstf.pending.empty()) {
            check(false, "a timeout of the MBSTF is due and no request was sent to it");
            return;
        }
        FakeMbstf::Request r = mbstf.pending.front();
        mbstf.pending.pop_front();
        switch (r.kind) {
        case FakeMbstf::Kind::PATCH: cycle.progress(*this); break;
        case FakeMbstf::Kind::DELETE: cycle.mbstfReleaseEnded(*this); break;
        case FakeMbstf::Kind::POST: cycle.mbstfCreateFailed(*this); break;
        }
    }

    void mbstfRefusesCreate(sessionrelease::ReleaseCycle &cycle)
    {
        if (mbstf.pending.empty()) {
            check(false, "a refusal of the MBSTF is due and no request was sent to it");
            return;
        }
        mbstf.pending.pop_front();
        cycle.mbstfCreateFailed(*this);
    }

    void mbsmfAnswers(sessionrelease::ReleaseCycle &cycle)
    {
        if (mbsmf.pending.empty()) {
            check(false, "an answer of the MB-SMF is due and no request was sent to it");
            return;
        }
        FakeMbsmf::Request r = mbsmf.pending.front();
        mbsmf.pending.pop_front();
        if (r.kind == FakeMbsmf::Kind::RELEASE) {
            /* The release of the MBS Session does not deallocate the TMGI: only the TMGI Deallocate operation does. */
            mbsmf.has_session = false;
            mbsmf.session_tmgi.reset();
            cycle.mbsSessionReleased(*this);
            return;
        }
        mbsmf.has_session = true;
        if (mbsmf.broadcast) {
            if (r.keep_tmgi && !mbsmf.tmgis_allocated.empty()) {
                mbsmf.session_tmgi = mbsmf.tmgis_allocated.back();      /* identified by the TMGI it had */
            } else {
                mbsmf.session_tmgi = "TMGI-" + std::to_string(mbsmf.next_tmgi++);
                mbsmf.tmgis_allocated.push_back(*mbsmf.session_tmgi);   /* a new allocation */
            }
        }
        cycle.mbsSessionCreated(*this);
    }

    void mbsmfRefusesCreate(sessionrelease::ReleaseCycle &cycle)
    {
        if (mbsmf.pending.empty()) {
            check(false, "a refusal of the MB-SMF is due and no request was sent to it");
            return;
        }
        mbsmf.pending.pop_front();
        cycle.mbsSessionCreateFailed(*this);
    }
};

static bool order_is(const World &w, const std::vector<std::string> &expected)
{
    return w.order == expected;
}

/* The severe error, from the Distribution Session being ACTIVE to the cycle answered at every step. */
static void run_release(World &w, sessionrelease::ReleaseCycle &cycle)
{
    w.sendDeactivation();
    cycle.deactivationIssued(w, w.mbsmf.broadcast);
    w.mbstfAnswers(cycle);     /* 4b answered */
    w.mbstfAnswers(cycle);     /* 4c answered */
    w.mbsmfAnswers(cycle);     /* 4d answered */
}

/* The next active period: ESTABLISHED asks for it. */
static void run_establishment(World &w, sessionrelease::ReleaseCycle &cycle)
{
    cycle.establish(w);
    w.mbsmfAnswers(cycle);
    w.mbstfAnswers(cycle);
}

int main(int argc, char *argv[])
{
    const auto INACTIVE = DistSessionState::VAL_INACTIVE;
    const auto ESTABLISHED = DistSessionState::VAL_ESTABLISHED;
    const auto ACTIVE = DistSessionState::VAL_ACTIVE;
    const auto DEACTIVATING = DistSessionState::VAL_DEACTIVATING;

    /* The Distribution Session that is released stays provisioned and the next active period asks for it: ESTABLISHED, and ACTIVE if it was missed. */
    check(sessionrelease::wantsEstablishment(ESTABLISHED) && sessionrelease::wantsEstablishment(ACTIVE),
          "80dfb60d20ab ESTABLISHED and ACTIVE of the schedule ask for a released Distribution Session to be established again");
    check(!sessionrelease::wantsEstablishment(INACTIVE) && !sessionrelease::wantsEstablishment(DEACTIVATING) &&
          !sessionrelease::wantsEstablishment(DistSessionState::NO_VAL),
          "80dfb60d20ab INACTIVE, DEACTIVATING and no state of the schedule do not");

    /* Steps 4b, 4c and 4d, in the order of the life-cycle, each waiting for the one before. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        check(!cycle.active(), "80dfb60d20ab a Distribution Session that has not failed is not in a release cycle");
        w.sendDeactivation();
        cycle.deactivationIssued(w, true);
        check(cycle.stage() == Stage::DEACTIVATING, "80dfb60d20ab after the deactivation is sent the Distribution Session is DEACTIVATING");
        check(w.mbstf.calls.size() == 1 && w.mbsmf.calls.empty(),
              "80dfb60d20ab the release in the MBSTF is not sent while the deactivation is still waiting for the MBSTF");
        w.mbstfAnswers(cycle);
        check(cycle.stage() == Stage::RELEASING_MBSTF && w.mbstf.pending.size() == 1 && w.mbstf.pending.front().kind == FakeMbstf::Kind::DELETE,
              "80dfb60d20ab step 4c: once the deactivation is answered the MBSTF is sent the release of its Distribution Session");
        check(w.mbsmf.calls.empty(), "09081d7e0aed the resources at the MB-SMF are not released before the MBSTF has released its Distribution Session");
        w.mbstfAnswers(cycle);
        check(!w.mbstf.holds("dist-1") && w.mbstf.held.empty(), "80dfb60d20ab the MBSTF holds no Distribution Session once it has released it");
        check(cycle.stage() == Stage::RELEASING_MBS_SESSION && w.mbsmf.pending.size() == 1 && w.mbsmf.pending.front().kind == FakeMbsmf::Kind::RELEASE,
              "09081d7e0aed step 4d: the MB-SMF is asked to release the MBS Session once the MBSTF has released the Distribution Session");
        check(w.state == DEACTIVATING, "09081d7e0aed the Distribution Session is still DEACTIVATING until the MB-SMF has released the resources");
        w.mbsmfAnswers(cycle);
        check(cycle.released() && w.state == INACTIVE && w.released_count == 1,
              "09081d7e0aed once the resources are released the Distribution Session is INACTIVE");
        check(!w.mbsmf.has_session, "09081d7e0aed the MB-SMF holds no MBS Session for it after the release");
        check(order_is(w, {"MBSTF PATCH INACTIVE", "MBSTF DELETE", "MB-SMF RELEASE"}),
              "80dfb60d20ab 09081d7e0aed the order is the deactivation, the release in the MBSTF, the release at the MB-SMF");
        check(!w.advertised, "80dfb60d20ab the Distribution Session is not advertised while it is released");
        check(w.mbsmf.tmgis_allocated.size() == 1, "09081d7e0aed the release of the MBS Session does not deallocate the TMGI");
    }

    /* A released Distribution Session is not established again in the active period it failed in, and is at the next. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        run_release(w, cycle);
        check(cycle.released(), "80dfb60d20ab released after the severe error");

        /* Within the same active period the schedule still says ACTIVE and the hold turns that into INACTIVE: nothing asks for it. */
        const auto wanted_in_period = severeerror::effectiveState(ACTIVE, true);
        check(!sessionrelease::wantsEstablishment(wanted_in_period) && !cycle.establishing(),
              "80dfb60d20ab within the active period of the error it is not established again");

        /* The period ends (INACTIVE, the hold ends) and the next one is announced by ESTABLISHED. */
        const auto wanted_between = severeerror::effectiveState(INACTIVE, false);
        check(!sessionrelease::wantsEstablishment(wanted_between), "80dfb60d20ab between the active periods it stays released");
        const auto wanted_next = severeerror::effectiveState(ESTABLISHED, false);
        check(sessionrelease::wantsEstablishment(wanted_next), "80dfb60d20ab at ESTABLISHED of the next active period it is established again");

        check(cycle.establish(w), "80dfb60d20ab the establishment starts");
        check(cycle.stage() == Stage::ESTABLISHING_MBS_SESSION && w.mbsmf.pending.size() == 1 && w.mbstf.pending.empty(),
              "80dfb60d20ab step 2a first: the MBS Session is created at the MB-SMF and the MBSTF is not yet asked");
        check(!cycle.establish(w), "80dfb60d20ab an establishment that has started is not started twice");
        w.mbsmfAnswers(cycle);
        check(cycle.stage() == Stage::ESTABLISHING_MBSTF && w.mbstf.pending.size() == 1 && w.mbstf.pending.front().kind == FakeMbstf::Kind::POST,
              "80dfb60d20ab step 2b: once the MB-SMF has created the MBS Session the Distribution Session is created in the MBSTF");
        w.mbstfAnswers(cycle);
        check(!cycle.active() && w.established_count == 1 && w.advertised,
              "80dfb60d20ab once the MBSTF has created it the Distribution Session is running again and is advertised again");
        check(w.mbstf.held.size() == 1 && w.mbstf_id == "dist-2", "80dfb60d20ab the MBSTF holds a new Distribution Session, with the identifier it gave");
        check(w.mbsmf.has_session, "80dfb60d20ab the MB-SMF holds an MBS Session for it again");
        check(order_is(w, {"MBSTF PATCH INACTIVE", "MBSTF DELETE", "MB-SMF RELEASE", "MB-SMF CREATE", "MBSTF POST"}),
              "80dfb60d20ab 09081d7e0aed the release is followed, a period later, by the creation at the MB-SMF and then in the MBSTF");

        /* It can fail and be released again in the period after. */
        run_release(w, cycle);
        check(cycle.released() && w.released_count == 2, "80dfb60d20ab a Distribution Session that was established again can be released again");
    }

    /* The TMGI of a broadcast MBS Session is kept across the release. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        const std::string tmgi_before = *w.mbsmf.session_tmgi;
        run_release(w, cycle);
        check(!w.mbsmf.session_tmgi && w.mbsmf.tmgis_allocated.size() == 1 && w.mbsmf.tmgis_allocated.front() == tmgi_before,
              "09081d7e0aed the TMGI is still allocated while the MBS Session is released");
        run_establishment(w, cycle);
        check(!w.mbsmf.calls.empty() && w.mbsmf.calls.back() == "CREATE with the TMGI it had", "09081d7e0aed the MBS Session is created again under the TMGI it had");
        check(w.mbsmf.session_tmgi && *w.mbsmf.session_tmgi == tmgi_before && w.mbsmf.tmgis_allocated.size() == 1,
              "09081d7e0aed the TMGI of the MBS Session is the same after the establishment and no other was allocated");
    }

    /* A multicast Distribution Session has no TMGI to keep, and the MBS Session is created as it first was. */
    {
        World w;
        w.mbsmf.broadcast = false;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        run_release(w, cycle);
        run_establishment(w, cycle);
        check(!w.mbsmf.calls.empty() && w.mbsmf.calls.back() == "CREATE" && w.mbsmf.tmgis_allocated.empty() && cycle.stage() == Stage::NONE,
              "09081d7e0aed a Distribution Session with no TMGI is established again with none asked for");
    }

    /* A peer that does not answer does not hold the release: each step ends on an answer, a refusal or a timeout. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        w.sendDeactivation();
        cycle.deactivationIssued(w, true);
        w.mbstfTimesOut(cycle);   /* the deactivation is not answered */
        check(cycle.stage() == Stage::RELEASING_MBSTF, "80dfb60d20ab a deactivation the MBSTF does not answer does not stop the release");
        w.mbstfTimesOut(cycle);   /* the release is not answered */
        check(cycle.stage() == Stage::RELEASING_MBS_SESSION && w.mbsmf.pending.size() == 1,
              "09081d7e0aed a release the MBSTF does not answer does not stop the release at the MB-SMF");
        w.mbsmfAnswers(cycle);
        check(cycle.released() && w.state == INACTIVE, "09081d7e0aed the Distribution Session is INACTIVE after unanswered requests to the MBSTF");
    }

    /* A release that was never sent: nothing will answer, so the cycle does not wait for it. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        w.mbstf_id.clear();       /* the MBSTF has no identifier registered for it, so there is nothing to release there */
        w.mbsmf.has_session = false; /* and no MBS Session was ever made */
        w.sendDeactivation();
        w.mbstf.pending.clear();  /* the deactivation could not be issued either */
        cycle.deactivationIssued(w, false);
        check(cycle.released() && w.state == INACTIVE && w.mbstf.calls.size() == 1 && w.mbsmf.calls.empty(),
              "80dfb60d20ab 09081d7e0aed with nothing registered at either peer the Distribution Session is INACTIVE at once");
    }

    /* A progress report while the deactivation is still outstanding does not release. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        w.sendDeactivation();
        cycle.deactivationIssued(w, true);
        cycle.progress(w);
        cycle.progress(w);
        check(cycle.stage() == Stage::DEACTIVATING && w.mbstf.calls.size() == 1,
              "80dfb60d20ab the release waits for the deactivation, whatever else is reported meanwhile");
        w.mbstfAnswers(cycle);
        w.mbstf.pending.push_back({FakeMbstf::Kind::PATCH, "dist-1"});   /* another PATCH of the same Distribution Session ends */
        w.mbstf.pending.pop_front();
        cycle.progress(w);       /* the release is out: this is not its end */
        check(cycle.stage() == Stage::RELEASING_MBSTF, "80dfb60d20ab the end of another request is not the end of the release in the MBSTF");
    }

    /* The MB-SMF refuses the MBS Session at the next active period: the Distribution Session stays INACTIVE and is tried again later. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        run_release(w, cycle);
        cycle.establish(w);
        w.mbsmfRefusesCreate(cycle);
        check(cycle.released() && w.failure_count == 1 && w.state == INACTIVE && w.mbstf.pending.empty() && w.mbstf.held.empty(),
              "15465301c296 an MBS Session the MB-SMF refuses leaves the Distribution Session INACTIVE, and the MBSTF is not asked for one");
        check(cycle.establish(w), "15465301c296 it is tried again at the next opportunity");
        w.mbsmfAnswers(cycle);
        w.mbstfAnswers(cycle);
        check(!cycle.active() && w.established_count == 1, "15465301c296 and it is established when that works");
        check(w.mbsmf.tmgis_allocated.size() == 1, "15465301c296 the TMGI is the same after a refused attempt");
    }

    /* The MBSTF refuses the Distribution Session: the resources reserved at the MB-SMF are released and it is INACTIVE. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        run_release(w, cycle);
        cycle.establish(w);
        w.mbsmfAnswers(cycle);
        w.mbstfRefusesCreate(cycle);
        check(cycle.stage() == Stage::RELEASING_MBS_SESSION && w.mbsmf.pending.size() == 1 && w.mbsmf.pending.front().kind == FakeMbsmf::Kind::RELEASE,
              "15465301c296 a Distribution Session the MBSTF refuses has its resources at the MB-SMF released");
        w.mbsmfAnswers(cycle);
        check(cycle.released() && w.state == INACTIVE && !w.mbsmf.has_session && w.failure_count == 1,
              "15465301c296 and returns to INACTIVE");
        check(!w.advertised, "15465301c296 it is not advertised after a failed establishment");
        check(w.mbsmf.tmgis_allocated.size() == 1, "15465301c296 the TMGI is kept after the failed establishment");

        /* an MBSTF that does not answer the creation is the same */
        cycle.establish(w);
        w.mbsmfAnswers(cycle);
        w.mbstfTimesOut(cycle);
        w.mbsmfAnswers(cycle);
        check(cycle.released() && w.failure_count == 2 && !w.mbsmf.has_session,
              "15465301c296 an MBSTF that does not answer the creation is a failure of the establishment as well");
    }

    /* Events that do not belong to the stage the cycle is in are ignored. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        w.provision();
        cycle.mbsSessionReleased(w);
        cycle.mbstfReleaseEnded(w);
        cycle.mbsSessionCreated(w);
        cycle.mbstfCreated(w);
        cycle.mbsSessionCreateFailed(w);
        cycle.mbstfCreateFailed(w);
        check(!cycle.active() && w.released_count == 0 && w.established_count == 0 && w.order.empty(),
              "80dfb60d20ab events of a release or establishment that is not under way change nothing");
        check(!cycle.establish(w), "80dfb60d20ab a Distribution Session that has not been released is not established");
        w.sendDeactivation();
        cycle.deactivationIssued(w, true);
        cycle.deactivationIssued(w, false);
        w.mbstfAnswers(cycle);
        cycle.mbstfCreated(w);
        cycle.mbsSessionReleased(w);
        check(cycle.stage() == Stage::RELEASING_MBSTF && w.released_count == 0,
              "80dfb60d20ab a second severe error, or an answer for another step, does not restart or skip a step");
        /* the Application Provider removes the Distribution Session: the usual removal takes it from here */
        cycle.abandon();
        check(!cycle.active(), "80dfb60d20ab a release that gives way to the removal of the Distribution Session leaves the cycle");
    }

    /* One Ingest Session with active periods, run through two windows with an error in the first: what the daemon's timer ticks would do. */
    {
        World w;
        sessionrelease::ReleaseCycle cycle;
        bool hold = false;
        DistSessionState::Enum schedule = INACTIVE;
        int establishments = 0;

        auto tick = [&](DistSessionState::Enum schedule_now) {
            schedule = schedule_now;
            if (hold && !severeerror::holdStillNeeded(schedule)) hold = false;
            const auto want = severeerror::effectiveState(schedule, hold);
            if (cycle.released() && sessionrelease::wantsEstablishment(want)) {
                if (cycle.establish(w)) {
                    establishments++;
                    w.mbsmfAnswers(cycle);
                    w.mbstfAnswers(cycle);
                }
            }
        };

        w.provision();
        tick(ESTABLISHED);
        tick(ACTIVE);
        /* the MBSTF reports a failure in the first window */
        hold = true;
        run_release(w, cycle);
        tick(ACTIVE);
        tick(ACTIVE);
        check(establishments == 0 && cycle.released(), "80dfb60d20ab no tick within the window of the error establishes it again");
        tick(INACTIVE);
        tick(INACTIVE);
        check(establishments == 0 && cycle.released(), "80dfb60d20ab no tick between the windows does");
        tick(ESTABLISHED);
        tick(ESTABLISHED);
        check(establishments == 1 && !cycle.active() && w.mbsmf.has_session && w.mbstf.held.size() == 1,
              "80dfb60d20ab the tick that announces the next window establishes it, once");
        tick(ACTIVE);
        check(establishments == 1 && w.mbstf.held.size() == 1, "80dfb60d20ab and the start of that window does not establish it again");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
