/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Server response header of the Nmbsf APIs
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

/* Case 4769851e02b2, the Server header of the MBSF when it responds at Nmb10. The MBSF sent MBSF-<name of the host>/<release> (info.title=...; info.version=...)
 * <application>/<version>, where the part after the hyphen is the name of the host.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.2: “When responding to Nmbsf service operations made by the MBS Application Provider (AF/AS) at reference point Nmb10, the MBSF's Server response header is set as specified in clauses 6.1.2.2.1 and 6.2.2.2.1 of TS 29.580 [17].”
 *
 * TS 29.580 V19.6.0 clause 6.1.2.2.1: “See clause 5.2.2 of 3GPP TS 29.500 [4] for the usage of HTTP standard headers.”
 *
 * TS 29.500 V19.7.1 Table 5.2.2.2-2: “When inserted by an NF, an SCP or a SEPP, the pattern of the header should be formatted as follows:”
 *
 * TS 29.500 V19.7.1 Table 5.2.2.2-2: “The value of NF type in the Server header shall comply with the enumeration value (case insensitive) of Table 6.1.6.3.3-1 in TS 29.510 [8].”
 *
 * The pattern for an NF is <NFType>-<NF Instance ID>. nfserverheader::value() gives that, with MBSF as the NF type, which is the default (mbsf.serverHeader: nfInstanceId),
 * and gives the form of before when mbsf.serverHeader is extended or when the MBSF has no NF Instance ID yet. Spec defect, reported with the case: TS 26.517 V19.3.0
 * clause 8.2.3.3.1 has the Server header of the functions of the MBS User Services carry the type and the host name, separated by a single hyphen, and clause 8.2.3.3.2
 * sends the MBSF at Nmb10 to TS 29.580, which sends it to TS 29.500, whose pattern has the NF Instance ID in place of the host name, so the two give different tokens
 * for one response. This follows the path that clause 8.2.3.3.2 names. The Open5GS server adds a Server header of its own to every response, which is outside this
 * repository. */

#include <cstdio>
#include <optional>
#include <string>

#include "NfServerHeaderRules.hh"

namespace sh = com::fiveg_mag::ref_tools::mbsf::nfserverheader;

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

int main()
{
    const std::string legacy("MBSF-host.example/19 (info.title=Nmbsf_MBSUserService; info.version=1.0.0) mbsf/1.0");
    const std::string id("3f1e9a42-7b7d-4c25-9a50-2c3d0f1c8e11");

    check(sh::parseMode("nfInstanceId") && *sh::parseMode("nfInstanceId") == sh::Mode::NF_INSTANCE_ID && sh::parseMode("extended") && *sh::parseMode("extended") == sh::Mode::EXTENDED,
          "mbsf.serverHeader is nfInstanceId or extended");
    check(!sh::parseMode("") && !sh::parseMode("NFInstanceId") && !sh::parseMode("host"), "and nothing else");
    check(sh::mode() == sh::Mode::NF_INSTANCE_ID, "the default is the pattern of TS 29.500");

    check(sh::value(sh::Mode::NF_INSTANCE_ID, id, legacy) == "MBSF-" + id, "the value is the NF type, a hyphen and the NF Instance ID");
    check(sh::value(sh::Mode::EXTENDED, id, legacy) == legacy, "extended keeps the form of before");
    check(sh::value(sh::Mode::NF_INSTANCE_ID, std::nullopt, legacy) == legacy && sh::value(sh::Mode::NF_INSTANCE_ID, std::string(), legacy) == legacy,
          "with no NF Instance ID there is nothing to give, and the form of before is kept");
    check(sh::NF_TYPE == std::string("MBSF"), "the NF type is the enumeration value MBSF of TS 29.510");
    {
        const std::string text(sh::value(sh::Mode::NF_INSTANCE_ID, id, legacy));
        check(text.find(' ') == std::string::npos && text.find('/') == std::string::npos, "the pattern has no product version and no comment");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
