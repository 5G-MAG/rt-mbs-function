#ifndef _MBS_F_SESSION_RELEASE_HH_
#define _MBS_F_SESSION_RELEASE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: release and re-establishment of an MBS Distribution Session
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

#include "common.hh"
#include "openapi/model/DistSessionState.h"

MBSF_NAMESPACE_START

namespace sessionrelease {

using State = reftools::mbsf::DistSessionState::Enum;

/* After a severe error the MBS Distribution Session is released at the MBSTF and at the MB-SMF (steps 4c and 4d of the life-cycle), and stays provisioned
 * at the MBSF: it is established again at the next active period (steps 2a and 2b). The sequence is the same whatever carries the messages, and it is
 * driven by answers that arrive one at a time, so it is kept here as a small state machine that knows nothing of Open5GS. The Peers it is given do the
 * sending: the daemon's send to the MBSTF and to the MB-SMF, and, in the unit test, a fake MBSTF and a fake MB-SMF. */

enum class Stage {
    NONE,                  /* provisioned and running: the MBSTF and the MB-SMF hold the Distribution Session */
    DEACTIVATING,          /* step 4b has been sent to the MBSTF; its answer is awaited before the release */
    RELEASING_MBSTF,       /* step 4c: the release procedure has been sent to the MBSTF */
    RELEASING_MBS_SESSION, /* step 4d: the resources are being released at the MB-SMF */
    RELEASED,              /* INACTIVE, still provisioned at the MBSF, waiting for the next active period */
    ESTABLISHING_MBS_SESSION, /* step 2a: the MBS Session is being created at the MB-SMF */
    ESTABLISHING_MBSTF     /* step 2b: the Distribution Session is being created in the MBSTF */
};

/** What the cycle makes happen. Each of the four requests returns whether it was issued: false means nothing was sent, so that nothing will ever answer,
 * and the cycle goes on without waiting for it. */
class Peers {
public:
    virtual ~Peers() = default;
    /** Whether a request to the MBSTF for this Distribution Session is still waiting for its end (an answer, a refusal or a timeout). */
    virtual bool mbstfRequestInFlight() = 0;
    /** Step 4c: the MBS Distribution Session release procedure to the MBSTF. */
    virtual bool releaseInMbstf() = 0;
    /** Step 4d: release the resources of the MBS Session at the MB-SMF. The TMGI is not deallocated. */
    virtual bool releaseAtMbsmf() = 0;
    /** The Distribution Session is INACTIVE and holds nothing at the MBSTF or at the MB-SMF. */
    virtual void released() = 0;
    /** Step 2a: create the MBS Session at the MB-SMF. @p keep_tmgi: identify it by the TMGI it had, instead of asking for a new one. */
    virtual bool createAtMbsmf(bool keep_tmgi) = 0;
    /** Step 2b: create the Distribution Session in the MBSTF. */
    virtual bool createInMbstf() = 0;
    /** The Distribution Session is established again: it is advertised again and takes the state of the schedule. */
    virtual void established() = 0;
    /** The establishment failed: the Distribution Session is INACTIVE and is tried again at the next opportunity. */
    virtual void establishmentFailed() = 0;
};

/** Whether the state the schedule gives for a Distribution Session that has been released is one that puts it back: the establishment (ESTABLISHED) is
 * shortly before the active period and ACTIVE is its start, so ESTABLISHED and ACTIVE both ask for it, INACTIVE and DEACTIVATING do not.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool wantsEstablishment(State schedule_state)
{
    return schedule_state == reftools::mbsf::DistSessionState::VAL_ESTABLISHED || schedule_state == reftools::mbsf::DistSessionState::VAL_ACTIVE;
}

class ReleaseCycle {
public:
    Stage stage() const { return m_stage; }
    /** A release or an establishment is under way, or the Distribution Session is released. */
    bool active() const { return m_stage != Stage::NONE; }
    bool released() const { return m_stage == Stage::RELEASED; }
    bool releasing() const { return m_stage == Stage::DEACTIVATING || m_stage == Stage::RELEASING_MBSTF || m_stage == Stage::RELEASING_MBS_SESSION; }
    bool establishing() const { return m_stage == Stage::ESTABLISHING_MBS_SESSION || m_stage == Stage::ESTABLISHING_MBSTF; }
    /** The Distribution Session has no MBS Session at the MB-SMF to speak of, and none in the MBSTF: it is waiting or being established. */
    bool holdsNothing() const { return m_stage == Stage::RELEASED || m_stage == Stage::ESTABLISHING_MBS_SESSION; }

