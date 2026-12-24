/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Baseline MBS Distribution Session Profile of a Distribution Session without conformanceProfiles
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

/* Cases 8d930adf25fd and fdc04e13fe06, a Distribution Session Description without conformanceProfiles, and the discovery of User Service Descriptions by
 * conformance profile.
 *
 * TS 26.517 V19.3.0 table 5.2.4-1: “conformanceProfiles | array(Uri) | O | 1..N | A list of profiles indicating the set of features that this MBS Distribution Session conforms to and which the MBS Client needs to support in order to fully decode the MBS Distribution Session. For details refer to clause 12. If not present, the MBS Distribution Session is assumed to conform to the "Baseline MBS Distribution Session Profile" specified in clause C.2.”
 *
 * TS 26.517 V19.3.0 clause 12.3: “MBS Distribution Sessions conforming to the Baseline MBS Distribution Session Profile defined in clause 12.4 may omit the conformanceProfiles property.”
 *
 * TS 26.517 V19.3.0 table 9.2.2-2: “Used to select User Service Descriptions that include Distribution Session Descriptions tagged with the supplied conformance profile term identifier (see clause 12), which is expressed as a fully-qualified URI string from a controlled vocabulary (e.g., clause C.2) with appropriate URL encoding applied.”
 *
 * The MBSF never lists a profile for a Distribution Session whose Application Provider gave none, and the discovery by profile matched only a listed one, so
 * the Baseline profile found nothing. conformanceprofile::conforms() reads the absent (or empty) list as the Baseline profile and the listed ones as they
 * are, and the discovery applies it for every Distribution Session Description. */

#include <cstdio>
#include <list>
#include <optional>
#include <string>

#include "ConformanceProfileRules.hh"

namespace conformanceprofile = com::fiveg_mag::ref_tools::mbsf::conformanceprofile;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

typedef std::optional<std::list<std::optional<std::string> > > Profiles;

int main()
{
    const std::string baseline("urn:3GPP:26517:17:baseline");
    const std::string other("urn:example:profile:other");

    /* The URI of the Baseline MBS Distribution Session Profile is the one of clause C.2. */
    CHECK(conformanceprofile::baseline() == baseline, "the Baseline MBS Distribution Session Profile is urn:3GPP:26517:17:baseline");

    /* Without the property the Distribution Session is the Baseline one. */
    Profiles absent;
    CHECK(conformanceprofile::conforms(absent, baseline), "a Distribution Session without conformanceProfiles conforms to the Baseline profile");
    CHECK(!conformanceprofile::conforms(absent, other), "a Distribution Session without conformanceProfiles conforms to no other profile");

    /* An empty list is not a list of 1..N profiles, so it says nothing more than an absent one. */
    Profiles empty = std::list<std::optional<std::string> >();
    CHECK(conformanceprofile::conforms(empty, baseline), "an empty list of conformanceProfiles is read as the Baseline profile");
    CHECK(!conformanceprofile::conforms(empty, other), "an empty list of conformanceProfiles names no other profile");

    /* A list conforms to every profile it names, and only to those. */
    Profiles listed = std::list<std::optional<std::string> >{ other };
    CHECK(conformanceprofile::conforms(listed, other), "a listed profile is matched");
    CHECK(!conformanceprofile::conforms(listed, baseline), "a Distribution Session that lists another profile is not the Baseline one by default");

    Profiles both = std::list<std::optional<std::string> >{ other, baseline };
    CHECK(conformanceprofile::conforms(both, baseline) && conformanceprofile::conforms(both, other), "every listed profile is matched");

    /* An item without a value names nothing. */
    Profiles hole = std::list<std::optional<std::string> >{ std::nullopt };
    CHECK(!conformanceprofile::conforms(hole, other), "a list item without a value matches no profile");

    std::printf("Test: baseline conformance profile Pass: %zu Fail: %zu\n", total - failed, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
