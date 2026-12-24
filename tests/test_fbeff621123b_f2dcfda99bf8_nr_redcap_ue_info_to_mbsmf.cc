/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the NR RedCap UE information of a Distribution Session given to the MB-SMF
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

/* Cases fbeff621123b, b3c22b396f3d, afc0b61b74df (the Create) and f2dcfda99bf8 (the later update), the MBSF as the function that populates the MBS Session
 * Context at the MB-SMF.
 *
 * TS 26.502 V19.6.0 clause 4.5.9: “When the MBSF invokes the Nmbsmf_MBSSession service, the parameters defined in clause 6.9 of TS 23.247 [5] shall be
 * populated as indicated in table 4.5.9-1 below.”
 * TS 26.502 V19.6.0 table 4.5.9-1: “NR RedCap UE Information (see NOTE 1) | MBS Distribution Session | 4.5.6 | Target UE classes”
 * The target UE classes of a Distribution Session are its nrRedCapUeInfo (TS 29.580 V19.6.0 table 6.2.6.2.3-1). What the library carries to the MB-SMF is
 * nr_red_cap_ue_info of its session, which the MBSF has to set from it: it is sent in the Create of a broadcast session, and an update adds, replaces or
 * removes it (the library compares the session with the one it has sent).
 * TS 29.532 V19.3.0 clause 5.3.2.2.1: “NR RedCap UE information to indicate whether the broadcast MBS session is intended only for NR (e)RedCap UEs, only for UEs
 * that are neither NR RedCap UEs nor NR eRedCap UEs, or for any kind of UEs.”
 *
 * This is MBSMFMBSSession::setNrRedCapUeInfo(): each of the three values the Application Provider can give, the one it gives when it takes the information
 * away (the library then sends the removal), and the one it does not give. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <cstdio>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "openapi/model/NrRedCapUeInfo.h"

using reftools::mbsf::NrRedCapUeInfo;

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

static std::optional<std::shared_ptr<NrRedCapUeInfo> > info_of(NrRedCapUeInfo::Enum value)
{
    auto info = std::make_shared<NrRedCapUeInfo>();
    *info = value;
    return info;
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

    /* Never destroyed, as in test_mbsmf_tmgi.cc: the destructor releases the session at the MB-SMF, which needs a running SBI client stack. */
    mb_smf_sc_mbs_session_t *raw = mb_smf_sc_mbs_session_new();
    auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(raw);

    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "precondition: a session of the library carries no NR RedCap UE information");

    session->setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY));
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_REDCAP_ONLY, "NR_REDCAP_UE_ONLY is given to the MB-SMF");

    session->setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE));
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_BOTH, "BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE replaces it at an update");

    session->setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NON_REDCAP_UE_ONLY));
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NON_REDCAP_ONLY, "NON_REDCAP_UE_ONLY is given to the MB-SMF");

    session->setNrRedCapUeInfo(std::nullopt);
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "an update that takes the information away is given to the MB-SMF as none");

    session->setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY));
    session->setNrRedCapUeInfo(std::optional<std::shared_ptr<NrRedCapUeInfo> >(std::shared_ptr<NrRedCapUeInfo>()));
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "a null value (the removal of an update) is none");

    session->setNrRedCapUeInfo(info_of(NrRedCapUeInfo::NO_VAL));
    CHECK(raw->nr_red_cap_ue_info == MBS_SESSION_NR_RED_CAP_UE_INFO_NONE, "a value that is none of the three is none");

    std::fprintf(stderr, "%zu/%zu checks passed\n", total - failed, total);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
