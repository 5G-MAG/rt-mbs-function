/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Service Schedule Descriptions that announce the active periods of an Ingest Session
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

/* Cases 72af686f0f62 (start), 4e191bfe135c (stop), 303baca4bd73 (repetitionRule), b29dcb8f7229 (startTime), 81428048a723 (duration) and b58351096179
 * (repetitionInterval), the Service Schedule Description that the MBSF announces for the active periods that the Application Provider provisioned: a
 * window (actPeriods) is announced as a start and a stop, a repetition rule (actPeriodsRepRule) as a repetitionRule, never both on one object, and the
 * three properties of the repetition rule are the ones that were provisioned.
 *
 * TS 26.517 V19.3.0 Table 5.2.7-1: "start | DateTime | C | 1 | The start date–time of this MBS User Service Session instance. If present, stop shall also be present. This property shall be mutually exclusive with repetitionRule."
 * TS 26.517 V19.3.0 Table 5.2.7-1: "stop | DateTime | C | 1 | The stop date–time of this MBS User Service Session instance. If present, start shall also be present. This property shall be mutually exclusive with repetitionRule."
 * TS 26.517 V19.3.0 Table 5.2.7-1: "repetitionRule | RepetitionRule | C | 1 | A rule describing the periodic active time(s) of this MBS User Service Session instance. This property shall be mutually exclusive with start and stop."
 * TS 26.517 V19.3.0 Table 5.2.7-2: "startTime | DateTime | M | 1 | The absolute start date–time of the first occurrence of this period."
 * TS 26.517 V19.3.0 Table 5.2.7-2: "duration | DurationSec | M | 1 | The duration of each occurrence of this period."
 * TS 26.517 V19.3.0 Table 5.2.7-2: "repetitionInterval | DurationSec | M | 1 | The time between occurrences of the period."
 *
 * The OpenAPI file of the same version (TS26517_MBSUserServiceAnnouncement.yaml) says the same as the tables: ServiceScheduleDescription requires id and
 * version and is a oneOf of [start, stop] and [repetitionRule], and RepetitionRule requires startTime, duration and repetitionInterval.
 *
 * The objects are the ones ActivePeriods and ActivePeriodsRepRule give for the provisioned periods of an Ingest Session, which is what the User Service
 * Description of the announcement is made from. */

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include "ActivePeriods.hh"
#include "ActivePeriodsRepRule.hh"
#include "ServiceScheduleDesc.hh"
#include "UserDataIngSession.hh"
#include "utilities.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/RepetitionRule.h"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::RepetitionRule;

/* Link seam, not test behaviour: the Service Schedule Descriptions of a time window are made by a builder that reads the configured time before which a
 * Distribution Session is established (App::self().context()), so the App is the minimal one of AppContextTestSupport.hh. */
#include "AppContextTestSupport.hh"

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static bool has_key(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return true;
    }
    return false;
}

static CJson member(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return object.index(i);
    }
    return CJson::newObject();
}

