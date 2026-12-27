/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the features of the Nmbsf_MBSUserDataIngestSession API that the MBSF supports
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

/* Cases 640952c0bc4b and 15ebac29f9da, feature 1 (5MBS2) of the Nmbsf_MBSUserDataIngestSession API. The MBSF answers a create or a replace with the features
 * that it supports of the ones the consumer offers, and did not offer 5MBS2 although all that the feature stands for is there: the associated session
 * identifier goes to the MB-SMF, the NR RedCap UE information goes to the MB-SMF and to the announcement, and the active periods may be a repetition rule.
 *
 * TS 29.580 V19.6.0 clause 6.2.8: “The optional features listed in table 6.2.8-1 are defined for the Nmbsf_MBSUserDataIngestSession API.”
 * TS 29.580 V19.6.0 clause 6.2.8: “Support the provisioning of the "NR RedCap UE Information" to enable NR RedCap UEs support for broadcast MBS Sessions.”
 * TS 29.500 V19.7.1 clause 6.6.2: “Features that are supported both by the client and the server are supported for that resource.”
 *
 * This is userdataingfeat::negotiate(). */

#include <cstdio>
#include <optional>
#include <string>

#include "UserDataIngFeatures.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;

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

/** The suppFeat answered to an offer of @p offered, "-" when nothing is answered. */
static std::string answer(const std::optional<std::string> &offered)
{
    const auto negotiated = userdataingfeat::negotiate(offered);
    return negotiated.has_value() ? *negotiated : std::string("-");
}

int main(int argc, char *argv[])
{
    using namespace userdataingfeat;

    check(answer("1") == "1", "5MBS2 alone, offered, is supported");
    check(answer("f") == "f", "all four features, offered, are supported");
    check(answer("F") == "f", "the digit is read in either case");
    check(answer("a") == "a", "MBSEventsExt and MBSPatchEnh, offered, stay supported");
    check(answer("e") == "e", "the three features that were offered before 5MBS2 are still supported");
    check(answer("0") == "0", "an offer of no feature is answered with none");
    check(answer("00000001") == "1", "the last digit carries features 1 to 4, as in the SupportedFeatures encoding");
    check(answer(std::string("")) == "0", "an empty offer is answered with none");
    check(answer(std::nullopt) == "-", "no offer is no negotiation, and nothing is answered");
    check((SUPPORTED & FEATURE_5MBS2) != 0, "5MBS2 is among the features that the MBSF supports");
    check(SUPPORTED == 0xf, "the four features of the API are all supported");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
