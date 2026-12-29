/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the any UE indication and the NR RedCap UE information of the MBS Session at the MB-SMF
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

/* Cases 4bd79373a00c (the indication that any UE may join a multicast MBS Session) and f3c1b94c9fa6 (the NR RedCap UE information of a broadcast MBS Session).
 * The MBS Session that the MBSF asks the MB-SMF to create carries what the Application Provider gave: the Restricted membership flag of the Distribution Session
 * is the inverse of the indication that any UE may join, and the target UE classes are the nrRedCapUeInfo, which is sent only when it is given.
 *
 * TS 29.532 V19.3.0 clause 5.3.2.2.1: "- indication that any UE may join the MBS session, for a multicast MBS session;"
 * TS 29.571 V19.8.0 Table 5.9.4.6-1: "nrRedCapUeInfo | NrRedCapUeInfo | O | 0..1 | Indicates whether the broadcast MBS session is intended only for NR (e)RedCap UEs, only for UEs that are neither NR RedCap UEs nor NR eRedCap UEs, or for any kind of UE."
 */
#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "openapi/model/NrRedCapUeInfo.h"

using reftools::mbsf::NrRedCapUeInfo;

/* Link seam, not test behaviour: MBSMFMBSSession.cc's own processEvent()/
 * sendLocalNotifyEvent()/mbsSessionNotifyCallback() (none of which this test calls) reach five
 * UserDataIngSession:: static methods, and the real UserDataIngSession.cc that defines them
 * needs App::self() -- a singleton this test deliberately never constructs (App::App() parses a
 * full mbsf.yaml and opens real SBI listener sockets, App.cc's own initialise(); unsuitable for
 * a unit test, and unsafe to run here while a real MBSF may be listening on those same ports).
 * Providing narrow stand-ins for exactly these five declared-but-otherwise-unreachable-from-this-
 * test methods keeps the real UserDataIngSession.cc/App.cc out of this binary's link entirely.
 * Bodies are never exercised by any path this test takes. */
MBSF_NAMESPACE_START
bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *, const UserDataIngDistSessId &) { return true; }
void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
MBSF_NAMESPACE_STOP

/* Intentionally never destroyed: MBSMFMBSSession's own destructor calls deleteSession(),
 * which reaches mb_smf_sc_mbs_session_push_changes() -> _mbs_session_send_create()/
 * _mbs_session_send_remove() (mbs-session.c) -- real SBI NF discovery and request sending,
 * needing a running SBI client stack this standalone unit test does not set up. Leaking the
 * wrapper (and the raw session it owns) is deliberate: the process exits immediately after
 * the assertions below, and constructing that stack would test the vendored library's own
 * transport code, not the call-site logic this file is for. */

static MBSF_NAMESPACE::MBSMFMBSSession *make_session()
{
    mb_smf_sc_mbs_session_t *raw = mb_smf_sc_mbs_session_new();
    return new MBSF_NAMESPACE::MBSMFMBSSession(raw);
}

static std::shared_ptr<NrRedCapUeInfo> info(NrRedCapUeInfo::Enum value)
{
    auto result = std::make_shared<NrRedCapUeInfo>();
    *result = value;
    return result;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");
    /* the log domain of the MBSF, which the daemon installs and the setter of the session logs in */
    ogs_log_install_domain(&__mbsf_log_domain, "MBSF", ogs_core()->log.level);

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* The indication that any UE may join is that the membership is not restricted. */
    {
        auto *session = make_session();
        const mb_smf_sc_mbs_session_t *raw = session->mbsmfMBSSession();
        session->setAnyUeInd(false);
        CHECK(raw->any_ue_ind, "4bd79373a00c an MBS Session whose membership is not restricted has the indication that any UE may join");
        CHECK(session->getAnyUeInd(), "4bd79373a00c the indication is read back as it was set");
        session->setAnyUeInd(true);
        CHECK(!raw->any_ue_ind, "4bd79373a00c an MBS Session whose membership is restricted has not the indication that any UE may join");
    }

    /* The target UE classes of a broadcast MBS Session. */
    {
        auto *session = make_session();
        const mb_smf_sc_mbs_session_t *raw = session->mbsmfMBSSession();
        CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "f3c1b94c9fa6 an MBS Session with no NR RedCap UE information sends none");
        session->setNrRedCapUeInfo(std::make_optional(info(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY)));
        CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_REDCAP_ONLY, "f3c1b94c9fa6 NR_REDCAP_UE_ONLY is the session for NR (e)RedCap UEs only");
        session->setNrRedCapUeInfo(std::make_optional(info(NrRedCapUeInfo::VAL_NON_REDCAP_UE_ONLY)));
        CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NON_REDCAP_ONLY, "f3c1b94c9fa6 NON_REDCAP_UE_ONLY is the session for UEs that are neither NR RedCap nor NR eRedCap");
        session->setNrRedCapUeInfo(std::make_optional(info(NrRedCapUeInfo::VAL_BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE)));
        CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_BOTH, "f3c1b94c9fa6 BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE is the session for any kind of UE");
        session->setNrRedCapUeInfo(std::nullopt);
        CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "f3c1b94c9fa6 the attribute is optional, an MBS Session that is given none sends none");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
