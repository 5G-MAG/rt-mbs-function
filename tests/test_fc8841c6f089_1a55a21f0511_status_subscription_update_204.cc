/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the 204 No Content response to a PUT or PATCH of a Status Subscription that succeeded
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

/* Cases fc8841c6f089 (PUT of an Individual MBS User Data Ingest Session Status Subscription) and 1a55a21f0511 (PATCH of the same). The MBSF answered both with the
 * 200 and never with the 204, as mbsf.updateResponse and the Prefer header field were wired into the MBS User Service and the Ingest Session only.
 *
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.2-3: “resource is successfully updated and no content is returned in the response body.”
 *
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.3-3: “resource is successfully modified and no content is returned in the response body.”
 *
 * updateresponse::subscriptionAnswer() is the answer to the update of a Status Subscription: the 200 with the subscription or the 204 without it, as
 * mbsf.updateResponse names and the Prefer header field asks. There is nothing in the response of the update of a subscription that the 204 could not carry, so
 * no content is required for it. The functions of the tests of the update of the User Service and the Ingest Session (562e46dfb98a, b294c1fea13b, 1ca53eb7ea98,
 * d193e0d16db6) are the same ones, and this test does not repeat them; the call sites in UserDataIngStatSubsc.cc are not driven here, as the class needs the
 * server of the SBI. */

#include <cstdio>
#include <optional>
#include <string>

#include "UpdateResponseRules.hh"

namespace ur = com::fiveg_mag::ref_tools::mbsf::updateresponse;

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
    const ur::Style representation = ur::Style::REPRESENTATION;
    const ur::Style minimal = ur::Style::NO_CONTENT;

    {
        const ur::Answer none(ur::subscriptionAnswer(representation, ""));
        check(none.status == 200 && none.withContent && !none.preferenceApplied, "configured 200: the subscription with 200, no Preference-Applied");
    }
    {
        const ur::Answer none(ur::subscriptionAnswer(minimal, ""));
        check(none.status == 204 && !none.withContent && !none.preferenceApplied, "configured 204: no content with 204");
    }
    {
        const ur::Answer asked(ur::subscriptionAnswer(representation, "return=minimal"));
        check(asked.status == 204 && !asked.withContent && asked.preferenceApplied && *asked.preferenceApplied == "return=minimal",
              "return=minimal against the configured 200 is the 204, and is said to have been applied");
    }
    {
        const ur::Answer asked(ur::subscriptionAnswer(minimal, "return=representation"));
        check(asked.status == 200 && asked.withContent && asked.preferenceApplied && *asked.preferenceApplied == "return=representation",
              "return=representation against the configured 204 is the 200");
    }
    {
        const ur::Answer asked(ur::subscriptionAnswer(minimal, "respond-async, return=minimal"));
        check(asked.status == 204 && !asked.withContent && asked.preferenceApplied && *asked.preferenceApplied == "return=minimal",
              "a preference among others in the list is found");
    }
    {
        const ur::Answer asked(ur::subscriptionAnswer(minimal, "return=other"));
        check(asked.status == 204 && !asked.withContent && !asked.preferenceApplied, "a preference that is not one of the two leaves the configured style");
    }
    {
        /* The same as the general function with no content required, so that the update of a subscription is never forced to the 200. */
        const ur::Answer general(ur::answer(minimal, "", 200, false));
        const ur::Answer subscription(ur::subscriptionAnswer(minimal, ""));
        check(general.status == subscription.status && general.withContent == subscription.withContent, "no content is required of the response to the update");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
