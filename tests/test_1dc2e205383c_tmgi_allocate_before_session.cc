/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the TMGI allocated with Nmbsmf_TMGI_Allocate before the MBS Session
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

/* Case 1dc2e205383c (card 597). The MBSF never invoked Nmbsmf_TMGI_Allocate: the TMGI of a Distribution Session without an MBS Session ID was always asked for
 * as part of the creation of the MBS Session at the MB-SMF.
 *
 * TS 26.502 V19.6.0 clause 5.3: “If no MBS Session ID was nominated by the MBS Application Provider in step 1 above, the MBSF may allocate a TMGI for it at this
 * point by invoking the Nmbsmf_TMGI_Allocate service operation on the MB-SMF at reference point Nmb1”
 *
 * TS 26.502 V19.6.0 clause 5.3: “The MBS Session ID provided for the MBS Distribution Session in step 1 or reserved in step 6 above is provided as an input
 * parameter, if available.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “the NEF/MBSF sends an Nmbsmf_TMGI_Allocate Request (1) message to the MB-SMF and the MB-SMF allocates a TMGI”
 *
 * The other clause gives the other way, which is what the MBSF did and still does by default.
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: “the MBSF shall later request TMGI allocation as part of the creation of the corresponding MBS session at the MB-SMF; and”
 *
 * The two clauses are not worded to agree: one says the MBSF may allocate the TMGI before, the other that it requests the allocation with the creation. The
 * MBSF follows both: mbsf.tmgiAllocation is withSession, the default, or first. The step is for a Distribution Session that has no MBS Session ID. A location
 * dependent session that nominated an SSM address keeps the TMGI request of its MBS Session creation.
 *
 * The response of the MB-SMF gives the TMGI and its expiration time.
 * TS 29.532 V19.3.0 clause 5.2.2.2.1: “On success, the MB-SMF shall return a 200 OK response with a content (TmgiAllocated data structure), which contains the
 * allocated TMGI(s) and their expiration time, i.e. one expiration time for all TMGIs.”
 *
 * The TMGI is given back to the MB-SMF when the MBSF drops the MBS Session for good (the release of the MBS Session does it where the MB-SMF has one), and by
 * the MBSF itself where the MBS Session never was created at the MB-SMF.
 * TS 23.247 V19.3.0 clause 7.1.1.4: “This procedure may also include TMGI de-allocation.”
 *
 * What is not done. The TMGI is not refreshed before its expiration time. The service consumer library has no refresh that can be used: the documentation of
 * mb_smf_sc_tmgi_send_allocate() says that it refreshes the TMGI it is called on, and the code asks for a new TMGI. That is for the library to settle. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "TmgiAllocationRules.hh"

namespace ta = com::fiveg_mag::ref_tools::mbsf::tmgiallocation;

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these stand in for UserDataIngSession.cc here. */
MBSF_NAMESPACE_START
bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *, const UserDataIngDistSessId &) { return true; }
bool UserDataIngSession::tmgiAllocatedBeforeSession(const UserDataIngDistSessId &) { return false; }
void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
MBSF_NAMESPACE_STOP

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

