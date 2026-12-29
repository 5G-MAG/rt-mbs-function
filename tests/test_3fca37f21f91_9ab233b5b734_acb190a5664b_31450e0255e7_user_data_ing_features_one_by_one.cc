/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: each optional feature of the Nmbsf_MBSUserDataIngestSession API is supported, and is answered when it is offered alone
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

/* Cases 9ab233b5b734 (feature 2, MBSEventsExt), 3fca37f21f91 (feature 3, MBSErrorHandling), acb190a5664b and 31450e0255e7 (feature 4, MBSPatchEnh): the
 * MBSF supports the optional features of Table 6.2.8-1 that its handlers act on, so a consumer that offers one of them alone is answered with that
 * feature, in the digit of the feature number (feature n is the bit of value 1 << (n - 1) of the last hexadecimal digit of suppFeat).
 *
 * TS 29.580 V19.6.0 Table 6.2.8-1: "2 | MBSEventsExt | This feature indicates the support of extending the MBS User Data Ingest Session Status events for 5G Multicast/Broadcast services. The following functionalities are supported: - Support of the missing MBS User Data Ingest Session Status events and identification of the redundant ones."
 * TS 29.580 V19.6.0 Table 6.2.8-1: "3 | MBSErrorHandling | Represents the support of the MBS related error handling procedures. The following functionalities are supported: - Support of the missing MBS Session related error handling procedures to enable end-to-end relaying of errors. - Support MBS Data Ingest Session specific error handling. - Support partial MBS Distribution Session creation/update failure management."
 * TS 29.580 V19.6.0 Table 6.2.8-1: “4 | MBSPatchEnh | This feature indicates the support of the enhancements to the PATCH method on the "Individual MBS User Data Ingest Session" resource to support individual map elements removal.”
 * TS 29.500 V19.7.1 clause 6.6.2: “Features that are supported both by the client and the server are supported for that resource.”
 *
 * This is userdataingfeat::negotiate() and the bits that name the features. */

#include <cstdio>
#include <optional>
#include <string>

#include "UserDataIngFeatures.hh"

using namespace com::fiveg_mag::ref_tools::mbsf::userdataingfeat;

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

/* What the MBSF answers to an offer of the features of the given suppFeat. */
static std::string answer(const std::string &offered)
{
    const auto result = negotiate(std::optional<std::string>(offered));
    return result.has_value() ? *result : std::string("-");
}

int main()
{
    check(FEATURE_MBS_EVENTS_EXT == 0x2 && (SUPPORTED & FEATURE_MBS_EVENTS_EXT) != 0, "9ab233b5b734 MBSEventsExt is feature 2 and the MBSF supports it");
    check(answer("2") == "2", "9ab233b5b734 MBSEventsExt offered alone is answered with feature 2");
    check(FEATURE_MBS_ERROR_HANDLING == 0x4 && (SUPPORTED & FEATURE_MBS_ERROR_HANDLING) != 0, "3fca37f21f91 MBSErrorHandling is feature 3 and the MBSF supports it");
    check(answer("4") == "4", "3fca37f21f91 MBSErrorHandling offered alone is answered with feature 3");
    check(FEATURE_MBS_PATCH_ENH == 0x8 && (SUPPORTED & FEATURE_MBS_PATCH_ENH) != 0, "acb190a5664b 31450e0255e7 MBSPatchEnh is feature 4 and the MBSF supports it");
    check(answer("8") == "8", "acb190a5664b 31450e0255e7 MBSPatchEnh offered alone is answered with feature 4");
    check(answer("c") == "c", "3fca37f21f91 31450e0255e7 MBSErrorHandling and MBSPatchEnh offered together are both answered");
    check(answer("3") == "3", "9ab233b5b734 MBSEventsExt offered with 5MBS2 is answered with both");
    /* A feature that the table does not define is not answered, so the answer is only what the consumer offered and the table defines. */
    check(answer("10") == "0", "a feature above the four of the table, carried by the digit before the last one, is not answered");
    check(answer("0") == "0", "an offer of no feature is answered with none");

    std::printf("Test: UserDataIngFeaturesOneByOne Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
