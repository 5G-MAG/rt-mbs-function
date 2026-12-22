/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: afSsm is sent to the MBSTF in the Create request only unit test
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

/* Covers ingestaddr::forRequest(), which gives the MbStfIngestAddr that Nmb2Build puts in the pktDistributionData of a request to the MBSTF. The MBSF built
 * the Create request (POST) and the whole-document update (PATCH replacing the representation, when an Ingest Session update changes a Distribution Session)
 * with the same function, so the update repeated afSsm. The Nmb2 handler needs a live Open5GS and is not run by the test.
 *
 * Case 1207c35df965 (ProjectTrackers card 643), afSsm of MbStfIngestAddr.
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.14-1: “This IE shall be present only in the Create request over the Nmb2, Nmb10 and Nmb5 interfaces.”
 *
 * afEgressTunAddr of the same table has a sentence of its own to the same effect; it is not changed here, because the MBSTF refuses an update that
 * leaves it out as a change of it, see the message of the commit.
 */

#include "MbStfIngestAddrRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/MbStfIngestAddr.h"
#include "openapi/model/PktDistributionData.h"

#include <cstdio>
#include <memory>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MbStfIngestAddr;
using reftools::mbsf::PktDistributionData;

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

static const char *const SSM = "\"afSsm\":{\"ssm\":{\"sourceIpAddr\":{\"ipv4Addr\":\"10.0.0.1\"},\"destIpAddr\":{\"ipv4Addr\":\"232.1.1.1\"}},\"portNumber\":5000}";
static const char *const TUN = "\"afEgressTunAddr\":{\"ipv4Addr\":\"10.0.0.2\",\"portNumber\":4000}";

static std::shared_ptr<MbStfIngestAddr> ingest_addr(const std::string &members)
{
    return std::shared_ptr<MbStfIngestAddr>(new MbStfIngestAddr(CJson::parse("{" + members + "}"), true));
}

/** The pktDistributionData of a request carrying @p addr, as it is sent: serialised in the request view, in which write-only attributes are written. */
static CJson request_body(const std::shared_ptr<MbStfIngestAddr> &addr)
{
    PktDistributionData data(CJson::parse("{\"pktDistributionOperatingMode\":\"PACKET_PROXY\",\"pktIngestMethod\":\"MULTICAST\",\"mbStfIngestAddr\":{}}"), true);
    data.setMbStfIngestAddr(addr);
    return data.toJSON(true);
}

static bool has_af_ssm(const CJson &pkt_distribution_data)
{
    return !pkt_distribution_data.getObjectItemCaseSensitive("mbStfIngestAddr").getObjectItemCaseSensitive("afSsm").isNull();
}

static bool has_af_egress_tun_addr(const CJson &pkt_distribution_data)
{
    return !pkt_distribution_data.getObjectItemCaseSensitive("mbStfIngestAddr").getObjectItemCaseSensitive("afEgressTunAddr").isNull();
}

int main()
{
    /* The Create request carries afSsm. */
    {
        const auto stored = ingest_addr(std::string(TUN) + "," + SSM);
        const auto body = request_body(ingestaddr::forRequest(stored, true));
        check(has_af_ssm(body), "1207c35df965 the Create request carries afSsm");
        check(has_af_egress_tun_addr(body), "the Create request carries afEgressTunAddr");
    }

    /* The whole-document update does not. */
    {
        const auto stored = ingest_addr(std::string(TUN) + "," + SSM);
        const auto body = request_body(ingestaddr::forRequest(stored, false));
        check(!has_af_ssm(body), "1207c35df965 the whole-document update leaves afSsm out");
        check(has_af_egress_tun_addr(body), "the whole-document update still carries afEgressTunAddr, which this rule does not cover");
        check(stored->getAfSsm().has_value(), "afSsm is left on what the MBSF holds, which is shared with the stored Ingest Session");
        check(has_af_ssm(request_body(ingestaddr::forRequest(stored, true))), "a Create request built after an update still carries afSsm");
    }

    /* Only afSsm, as for a PACKET_PROXY session with the MULTICAST ingest method. */
    {
        const auto stored = ingest_addr(SSM);
        const auto update = ingestaddr::forRequest(stored, false);
        check(!update->getAfSsm().has_value() && stored->getAfSsm().has_value(), "afSsm is taken off the copy and not off the stored object");
        check(!has_af_ssm(request_body(update)), "1207c35df965 an update of a session that has only afSsm leaves it out");
    }

    /* What has no afSsm is passed as it is, whichever the request. */
    {
        const auto stored = ingest_addr(TUN);
        check(ingestaddr::forRequest(stored, false) == stored, "an update of a session with no afSsm is given the stored object as it is");
        check(ingestaddr::forRequest(stored, true) == stored, "a Create request of a session with no afSsm is given the stored object as it is");
        check(ingestaddr::forRequest(nullptr, false) == nullptr, "no ingest addresses stay none");
        check(ingestaddr::forRequest(nullptr, true) == nullptr, "no ingest addresses stay none for a Create request");
    }

    std::printf("Test: MbStfIngestAddr afSsm Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
