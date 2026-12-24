/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Session that the MBSF has a context for at the PCF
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

/* Cases d7544f68143e and f768a276d80a: an MBS Session of an MBSF that interacts with the PCF is held until the context is created at the PCF, and the MB-SMF
 * is not given the MBS Service Information, which the PCF has.
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “If the NEF/MBSF decided to interact with the PCF, steps 11 to 19 are performed, and in step 20 the MBS Service Information is not provided to the MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.3: “The MBS Service Information is not present (as it was already provided to the PCF in step 14).”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.7: “If the NEF/MBSF has decided not to interact with the PCF, the NEF/MBSF send the indication that the PCF has to be contacted, in addition.”
 *
 * The requests to the PCF are made by the SBI client of Open5GS, which needs a running stack; the order of the requests is the test of pcfflow::Context, and
 * what the MBSF takes from the MBS Session for them the test of pcfglue, so this file is the part between the two: what the session holds back. */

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

static std::shared_ptr<reftools::mbsf::MbsServiceInfo> service_info(const char *ambr = "10 Mbps")
{
    fiveg_mag_reftools::CJson json(fiveg_mag_reftools::CJson::parse(
        "{\"mbsMediaComps\":{\"1\":{\"mbsMedCompNum\":1,\"mbsMediaInfo\":{\"mbsMedType\":\"VIDEO\",\"maxReqMbsBwDl\":\"20 Mbps\","
        "\"minReqMbsBwDl\":\"10 Mbps\"}}},\"mbsSessionAmbr\":\"" + std::string(ambr) + "\"}"));
    return std::make_shared<reftools::mbsf::MbsServiceInfo>(json, true);
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_log_install_domain(&__mbsf_log_domain, "MBSF", ogs_core()->log.level);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");

    /* Without the PCF the session is as it was: the MB-SMF is given the MBS Service Information. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        check(!session->interactsWithPcf(), "a session does not interact with the PCF by itself");
        check(!session->resultPending(), "and holds nothing for the PCF");
        session->setServiceInfo(service_info());
        check(raw->mbs_service_info != nullptr, "the MB-SMF is given the MBS Service Information where the MBSF does not interact with the PCF");
    }

    /* Without the PCF, and with dynamic PCC (mbsf.mbsContactPcfIndication), an update of the MBS Service Information is sent with the indication to contact it. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        session->setContactPcfIndication(true);
        session->setServiceInfo(service_info());
        check(!raw->contact_pcf_ind, "the creation of the MBS Session carries no indication, it has no update to be sent with");
        session->setServiceInfo(service_info());
        check(!raw->contact_pcf_ind, "an update that leaves the MBS Service Information as it was carries none");
        session->setServiceInfo(service_info("20 Mbps"));
        check(raw->contact_pcf_ind, "an update that changes the MBS Service Information tells the MB-SMF to contact the PCF");
    }
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        session->setServiceInfo(service_info());
        session->setServiceInfo(service_info("20 Mbps"));
        check(!raw->contact_pcf_ind, "without the configuration the MB-SMF is left to decide, as it was");
    }

    /* With the PCF the MB-SMF is not given it, and what is pushed waits for the context. */
    {
        mb_smf_sc_mbs_session_t *raw = nullptr;
        auto *session = make_session(&raw);

        session->expectPolicy(MBSF_NAMESPACE::PcfClient::create(), "", true);
        check(session->interactsWithPcf(), "a session that is to have a context at the PCF says so");
        check(session->resultPending(), "and holds what is pushed until the context is created");
        session->setServiceInfo(service_info());
        check(raw->mbs_service_info == nullptr, "the MB-SMF is not given the MBS Service Information, the PCF has it");
        check(session->pushChanges() && session->resultPending(), "a push meanwhile is queued, and reported when it is made");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
