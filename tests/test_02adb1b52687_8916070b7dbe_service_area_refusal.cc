/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the refusal of an MBS service area that no single MB-SMF covers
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

/* Cases 02adb1b52687 and 8916070b7dbe, the choice of the MB-SMF for the MBS service area of an MBS Session.
 *
 * TS 23.247 V19.3.0 clause 7.1.1.2: “If the NEF/MBSF discovers MB-SMF candidates based on MBS service area, and the MBS service area is not covered by the MB-SMF service area of a single MB-SMF, the NEF/MBSF rejects the MBS session creation with an error information indicating that the MBS service area cannot be covered by the MB-SMF service area of a single MB-SMF.”
 *
 * TS 29.580 V19.6.0 clause 6.2.7.3: “Indicates that the requested MBS Service Area is not supported by the 3GPP Core Network.”
 *
 * The service consumer library of the MBSF refuses a create whose area no single MB-SMF covers, with the problem details of a 403 whose cause is
 * MBS_SERVICE_AREA_TOO_LARGE, and one whose area has a TAI that no MB-SMF serves, with MBS_SERVICE_AREA_NOT_SUPPORTED. The MBSF relays the cause to the
 * Application Provider through MBSProblemCause::lookup(), which knew neither: the refusal of the library was answered as an inbound server error. */

#include <cstdio>
#include <optional>
#include <string>

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include "MBSProblemCause.hh"

using fiveg_mag_reftools::ProblemCause;
namespace mbsf = com::fiveg_mag::ref_tools::mbsf;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

int main()
{
    const std::optional<ProblemCause> too_large = mbsf::MBSProblemCause::lookup("MBS_SERVICE_AREA_TOO_LARGE");
    CHECK(too_large.has_value(), "the refusal of an area that no single MB-SMF covers is relayed with its own cause");
    if (too_large.has_value()) {
        CHECK(too_large->cause() == "MBS_SERVICE_AREA_TOO_LARGE", "the cause is MBS_SERVICE_AREA_TOO_LARGE");
        CHECK(too_large->statusCode() == OGS_SBI_HTTP_STATUS_FORBIDDEN, "the refusal is a 403");
    }

    const std::optional<ProblemCause> not_supported = mbsf::MBSProblemCause::lookup("MBS_SERVICE_AREA_NOT_SUPPORTED");
    CHECK(not_supported.has_value(), "the refusal of an area that is not supported is relayed with its own cause");
    if (not_supported.has_value()) {
        CHECK(not_supported->cause() == "MBS_SERVICE_AREA_NOT_SUPPORTED", "the cause is MBS_SERVICE_AREA_NOT_SUPPORTED");
        CHECK(not_supported->statusCode() == OGS_SBI_HTTP_STATUS_FORBIDDEN, "the refusal is a 403");
    }

    /* The causes of the MB-SMF that were relayed before still are. */
    CHECK(mbsf::MBSProblemCause::lookup("OVERLAPPING_MBS_SERVICE_AREA").has_value(), "an overlapping area is still relayed");
    CHECK(!mbsf::MBSProblemCause::lookup("NO_SUCH_CAUSE").has_value(), "a cause that is not known is not relayed");

    std::printf("Test: MBS service area refusal Pass: %zu Fail: %zu\n", total - failed, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
