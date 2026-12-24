/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the 204 No Content response to a PUT or PATCH that succeeded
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

/* Cases 562e46dfb98a (PUT of an Individual MBS User Service), 1ca53eb7ea98 (PUT of an Individual MBS User Data Ingest Session), b294c1fea13b (PATCH of an
 * Individual MBS User Data Ingest Session) and d193e0d16db6 (the Nmbsf_MBSUserDataIngestSession API, which gives the 204 no content). The MBSF answered a PUT or
 * a PATCH that succeeded with the 200 and never with the 204.
 *
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “Upon success, the MBSF shall respond with either:”
 *
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.2-3: “is successfully updated and no content is returned in the response body.”
 *
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.3-3: “is successfully modified and no content is returned in the response body.”
 *
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.2-3: “is successfully updated and no content is returned in the response body.”
 *
 * TS 29.580 V19.6.0 Table 6.1.3.3.3.3-3: “is successfully modified and no content is returned in the response body.”
 *
 * The specification gives both outcomes and leaves the choice to the MBSF, which an MBSF that answers 200 only follows as well. The MBSF now answers with the one that
 * mbsf.updateResponse names (200, the default, so that nothing changes for a deployment that does not set it, or 204), and a consumer can ask for the other in a request
 * with the Prefer header field (RFC 7240: return=minimal, return=representation), which is answered with the Preference-Applied header field. TS 29.500 does not
 * specify the Prefer header field, so that part is this implementation's own. A response that has something to report in its content (the Distribution Sessions that
 * failed, the narrowed service area) is the 200 whatever is asked, as the 204 cannot carry it.
 *
 * TS 29.500 V19.7.1 Table 5.2.7.1-1: “If the NF acting as an HTTP Client receives 2xx response code not appearing in table, the NF shall treat the received 2xx response:”
 *
 * What is not done. The consumers of these resources (the AF and NEF consumers, the portal) are other repositories, which have to accept an answer with no content. */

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

    /* mbsf.updateResponse */
    check(ur::parseConfiguration("200") && *ur::parseConfiguration("200") == representation, "the configuration 200 is the representation");
    check(ur::parseConfiguration("204") && *ur::parseConfiguration("204") == minimal, "the configuration 204 is no content");
    check(!ur::parseConfiguration("201") && !ur::parseConfiguration("") && !ur::parseConfiguration("minimal") && !ur::parseConfiguration("204 "), "no other value is one");

    /* The Prefer header field */
    check(ur::parsePrefer("return=minimal") && *ur::parsePrefer("return=minimal") == minimal, "return=minimal asks for no content");
    check(ur::parsePrefer("return=representation") && *ur::parsePrefer("return=representation") == representation, "return=representation asks for the representation");
    check(ur::parsePrefer("Return=Minimal") && *ur::parsePrefer("Return=Minimal") == minimal, "the preference is read without regard to case");
    check(ur::parsePrefer("respond-async, wait=100, return=minimal") && *ur::parsePrefer("respond-async, wait=100, return=minimal") == minimal,
          "it is found among others in the list");
    check(!ur::parsePrefer("wait=100; return=minimal"), "a parameter of another preference is not a preference");
    check(ur::parsePrefer("return=\"minimal\"") && *ur::parsePrefer("return=\"minimal\"") == minimal, "its value may be quoted");
    check(ur::parsePrefer("return=minimal;foo=bar") && *ur::parsePrefer("return=minimal;foo=bar") == minimal, "and may have parameters");
    check(!ur::parsePrefer("") && !ur::parsePrefer("respond-async") && !ur::parsePrefer("return=other") && !ur::parsePrefer("wait=return=minimal"),
          "a header field that asks for no return preference asks for none");

    /* What the answer is. */
    {
        const ur::Answer none(ur::answer(representation, "", 200, false));
        check(none.status == 200 && none.withContent && !none.preferenceApplied, "as configured, 200: the representation with 200 and no Preference-Applied");
    }
    {
        const ur::Answer none(ur::answer(minimal, "", 200, false));
        check(none.status == 204 && !none.withContent && !none.preferenceApplied, "as configured, 204: no content with 204");
    }
    {
        const ur::Answer asked(ur::answer(representation, "return=minimal", 200, false));
        check(asked.status == 204 && !asked.withContent && asked.preferenceApplied && *asked.preferenceApplied == "return=minimal",
              "return=minimal against the configured 200 is the 204, and is said to have been applied");
    }
    {
        const ur::Answer asked(ur::answer(minimal, "return=representation", 200, false));
        check(asked.status == 200 && asked.withContent && asked.preferenceApplied && *asked.preferenceApplied == "return=representation",
              "return=representation against the configured 204 is the 200");
    }
    {
        const ur::Answer asked(ur::answer(minimal, "return=minimal", 200, false));
        check(asked.status == 204 && asked.preferenceApplied && *asked.preferenceApplied == "return=minimal", "a preference that is the configured style is applied as well");
    }
    {
        const ur::Answer report(ur::answer(minimal, "return=minimal", 200, true));
        check(report.status == 200 && report.withContent && !report.preferenceApplied, "an answer that has to report in its content is the 200, and the preference is not applied");
    }
    {
        const ur::Answer report(ur::answer(minimal, "", 200, true));
        check(report.status == 200 && report.withContent, "the same for the configured 204");
    }
    {
        const ur::Answer created(ur::answer(minimal, "", 201, true));
        check(created.status == 201 && created.withContent, "an answer with another status keeps it with its content");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
