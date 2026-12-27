/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Session of a multiplex has the combination of the MBS Service Information of its members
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

/* Case a67404ff1a6f, the Multiplexed service flag: the MBS Session that the members of a multiplex share is given the combination of what the members give (the rules are
 * those of ServiceInfoCombination.hh, tested on their own in test_a67404ff1a6f_multiplex_service_info.cc), when a member joins, when a member that is there gives something
 * else, and when a member leaves.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: “If set, all MBS Distribution Sessions in the scope of the same parent MBS User Data Ingest Session with identical or empty sets of Target service areas shall be multiplexed onto the same MBS Session.”
 *
 * The session is not connected to an MB-SMF: what is pushed is not sent, and the test reads what the MBS Session holds for the MB-SMF. */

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
#include "openapi/model/CJson.hh"
#include "openapi/model/MbsServiceInfo.h"

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these stand in for UserDataIngSession.cc here. */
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
    return new MBSF_NAMESPACE::MBSMFMBSSession(*raw);
}

static std::shared_ptr<reftools::mbsf::MbsServiceInfo> service_info(int number, int port, const char *ambr)
{
    fiveg_mag_reftools::CJson json(fiveg_mag_reftools::CJson::parse(
        "{\"mbsMediaComps\":{\"" + std::to_string(number) + "\":{\"mbsMedCompNum\":" + std::to_string(number) +
        ",\"mbsFlowDescs\":[\"permit out 17 from 10.0.0.1 to 232.1.1.1 " + std::to_string(port) + "\"]}},\"mbsSessionAmbr\":\"" + std::string(ambr) + "\"}"));
    return std::make_shared<reftools::mbsf::MbsServiceInfo>(json, true);
}

static unsigned componentsOf(mb_smf_sc_mbs_session_t *raw)
{
    return (raw && raw->mbs_service_info && raw->mbs_service_info->mbs_media_comps) ? ogs_hash_count(raw->mbs_service_info->mbs_media_comps) : 0;
}

static uint64_t ambrOf(mb_smf_sc_mbs_session_t *raw)
{
    return (raw && raw->mbs_service_info && raw->mbs_service_info->mbs_session_ambr) ? *raw->mbs_service_info->mbs_session_ambr : 0;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_log_install_domain(&__mbsf_log_domain, "MBSF", ogs_core()->log.level);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");
    /* The push of the creation starts the timer of its transaction, which needs a duration; the MB-SMF is not there to answer. */
    ogs_local_conf()->time.message.sbi.client_wait_duration = ogs_time_from_sec(3);
    ogs_local_conf()->time.message.duration = ogs_time_from_sec(10);

    const std::pair<std::string, std::string> first("ing", "audio"), second("ing", "video"), third("ing", "subtitles");

    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);
        session->setCallback(first);

        session->setServiceInfoFor(first, service_info(1, 5000, "2 Mbps"));
        check(componentsOf(raw) == 1 && ambrOf(raw) == 2000000, "a session of one member has what that member gives");

        session->addMember(second, service_info(2, 5002, "8 Mbps"));
        check(session->memberCount() == 2, "the second member is there");
        check(componentsOf(raw) == 2, "a member that joins with other media components: the session has the components of both");
        check(ambrOf(raw) == 10000000, "and the AMBR that both require, added up");

        session->addMember(third, service_info(2, 5002, "8 Mbps"));
        check(componentsOf(raw) == 2 && ambrOf(raw) == 10000000, "a member that gives what another gives adds nothing");

        session->setServiceInfoFor(first, service_info(1, 5000, "3 Mbps"));
        check(componentsOf(raw) == 2 && ambrOf(raw) == 11000000, "a member that is there and gives something else: the combination follows (3 Mbps and 8 Mbps)");

        session->deleteSessionFor(second, false);
        check(session->memberCount() == 2 && componentsOf(raw) == 2 && ambrOf(raw) == 11000000, "a member that leaves while another gives the same keeps the combination as it is");
        session->deleteSessionFor(third, false);
        check(session->memberCount() == 1 && componentsOf(raw) == 1 && ambrOf(raw) == 3000000, "the last of the others leaves: what is left is what the member that stays gives");
    }

    {   /* what the first member gives is not what is kept when it leaves */
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);
        session->setCallback(first);
        session->setServiceInfoFor(first, service_info(1, 5000, "2 Mbps"));
        session->addMember(second, service_info(2, 5002, "8 Mbps"));
        session->deleteSessionFor(first, false);
        check(session->memberCount() == 1 && componentsOf(raw) == 1 && ambrOf(raw) == 8000000, "the member the session was made for leaves: the session has what the one that stays gives");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
