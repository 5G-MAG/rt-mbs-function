/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: upTrafficFlowInfo of the Create request to the MBSTF is absent, not null, when the session has none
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

/* Defect D9 of the multi-repository conformance tests (rt-mbs-examples, mbs-conformance): the Create request of a Packet Distribution Session in the packet
 * forward only mode carried "upTrafficFlowInfo": null. Nmb2Build gives the request its traffic flow through uptrafficflowinfo::apply(); a session that has none
 * (packet forward only) gets no property. The property of TS29581_Nmbstf_DistSession.yaml is an object that is not nullable, so null does not validate
 * against CreateReqData.
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.4-1: “Details of the User Plane traffic flow to be used by the MBSTF for this MBS Distribution Session.”
 * TS 29.581 V19.3.0 Table 6.1.6.2.4-1: “This IE shall be present in case of Object Distribution Method and Packet Distribution Method in Packet Proxy Mode.”
 *
 * The attribute is conditional (cardinality 0..1), so for a session that does not meet the condition it is not there.
 * The Nmb2 handler needs a live Open5GS and is not run by the test.
 */

#include "UpTrafficFlowInfoRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/DistSession.h"
#include "openapi/model/UpTrafficFlowInfo.h"

#include <cstdio>
#include <memory>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::DistSession;
using reftools::mbsf::UpTrafficFlowInfo;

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

/** A Distribution Session with what the request view requires (distSessionId, distSessionState, mbUpfTunAddr and mbr) and an object distribution. */
static std::shared_ptr<DistSession> dist_session()
{
    return std::shared_ptr<DistSession>(new DistSession(
        CJson::parse("{\"distSessionId\":\"d1\",\"distSessionState\":\"INACTIVE\",\"mbUpfTunAddr\":{\"ipv4Addr\":\"10.0.0.1\",\"portNumber\":4000},"
                     "\"mbr\":\"1 Mbps\",\"pktDistributionData\":{\"pktDistributionOperatingMode\":\"PACKET_FORWARD_ONLY\",\"pktIngestMethod\":\"UNICAST\","
                     "\"mbStfIngestAddr\":{}}}"), true));
}

static std::shared_ptr<UpTrafficFlowInfo> flow()
{
    return std::shared_ptr<UpTrafficFlowInfo>(new UpTrafficFlowInfo(
        CJson::parse("{\"destIpAddr\":{\"ipv4Addr\":\"232.1.1.1\"},\"portNumber\":5000}"), true));
}

/** Whether the object has a member of that name, whatever its value: null is a member, absence is not. */
static bool has_key(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return true;
    }
    return false;
}

int main()
{
    /* A session with no traffic flow information, as a Packet Distribution Session in the packet forward only mode: the request has no such member. */
    {
        const auto session = dist_session();
        uptrafficflowinfo::apply(*session, nullptr);
        const CJson body = session->toJSON(true);
        check(!has_key(body, "upTrafficFlowInfo"), "a session without traffic flow information is sent without upTrafficFlowInfo, not with null");
        check(has_key(body, "pktDistributionData") && has_key(body, "mbr"), "the rest of the request is there");
    }

    /* A session that has the information (the object distribution method and the packet proxy mode) sends it. */
    {
        const auto session = dist_session();
        uptrafficflowinfo::apply(*session, flow());
        const CJson body = session->toJSON(true);
        check(has_key(body, "upTrafficFlowInfo"), "a session with traffic flow information is sent with upTrafficFlowInfo");
        const CJson info = body.getObjectItemCaseSensitive("upTrafficFlowInfo");
        check(has_key(info, "destIpAddr") && has_key(info, "portNumber"), "and the member holds the destination and the port");
    }

    /* A session that had a traffic flow and has none (the mode changed in an update) does not keep it. */
    {
        const auto session = dist_session();
        uptrafficflowinfo::apply(*session, flow());
        uptrafficflowinfo::apply(*session, nullptr);
        const CJson body = session->toJSON(true);
        check(!has_key(body, "upTrafficFlowInfo"), "a session that no longer has traffic flow information sends none");
    }

    std::printf("Test: upTrafficFlowInfo of the request to the MBSTF Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
