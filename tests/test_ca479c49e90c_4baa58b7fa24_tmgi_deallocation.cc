/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the de-allocation of the TMGI of a deleted MBS Session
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

/* Cases ca479c49e90c and 4baa58b7fa24 (card 842), the MBSF as the AF that "may" have the TMGI de-allocated after the deletion of an MBS Session.
 *
 * The MBSF asks the MB-SMF to allocate the TMGI with the MBS Session when the Application Provider gave no MBS Session Identifier (step 4 of the
 * provisioning).
 * TS 26.502 V19.6.0 clause 4.5.2: “The MBSF provisions an MBS Session in the MBS System by invoking the Nmbsmf service on the MB-SMF (see clause 9
 * of TS 23.247 [5]) to allocate a TMGI (if one has not already been allocated) for each MBS Distribution Session and to create an MBS Session Context for
 * each one.”
 * When the MBSF deletes the MBS Session for good, it has the TMGI de-allocated.
 * TS 23.247 V19.3.0 clause 7.1.1.4: “This procedure may also include TMGI de-allocation.”
 * It does not when it releases the MBS Session after a severe error, and creates it again at the next active period under the same TMGI.
 * TS 23.247 V19.3.0 clause 7.3.2: “It is possible for AF to stop MBS Session but keep TMGI allocated.”
 * It does not when the TMGI is the Application Provider's, which de-allocates it, nor when the TMGI is shared by the parts of a location dependent
 * service (the library's own contract of deallocate_tmgi_on_delete).
 *
 * The first part is the rule (TmgiRelease.hh). The second part is MBSMFMBSSession::armTmgiDeallocation(), which sets deallocate_tmgi_on_delete of the
 * session of the vendored mb-smf-service-consumer library by that rule, and hands the TMGI the MBSF set on the session over to the library when it asks for
 * the de-allocation: the library uses the TMGI of the session after the MB-SMF has answered the release, when the MBS Session of the MBSF is gone, and
 * frees what the session owns (tmgi_req) after the answer to the de-allocation. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <cstdio>
#include <string>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "TmgiRelease.hh"
#include "openapi/model/Tmgi.h"
#include "openapi/model/PlmnId.h"

using reftools::mbsf::Tmgi;
using reftools::mbsf::PlmnId;

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these five stand in for UserDataIngSession.cc here. */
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

static std::shared_ptr<Tmgi> make_tmgi()
{
    auto plmn = std::make_shared<PlmnId>();
    plmn->setMcc("001");
    plmn->setMnc("01");

    auto tmgi = std::make_shared<Tmgi>();
    tmgi->setMbsServiceId("9763CA");
    tmgi->setPlmnId(plmn);
    return tmgi;
}

/* Never destroyed, as in test_mbsmf_tmgi.cc: the destructor releases the session at the MB-SMF, which needs a running SBI client stack. */
static MBSF_NAMESPACE::MBSMFMBSSession *make_session(mb_smf_sc_mbs_session_t **raw, bool requested_by_mbsf, bool location_dependent)
{
    *raw = mb_smf_sc_mbs_session_new();
    auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(*raw);
    session->setTmgiRequestedByMbsf(requested_by_mbsf);
    session->setLocationDependent(location_dependent);
    return session;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* The rule: only a TMGI the MBSF asked for, of a session that is not part of a location dependent service, once the session is over. */
    CHECK(MBSF_NAMESPACE::tmgirelease::deallocateAtDeletion(true, false, true),
          "the TMGI the MBSF asked for is de-allocated when the session is deleted for good");
    CHECK(!MBSF_NAMESPACE::tmgirelease::deallocateAtDeletion(true, false, false),
          "not at the release of step 4d: the session is created again under the same TMGI");
    CHECK(!MBSF_NAMESPACE::tmgirelease::deallocateAtDeletion(false, false, true),
          "not the TMGI the Application Provider supplied");
    CHECK(!MBSF_NAMESPACE::tmgirelease::deallocateAtDeletion(true, true, true),
          "not the TMGI that the parts of a location dependent service share");

    /* The session of the library follows the rule. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw, true, false);

        CHECK(raw->deallocate_tmgi_on_delete == false, "a session of the library does not ask for the de-allocation by itself");
        session->armTmgiDeallocation(false);
        CHECK(raw->deallocate_tmgi_on_delete == false, "the release of step 4d does not ask for it");
        session->armTmgiDeallocation(true);
        CHECK(raw->deallocate_tmgi_on_delete == true, "the deletion for good of the TMGI of the MBSF asks for it");
    }
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw, false, false);

        session->armTmgiDeallocation(true);
        CHECK(raw->deallocate_tmgi_on_delete == false, "the TMGI of the Application Provider is not de-allocated by the MBSF");
    }
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw, true, true);

        session->armTmgiDeallocation(true);
        CHECK(raw->deallocate_tmgi_on_delete == false, "the TMGI of a location dependent service is not de-allocated with one of its parts");
    }

    /* The TMGI the MBSF set on the session when it created the session again is the MBSF's until it asks for the de-allocation, and the library's after:
     * set_tmgi() leaves the session without tmgi_req, and the library frees the TMGI of the session only with tmgi_req. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw, true, false);

        session->setTmgi(make_tmgi());
        CHECK(raw->tmgi != nullptr && raw->tmgi_req == false, "precondition: the TMGI of the MBSF is set on the session and the session did not ask for it");
        mb_smf_sc_tmgi_t *before = raw->tmgi;

        session->armTmgiDeallocation(false);
        CHECK(raw->tmgi == before && raw->tmgi_req == false, "the release of step 4d leaves the TMGI with the MBSF");
        session->armTmgiDeallocation(true);
        CHECK(raw->tmgi == before && raw->tmgi_req == true,
              "the deletion for good hands the TMGI over to the library, which uses it after the MB-SMF has answered and frees it with the answer");
    }
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw, false, false);

        session->setTmgi(make_tmgi());
        session->armTmgiDeallocation(true);
        CHECK(raw->tmgi != nullptr && raw->tmgi_req == false, "the TMGI of the Application Provider stays with the MBSF");
    }

    std::fprintf(stderr, "%zu/%zu checks passed\n", total - failed, total);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