    /** Step 4b has been issued. @p has_tmgi: a TMGI is allocated to the MBS Session, and stays allocated across the release.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.3.2. */
    void deactivationIssued(Peers &peers, bool has_tmgi)
    {
        if (m_stage != Stage::NONE) return;
        m_keepTmgi = has_tmgi;
        m_stage = Stage::DEACTIVATING;
        progress(peers);
    }

    /** A request to the MBSTF ended, whatever came of it. The release goes on from step 4b once the MBSTF has nothing outstanding for this Distribution
     * Session. A release of the MBSTF is ended by mbstfReleaseEnded(), not by this. */
    void progress(Peers &peers)
    {
        if (m_stage != Stage::DEACTIVATING || peers.mbstfRequestInFlight()) return;
        m_stage = Stage::RELEASING_MBSTF;
        if (!peers.releaseInMbstf()) mbstfReleaseEnded(peers);
    }

    /** The release procedure at the MBSTF has ended: it was answered, or it was not and nothing more will come of it. The MBSTF stops ingesting with its
     * Distribution Session, and the release goes on with step 4d. */
    void mbstfReleaseEnded(Peers &peers)
    {
        if (m_stage != Stage::RELEASING_MBSTF) return;
        m_stage = Stage::RELEASING_MBS_SESSION;
        if (!peers.releaseAtMbsmf()) mbsSessionReleased(peers);
    }

    /** The MB-SMF has released the MBS Session, or there was none: the Distribution Session is INACTIVE. */
    void mbsSessionReleased(Peers &peers)
    {
        if (m_stage != Stage::RELEASING_MBS_SESSION) return;
        m_stage = Stage::RELEASED;
        peers.released();
    }

    /** The next active period asks for the Distribution Session again. Returns whether the establishment was started. */
    bool establish(Peers &peers)
    {
        if (m_stage != Stage::RELEASED) return false;
        m_stage = Stage::ESTABLISHING_MBS_SESSION;
        if (!peers.createAtMbsmf(m_keepTmgi)) {
            m_stage = Stage::RELEASED;
            peers.establishmentFailed();
            return false;
        }
        return true;
    }

    /** The MB-SMF has created the MBS Session. */
    void mbsSessionCreated(Peers &peers)
    {
        if (m_stage != Stage::ESTABLISHING_MBS_SESSION) return;
        m_stage = Stage::ESTABLISHING_MBSTF;
        if (!peers.createInMbstf()) mbstfCreateFailed(peers);
    }

    /** The MB-SMF refused the MBS Session, or did not answer: nothing was reserved, and the Distribution Session is INACTIVE again. */
    void mbsSessionCreateFailed(Peers &peers)
    {
        if (m_stage != Stage::ESTABLISHING_MBS_SESSION) return;
        m_stage = Stage::RELEASED;
        peers.establishmentFailed();
    }

    /** The MBSTF has created the Distribution Session. */
    void mbstfCreated(Peers &peers)
    {
        if (m_stage != Stage::ESTABLISHING_MBSTF) return;
        m_stage = Stage::NONE;
        peers.established();
    }

    /** The MBSTF refused the Distribution Session, or did not answer: the resources reserved at the MB-SMF are released and the Distribution Session is
     * INACTIVE again.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    void mbstfCreateFailed(Peers &peers)
    {
        if (m_stage != Stage::ESTABLISHING_MBSTF) return;
        m_stage = Stage::RELEASING_MBS_SESSION;
        peers.establishmentFailed();
        if (!peers.releaseAtMbsmf()) mbsSessionReleased(peers);
    }

    /** The Distribution Session is removed by the Application Provider, or the Ingest Session is, and the usual teardown takes over. */
    void abandon() { m_stage = Stage::NONE; }

private:
    Stage m_stage = Stage::NONE;
    bool m_keepTmgi = false;
};

} // namespace sessionrelease

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SESSION_RELEASE_HH_ */
