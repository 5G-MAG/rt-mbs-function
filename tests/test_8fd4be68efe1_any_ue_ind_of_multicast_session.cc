/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the indication that any UE may join, given to the MB-SMF for a Multicast MBS Session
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

/* Cases whose rows these tests prove as well:
 * Case ac06acfd7a60:
 * TS 29.571 V19.8.0 Table 5.9.4.6-1: “anyUeInd | boolean | O | 0..1 | Indication that any UE may join the MBS session. This IE may be provided if the "serviceType" attribute indicates a multicast MBS session. When present, it shall be set as follows: - true: any UE may join the MBS session - false (default): the MBS session is not open to any UE Write-Only: true”
 */

/* Case 8fd4be68efe1, the Indication that any UE may join of the MBS Session Context at the MB-SMF.
 *
 * TS 26.502 V19.6.0 table 4.5.9-2: “Indication that any UE may join (see NOTE) | MBS Distribution Session | 4.5.6 | Restricted membership flag”
 *
 * TS 29.580 V19.6.0 table 6.2.6.2.3-1: “set to "false" to indicate that this MBS Distribution Session is open to any UE. The default value is "false", if omitted.”
 *
 * TS 29.571 V19.8.0 clause 5.9.4.6: “false (default): the MBS session is not open to any UE”
 *
 * So a Multicast Distribution Session whose restrictedFlag is omitted is open to any UE, and has to reach the MB-SMF as anyUeInd true: the MBSF gave the
 * indication only when the Application Provider had given the flag, and a session without it reached the MB-SMF as not open to any UE. This is
 * anyueind::give(), which sets the indication of the library's session for a Multicast service and leaves it alone for a Broadcast one (the flag, and the
 * indication, are for the multicast service type only). What the library holds in any_ue_ind is the indication itself, read with getAnyUeInd(). */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <cstdio>
#include <optional>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "AnyUeIndRules.hh"

namespace anyueind = com::fiveg_mag::ref_tools::mbsf::anyueind;

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these five stand in for UserDataIngSession.cc here. */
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

    /* A session of the library, as a Distribution Session is given to the MB-SMF. Never destroyed, as in test_mbsmf_tmgi.cc. */
    auto fresh = []() {
        return new MBSF_NAMESPACE::MBSMFMBSSession(mb_smf_sc_mbs_session_new());
    };

    {
        auto *session = fresh();
        CHECK(!session->getAnyUeInd(), "precondition: a session of the library is not open to any UE until it is told so");
        anyueind::give(*session, "MULTICAST", std::nullopt);
        CHECK(session->getAnyUeInd(), "ac06acfd7a60 8fd4be68efe1 a Multicast session without restrictedFlag is open to any UE, as the omitted flag is false");
    }
    {
        auto *session = fresh();
        anyueind::give(*session, "MULTICAST", false);
        CHECK(session->getAnyUeInd(), "restrictedFlag false is open to any UE");
    }
    {
        auto *session = fresh();
        anyueind::give(*session, "MULTICAST", true);
        CHECK(!session->getAnyUeInd(), "ac06acfd7a60 restrictedFlag true is not open to any UE");
    }
    {
        /* An update that takes the flag away makes the session open to any UE again */
        auto *session = fresh();
        anyueind::give(*session, "MULTICAST", true);
        anyueind::give(*session, "MULTICAST", std::nullopt);
        CHECK(session->getAnyUeInd(), "an update that takes restrictedFlag away makes the session open to any UE");
    }
    {
        auto *session = fresh();
        anyueind::give(*session, "multicast", std::nullopt);
        CHECK(session->getAnyUeInd(), "the service type is read without regard to case");
    }
    {
        /* The indication is for the multicast service type only: nothing is given for a Broadcast session */
        auto *session = fresh();
        anyueind::give(*session, "BROADCAST", std::nullopt);
        CHECK(!session->getAnyUeInd(), "ac06acfd7a60 a Broadcast session is given no indication");
        anyueind::give(*session, "BROADCAST", false);
        CHECK(!session->getAnyUeInd(), "a Broadcast session is given none whatever the flag");
        anyueind::give(*session, "", std::nullopt);
        CHECK(!session->getAnyUeInd(), "a session of no known service type is given none");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
