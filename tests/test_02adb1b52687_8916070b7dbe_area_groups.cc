/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the groups of an MBS service area that no single MB-SMF covers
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

/* Cases 02adb1b52687 and 8916070b7dbe, the groups of an MBS service area that the MBSF returns when it refuses the area.
 *
 * TS 23.247 V19.3.0 clause 7.1.1.2: “Based on the MB-SMF service areas received from the NRF, the NEF/MBSF may divide the requested MBS service area into several groups of MBS service area, while each group can be served by one MB-SMF.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.2: “The NEF/MBSF may include the groups of MBS service area in the response to the AF.”
 *
 * TS 29.580 V19.6.0 clause 6.2.6.2.17: “Contains the reduced MBS Service Area information, i.e., the MBS Service Area that can be accepted by the 3GPP Core Network. This attribute shall be present only when the "cause" attribute is set to "MBS_SERVICE_AREA_TOO_LARGE".”
 *
 * TS 29.522 V19.7.0 clause 5.19.5.2.6: “Represents the additional reduced MBS Service Areas. Each reduced MBS Service Area provided within each array element of this attribute can be supported by a single MB-SMF.”
 *
 * The service consumer library divides the area; the first group is the reducedMbsServArea of the ReducedMbsServArea of the failure and the others are its reducedMbsServAreas. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <string>
#include <vector>

#include "mb-smf-service-consumer.h"

#include "AreaGroupsRules.hh"
#include "MBSMFMBSSession.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/ReducedMbsServArea.h"

using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::ReducedMbsServArea;

/* Link seam, not test behaviour: see test_service_area_from.cc's own comment on these UserDataIngSession:: static methods. */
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

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* A group of the library: one TAI of PLMN 001-01 per TAC given */
static mb_smf_sc_mbs_service_area_t *make_group(const uint32_t *tacs, size_t num)
{
    mb_smf_sc_mbs_service_area_t *area = mb_smf_sc_mbs_service_area_new();
    for (size_t i = 0; i < num; i++) ogs_list_add(&area->tais, mb_smf_sc_tai_new_len(1, 1, 2, tacs[i], nullptr));
    return area;
}

int main(int argc, char *argv[])
{
    namespace ag = MBSF_NAMESPACE::areagroups;

    /* the groups go with the cause that the area is too large, and with no other */
    CHECK(ag::carriesGroups("MBS_SERVICE_AREA_TOO_LARGE"), "the failure for an area that is too large carries the groups");
    CHECK(!ag::carriesGroups("MBS_SERVICE_AREA_NOT_SUPPORTED"), "the failure for an area that is not supported does not");
    CHECK(!ag::carriesGroups("INBOUND_SERVER_ERROR"), "nor does any other failure");
    CHECK(!ag::carriesGroups(""), "nor does one without a cause");

    /* no group, no area */
    {
        CHECK(!ag::reducedAreaOf({}), "no groups give no reduced area");
    }

    /* one group is the reducedMbsServArea alone */
    {
        std::vector<std::shared_ptr<MbsServiceArea> > one { std::make_shared<MbsServiceArea>() };
        std::shared_ptr<ReducedMbsServArea> reduced = ag::reducedAreaOf(one);
        CHECK(!!reduced, "one group gives a reduced area");
        if (reduced) {
            CHECK(reduced->getReducedMbsServArea().has_value(), "the group is the reducedMbsServArea");
            CHECK(!reduced->getReducedMbsServAreas().has_value(), "and there are no additional areas");
        }
    }

    /* three groups: the first is the reducedMbsServArea, the two others the additional areas, each in its order */
    {
        static const uint32_t first_tacs[] = { 1, 2 };
        static const uint32_t second_tacs[] = { 3 };
        static const uint32_t third_tacs[] = { 4, 5 };
        mb_smf_sc_mbs_session_t *raw = mb_smf_sc_mbs_session_new();
        raw->area_groups = static_cast<mb_smf_sc_mbs_service_area_groups_t*>(ogs_calloc(1, sizeof(*raw->area_groups)));
        raw->area_groups->count = 3;
        raw->area_groups->areas = static_cast<mb_smf_sc_mbs_service_area_t**>(ogs_calloc(3, sizeof(*raw->area_groups->areas)));
        raw->area_groups->areas[0] = make_group(first_tacs, 2);
        raw->area_groups->areas[1] = make_group(second_tacs, 1);
        raw->area_groups->areas[2] = make_group(third_tacs, 2);

        /* The session is deliberately leaked, see test_mbsmf_tmgi.cc's own comment on why. */
        auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(raw);
        std::vector<std::shared_ptr<MbsServiceArea> > groups = session->getRefusedAreaGroups();
        CHECK(groups.size() == 3, "the session reports the three groups that the library made");
        if (groups.size() == 3) {
            CHECK(groups[0]->getTaiList().has_value() && groups[0]->getTaiList().value().size() == 2, "the first group holds its two TAIs");
            CHECK(groups[1]->getTaiList().has_value() && groups[1]->getTaiList().value().size() == 1, "the second group holds its TAI");
            CHECK(groups[2]->getTaiList().has_value() && groups[2]->getTaiList().value().size() == 2, "the third group holds its two TAIs");

            std::shared_ptr<ReducedMbsServArea> reduced = ag::reducedAreaOf(groups);
            CHECK(!!reduced, "the groups give a reduced area");
            if (reduced) {
                CHECK(reduced->getReducedMbsServArea().has_value() && reduced->getReducedMbsServArea().value()->getTaiList().value().size() == 2,
                      "the first group is the reducedMbsServArea");
                const auto &more = reduced->getReducedMbsServAreas();
                CHECK(more.has_value() && more.value().size() == 2, "the two others are the additional reduced areas");
                const std::string json = reduced->toJSON(true).serialise();
                CHECK(json.find("\"reducedMbsServArea\"") != std::string::npos, "the JSON has the reducedMbsServArea");
                CHECK(json.find("\"reducedMbsServAreas\"") != std::string::npos, "the JSON has the reducedMbsServAreas");
            }
        }

        /* a session that was not refused has none */
        mb_smf_sc_mbs_session_t *other = mb_smf_sc_mbs_session_new();
        auto *accepted = new MBSF_NAMESPACE::MBSMFMBSSession(other);
        CHECK(accepted->getRefusedAreaGroups().empty(), "a session that was not refused reports no groups");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