/* Never destroyed, as in test_mbsmf_tmgi.cc: the destructor releases the session at the MB-SMF, which needs a running SBI client stack. */
static MBSF_NAMESPACE::MBSMFMBSSession *make_session(mb_smf_sc_mbs_session_t **raw)
{
    *raw = mb_smf_sc_mbs_session_new();
    auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(*raw);
    session->setTmgiRequestedByMbsf(true);
    session->setLocationDependent(false);
    return session;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_log_install_domain(&__mbsf_log_domain, "MBSF", ogs_core()->log.level);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");

    /* mbsf.tmgiAllocation */
    check(ta::parseMode("withSession") && *ta::parseMode("withSession") == ta::Mode::WITH_SESSION, "the configuration withSession is the TMGI with the MBS Session");
    check(ta::parseMode("first") && *ta::parseMode("first") == ta::Mode::FIRST, "the configuration first is the TMGI before the MBS Session");
    check(!ta::parseMode("") && !ta::parseMode("First") && !ta::parseMode("true") && !ta::parseMode("first "), "no other value is one");

    /* When the TMGI is allocated first */
    check(ta::allocateFirst(ta::Mode::FIRST, false), "the mode first allocates the TMGI of a Distribution Session that has no MBS Session ID before its MBS Session");
    check(!ta::allocateFirst(ta::Mode::FIRST, true), "not for a Distribution Session whose MBS Session ID was nominated");
    check(!ta::allocateFirst(ta::Mode::WITH_SESSION, false), "the mode withSession leaves the allocation to the creation of the MBS Session, as before");
    check(!ta::allocateFirst(ta::Mode::WITH_SESSION, true), "and has nothing to allocate for a nominated MBS Session ID");

    /* How long the MBSF waits for the answer */
    const std::chrono::microseconds client_wait = std::chrono::seconds(10);
    const std::chrono::microseconds limit = ta::answerLimit(client_wait);
    check(limit > client_wait, "the MBSF waits longer than the SBI client does, which reports its own time out");
    const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    check(!ta::overdue(t0, t0, limit), "the answer is not overdue when it was just asked for");
    check(!ta::overdue(t0, t0 + client_wait, limit), "nor when the client is only now giving up");
    check(ta::overdue(t0, t0 + limit, limit), "it is overdue at the limit");
    check(ta::overdue(t0, t0 + limit + std::chrono::seconds(1), limit), "and after it");

    /* The TMGI is given back where the MBS Session never reached the MB-SMF */
    check(ta::deallocateUnused(true, false, false, true), "the TMGI of an MBS Session that was never created at the MB-SMF is given back when the session is over");
    check(!ta::deallocateUnused(true, true, false, true), "not where the MB-SMF has the MBS Session, whose release de-allocates it");
    check(!ta::deallocateUnused(true, false, false, false), "not before the session is over: it is created again under the TMGI");
    check(!ta::deallocateUnused(false, false, false, true), "not a TMGI that the MBSF did not allocate");
    check(!ta::deallocateUnused(true, false, true, true), "not the TMGI that the parts of a location dependent service share");

    /* The session of the MBSF waits for the TMGI, and takes it when the MB-SMF has allocated it. The request itself is made by the library, which needs a
       running SBI client stack, so the answer is given as the library gives it. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        check(!session->resultPending() && !session->tmgiAllocatedFirst(), "a session does not wait for a TMGI by itself");
        session->expectTmgiFirst();
        check(session->resultPending(), "a session that is to have its TMGI allocated first holds what is pushed until the answer");
        check(session->pushChanges() && session->resultPending(), "a push meanwhile is queued, and reported when it is made");
        check(!session->tmgiAllocatedFirst() && raw->tmgi == nullptr, "and the session has no TMGI before the MB-SMF has given it");
    }
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        session->expectTmgiFirst();
        mb_smf_sc_tmgi_t *tmgi = mb_smf_sc_tmgi_new();
        mb_smf_sc_tmgi_set_mbs_service_id(tmgi, "9763CA");
        mb_smf_sc_tmgi_set_plmn(tmgi, 1, 1);
        mb_smf_sc_tmgi_set_expiry_time(tmgi, time(nullptr) + 7200);
        MBSF_NAMESPACE::MBSMFMBSSession::tmgiAllocationAnswer(tmgi, OGS_OK, nullptr, session);

        check(raw->tmgi == tmgi, "the TMGI that the MB-SMF allocated is the TMGI of the MBS Session that is created");
        check(raw->tmgi_req == false, "which is no request for another one");
        check(session->tmgiAllocatedFirst(), "the session knows the TMGI is the one that the MBSF allocated");
        check(!session->resultPending(), "and nothing is held any more");
        check(raw->tmgi && raw->tmgi->expiry_time > time(nullptr), "the expiration time of the TMGI is kept with it");

        session->armTmgiDeallocation(false);
        check(raw->deallocate_tmgi_on_delete == false && raw->tmgi_req == false, "the release of step 4d keeps the TMGI");
        session->armTmgiDeallocation(true);
        check(raw->deallocate_tmgi_on_delete == true && raw->tmgi_req == true, "the deletion for good hands it to the library, which de-allocates it after the release");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
