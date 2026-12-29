/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the application errors of the Nmbsf_MBSUserDataIngestSession service and the HTTP status each is answered with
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

/* Cases 5b4926fa7fc5 (POST, 400), 4c874c60ec5a (POST, 403), d73881e0210b (POST, 404), 6e6a04bd230f (PUT, 400) and b4780e45d5c1 (PUT, 403): the response
 * body of a create or a replace of an MBS User Data Ingest Session that is refused with 400, 403 or 404 may be a ProblemDetailsMBS, and the problem
 * details of the MBS errors give the cause that Table 6.2.7.3-1 lists for that HTTP status. The causes are the ones that MBSProblemCause registers and
 * that UserDataIngSession.cc answers with (the answer of the MB-SMF is translated to them by MBSProblemCause::lookup()).
 *
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "INVALID_MBS_SERVICE_INFO | 400 Bad Request | Indicates that the provided MBS Service Information is invalid (e.g. invalid QoS reference), incorrect or insufficient to perform MBS policy authorization. | MBSErrorHandling"
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "MBS_SERVICE_AREA_NOT_SUPPORTED | 403 Forbidden | Indicates that the requested MBS Service Area is not supported by the 3GPP Core Network. | MBSErrorHandling"
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "MBS_SERVICE_INFO_NOT_AUTHORIZED | 403 Forbidden | Indicates the provided MBS Service Information is rejected. | MBSErrorHandling"
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "MBS_DIST_SESSION_ALREADY_CREATED | 403 Forbidden | Indicates that the requested MBS Distribution Session has already been created. | MBSErrorHandling"
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "OVERLAPPING_MBS_SERVICE_AREA | 403 Forbidden | Indicates that the provided MBS service area overlaps with the MBS service area of an existing MBS Distribution Session that shares the same MBS session Identifier. | MBSErrorHandling"
 * TS 29.580 V19.6.0 Table 6.2.7.3-1: "UNKNOWN_MBS_SERVICE_AREA | 404 Not Found | Indicates that the requested MBS service area (e.g., identified by the Area Session ID) cannot be found. | MBSErrorHandling"
 *
 * The status of each cause is the status of the problem document that the MBSF sends, so it is compared with the table. */

#include <cstdio>
#include <optional>
#include <set>
#include <string>

#include "MBSProblemCause.hh"

using fiveg_mag_reftools::ProblemCause;
namespace mbsf = com::fiveg_mag::ref_tools::mbsf;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* The status that Table 6.2.7.3-1 gives the application error, and the cause the MBSF registered for it. */
static bool listed(const ProblemCause &cause, const char *name, int status)
{
    return cause.cause() == name && cause.statusCode() == status;
}