/* The body of an Ingest Session with the given extra attributes, as the model reads it. */
static std::string ing_body(const std::string &extra)
{
    return std::string("{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{\"A\":{\"mbsDistSessState\":\"INACTIVE\",") +
           "\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}}," + extra + "}";
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);

    std::map<std::string, std::shared_ptr<mbsf::DistributionSessionInfo> > no_sessions;
    mbsf::UserDataIngSession ing("ing-1", "service-1", no_sessions);

    /* A window of actPeriods is announced as a start and a stop. */
    {
        CJson json(CJson::parse(ing_body("\"actPeriods\":[{\"startTime\":\"2026-12-24T17:00:00Z\",\"stopTime\":\"2026-12-24T18:00:00Z\"}]")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
        const auto descs = periods.serviceScheduleDescriptions();
        CHECK(descs.has_value() && descs->size() == 1, "72af686f0f62 4e191bfe135c one window of actPeriods gives one Service Schedule Description");
        if (descs && descs->size() == 1) {
            const CJson object(descs->front()->json(false));
            CHECK(has_key(object, "start") && has_key(object, "stop"),
                  "72af686f0f62 4e191bfe135c the Service Schedule Description of a window has start and stop together");
            CHECK(!has_key(object, "repetitionRule"), "72af686f0f62 4e191bfe135c start and stop are mutually exclusive with repetitionRule");
            CHECK(has_key(object, "id") && has_key(object, "version"), "72af686f0f62 4e191bfe135c id and version, mandatory in the table, are present");
            const CJson start(member(object, "start")), stop(member(object, "stop"));
            CHECK(start.isString() && mbsf::to_time_point_iso8601(start.stringValue()) == mbsf::to_time_point_iso8601("2026-12-24T17:00:00Z"),
                  "72af686f0f62 start is the startTime of the window, as the same instant");
            CHECK(stop.isString() && mbsf::to_time_point_iso8601(stop.stringValue()) == mbsf::to_time_point_iso8601("2026-12-24T18:00:00Z"),
                  "4e191bfe135c stop is the stopTime of the window, as the same instant");
        }
    }

    /* Two windows are two instances, each with a start and a stop of its own. */
    {
        CJson json(CJson::parse(ing_body("\"actPeriods\":[{\"startTime\":\"2026-12-25T17:00:00Z\",\"stopTime\":\"2026-12-25T18:00:00Z\"},"
                                         "{\"startTime\":\"2026-12-24T17:00:00Z\",\"stopTime\":\"2026-12-24T18:00:00Z\"}]")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
        const auto descs = periods.serviceScheduleDescriptions();
        bool all_pairs = descs.has_value() && descs->size() == 2;
        if (descs) {
            for (const auto &desc : *descs) {
                const CJson object(desc->json(false));
                all_pairs = all_pairs && has_key(object, "start") && has_key(object, "stop") && !has_key(object, "repetitionRule");
            }
        }
        CHECK(all_pairs, "72af686f0f62 4e191bfe135c every window of several is announced with start and stop and without repetitionRule");
    }

    /* A repetition rule is announced as repetitionRule alone, with the three properties as they were provisioned. */
    {
        CJson json(CJson::parse(ing_body("\"actPeriodsRepRule\":{\"startTime\":\"2026-12-24T17:00:00Z\",\"duration\":3600,\"repetitionInterval\":86400}")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriodsRepRule rule(provisioned.getActPeriodsRepRule(), nullptr, ing);
        const auto descs = rule.serviceScheduleDescriptions();
        CHECK(descs.has_value() && descs->size() == 1, "303baca4bd73 a repetition rule gives one Service Schedule Description");
        if (descs && descs->size() == 1) {
            const CJson object(descs->front()->json(false));
            CHECK(has_key(object, "repetitionRule"), "303baca4bd73 the Service Schedule Description of a repetition rule has repetitionRule");
            CHECK(!has_key(object, "start") && !has_key(object, "stop"), "303baca4bd73 repetitionRule is mutually exclusive with start and stop");
            CHECK(has_key(object, "id") && has_key(object, "version"), "303baca4bd73 id and version, mandatory in the table, are present");
            const CJson announced(member(object, "repetitionRule"));
            const CJson start_time(member(announced, "startTime")), duration(member(announced, "duration")), interval(member(announced, "repetitionInterval"));
            CHECK(start_time.isString() && std::string(start_time.stringValue()) == "2026-12-24T17:00:00Z", "b29dcb8f7229 startTime is the provisioned start of the first occurrence");
            CHECK(duration.isNumber() && duration.numberValue() == 3600, "81428048a723 duration is the provisioned duration of each occurrence");
            CHECK(interval.isNumber() && interval.numberValue() == 86400, "b58351096179 repetitionInterval is the provisioned time between occurrences");
            CHECK(announced.arraySize() == 3, "b29dcb8f7229 81428048a723 b58351096179 the repetition rule has the three mandatory properties and no other");
        }
    }

    /* Nothing provisioned, nothing announced. */
    {
        CJson json(CJson::parse(ing_body("\"suppFeat\":\"0\"")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriodsRepRule rule(provisioned.getActPeriodsRepRule(), nullptr, ing);
        CHECK(!rule.serviceScheduleDescriptions().has_value(), "303baca4bd73 without a repetition rule no repetitionRule is announced");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