int main()
{
    CHECK(listed(mbsf::MBSProblemCause::INVALID_MBS_SERVICE_INFO, "INVALID_MBS_SERVICE_INFO", 400),
          "5b4926fa7fc5 6e6a04bd230f INVALID_MBS_SERVICE_INFO is the application error of a 400 Bad Request");
    CHECK(listed(mbsf::MBSProblemCause::MBS_SERVICE_AREA_NOT_SUPPORTED, "MBS_SERVICE_AREA_NOT_SUPPORTED", 403),
          "4c874c60ec5a b4780e45d5c1 MBS_SERVICE_AREA_NOT_SUPPORTED is the application error of a 403 Forbidden");
    CHECK(listed(mbsf::MBSProblemCause::MBS_SERVICE_INFO_NOT_AUTHORIZED, "MBS_SERVICE_INFO_NOT_AUTHORIZED", 403),
          "4c874c60ec5a b4780e45d5c1 MBS_SERVICE_INFO_NOT_AUTHORIZED is the application error of a 403 Forbidden");
    CHECK(listed(mbsf::MBSProblemCause::MBS_DIST_SESSION_ALREADY_CREATED, "MBS_DIST_SESSION_ALREADY_CREATED", 403),
          "4c874c60ec5a b4780e45d5c1 MBS_DIST_SESSION_ALREADY_CREATED is the application error of a 403 Forbidden");
    CHECK(listed(mbsf::MBSProblemCause::OVERLAPPING_MBS_SERVICE_AREA, "OVERLAPPING_MBS_SERVICE_AREA", 403),
          "4c874c60ec5a b4780e45d5c1 OVERLAPPING_MBS_SERVICE_AREA is the application error of a 403 Forbidden");
    CHECK(listed(mbsf::MBSProblemCause::UNKNOWN_MBS_SERVICE_AREA, "UNKNOWN_MBS_SERVICE_AREA", 404),
          "d73881e0210b UNKNOWN_MBS_SERVICE_AREA is the application error of a 404 Not Found");

    /* The causes of the table are the causes that the answer of the MB-SMF is turned into: a refusal of the MB-SMF reaches the Application Provider with
       the cause of the table for the same situation. */
    const auto already = mbsf::MBSProblemCause::lookup("MBS_SESSION_ALREADY_CREATED");
    CHECK(already.has_value() && listed(*already, "MBS_DIST_SESSION_ALREADY_CREATED", 403),
          "4c874c60ec5a b4780e45d5c1 the MB-SMF refusal of a session that exists is answered with MBS_DIST_SESSION_ALREADY_CREATED, 403");
    const auto overlapping = mbsf::MBSProblemCause::lookup("OVERLAPPING_MBS_SERVICE_AREA");
    CHECK(overlapping.has_value() && listed(*overlapping, "OVERLAPPING_MBS_SERVICE_AREA", 403),
          "4c874c60ec5a b4780e45d5c1 the MB-SMF refusal of an overlapping service area is answered with OVERLAPPING_MBS_SERVICE_AREA, 403");
    const auto not_supported = mbsf::MBSProblemCause::lookup("MBS_SERVICE_AREA_NOT_SUPPORTED");
    CHECK(not_supported.has_value() && listed(*not_supported, "MBS_SERVICE_AREA_NOT_SUPPORTED", 403),
          "4c874c60ec5a b4780e45d5c1 the MB-SMF refusal of a service area it does not support is answered with MBS_SERVICE_AREA_NOT_SUPPORTED, 403");
    const auto not_authorized = mbsf::MBSProblemCause::lookup("MBS_SERVICE_INFO_NOT_AUTHORIZED");
    CHECK(not_authorized.has_value() && listed(*not_authorized, "MBS_SERVICE_INFO_NOT_AUTHORIZED", 403),
          "4c874c60ec5a b4780e45d5c1 the MB-SMF refusal of the service information is answered with MBS_SERVICE_INFO_NOT_AUTHORIZED, 403");
    const auto invalid_info = mbsf::MBSProblemCause::lookup("INVALID_MBS_SERVICE_INFO");
    CHECK(invalid_info.has_value() && listed(*invalid_info, "INVALID_MBS_SERVICE_INFO", 400),
          "5b4926fa7fc5 6e6a04bd230f the MB-SMF refusal of invalid service information is answered with INVALID_MBS_SERVICE_INFO, 400");
    const auto unknown_area = mbsf::MBSProblemCause::lookup("UNKNOWN_MBS_SERVICE_AREA");
    CHECK(unknown_area.has_value() && listed(*unknown_area, "UNKNOWN_MBS_SERVICE_AREA", 404),
          "d73881e0210b the MB-SMF answer that the service area is unknown is answered with UNKNOWN_MBS_SERVICE_AREA, 404");

    /* The six errors are the whole table: no other cause that the MBSF registers for the MBS errors takes a status the table does not give it. */
    const char *const table[] = {"INVALID_MBS_SERVICE_INFO", "MBS_SERVICE_AREA_NOT_SUPPORTED", "MBS_SERVICE_INFO_NOT_AUTHORIZED",
                                 "MBS_DIST_SESSION_ALREADY_CREATED", "OVERLAPPING_MBS_SERVICE_AREA", "UNKNOWN_MBS_SERVICE_AREA"};
    std::set<int> statuses;
    for (const char *name : table) {
        const auto found = mbsf::MBSProblemCause::lookup(name);
        if (found) statuses.insert(found->statusCode());
    }
    CHECK(statuses == std::set<int>({400, 403, 404}), "5b4926fa7fc5 4c874c60ec5a d73881e0210b the application errors answer 400, 403 and 404 and no other status");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
