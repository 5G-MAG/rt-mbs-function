/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the state of a Distribution Session before and at the start of its active period, and the t-line that covers the periods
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

/* Cases 09a306f28524 (no active periods, active until further notice), a19fbea160cb (ESTABLISHED shortly before the start), 3272b255b827 (ACTIVE at the start, or at once when the start is in the past), 47243628da9e
 * (the t-line of an Object Distribution Session) and d88e994ffe92 (the t-line of a Packet Distribution Session), as ActivePeriods and ActivePeriodsRepRule
 * give them for the active periods that the Application Provider provisioned.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: "2. Shortly before the provisioned start date–time of the parent MBS User Data Ingest Session (or immediately if the start date–time is in the past at the point of provisioning) the MBS Distribution Session shall transition into the ESTABLISHED state."
 * TS 26.502 V19.6.0 clause 4.6.1: "3. At the provisioned start date–time of the parent MBS User Data Ingest Session (or immediately if the start date–time is in the past at the point of provisioning) the MBS Distribution Session shall transition into the ACTIVE state."
 * TS 26.517 V19.3.0 clause 6.2.2.1: "- The Start time and End time of the session (SDP t-line) shall indicate a superset of the active times specified in the MBS Schedule Description metadata unit in the service schedule descriptions of the MBS Distribution Session (see clause 5.2.7), if present. If there is no service schedule specified, both values of the SDP t-line should be set to zero indicating undefined times."
 * TS 26.517 V19.3.0 clause 7.2.3.1: "- The Start time and End time of the session (SDP t line) shall indicate a superset of the active times specified in the MBS Schedule Description metadata unit, if present in the service schedule descriptions of the MBS Distribution Session (see clause 5.2.7). If there is no service schedule specified, both values of the SDP t-line should be set to zero indicating undefined times."
 *
 * TS 26.502 V19.6.0 Table 4.5.5-1: "Active periods | 0..* | MBS Application Provider | Periods of time during which the MBS User Data Ingest Session, and all its subordinate MBS Distribution Sessions, are active in the MBS System. If omitted, the MBS User Data Ingest Session and all its subordinate MBS Distribution Sessions are intended to be active until further notice."
 *
 * The period of shortly before is what mbsf.actPeriodEstablishedStateDuration sets (60 seconds by default, the value that the test leaves). The state is
 * the one that currentState() gives at the time of the call, so the windows are placed relative to now. The t-line is made of the activeTimeRange() of the
 * periods (the earliest start and the latest end, nothing at all when there is no schedule), and, with no value, of the zero time of SDP. */

#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include "ActivePeriods.hh"
#include "ActivePeriodsRepRule.hh"
#include "AlwaysActive.hh"
#include "ServiceScheduleDesc.hh"
#include "UserDataIngSession.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistSessionState.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "utilities.hh"

#include <rtsdp/TimingInformation.hh>

#include "AppContextTestSupport.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::MBSUserDataIngSession;
using std::chrono::system_clock;
LIBRTSDP_NAMESPACE_USING(TimingInformation);

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string at(system_clock::time_point when) { return mbsf::time_point_to_iso8601_utc_str(when); }

static std::string ing_body(const std::string &extra)
{
    return std::string("{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{\"A\":{\"mbsDistSessState\":\"INACTIVE\",") +
           "\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}}," + extra + "}";
}

static std::string window(system_clock::time_point start, system_clock::time_point stop)
{
    return "{\"startTime\":\"" + at(start) + "\",\"stopTime\":\"" + at(stop) + "\"}";
}

static int state_of(const std::string &act_periods, mbsf::UserDataIngSession &ing)
{
    CJson json(CJson::parse(ing_body("\"actPeriods\":[" + act_periods + "]")));
    MBSUserDataIngSession provisioned(json, true);
    mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
    DistSessionState inactive;
    inactive = DistSessionState::VAL_INACTIVE;
    return periods.currentState(std::make_optional(std::make_shared<DistSessionState>(inactive))).getValue();
}

static int rule_state_of(system_clock::time_point start, int duration, int interval, mbsf::UserDataIngSession &ing)
{
    CJson json(CJson::parse(ing_body("\"actPeriodsRepRule\":{\"startTime\":\"" + at(start) + "\",\"duration\":" + std::to_string(duration) +
                                     ",\"repetitionInterval\":" + std::to_string(interval) + "}")));
    MBSUserDataIngSession provisioned(json, true);
    mbsf::ActivePeriodsRepRule rule(provisioned.getActPeriodsRepRule(), nullptr, ing);
    DistSessionState inactive;
    inactive = DistSessionState::VAL_INACTIVE;
    return rule.currentState(std::make_optional(std::make_shared<DistSessionState>(inactive))).getValue();
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);

    const auto now = system_clock::now();
    const auto seconds = [](int n) { return std::chrono::seconds(n); };
    std::map<std::string, std::shared_ptr<mbsf::DistributionSessionInfo> > no_sessions;
    mbsf::UserDataIngSession ing("ing-1", "service-1", no_sessions);

    /* actPeriods */
    CHECK(state_of(window(now + seconds(3600), now + seconds(7200)), ing) == DistSessionState::VAL_INACTIVE,
          "a19fbea160cb well before the start the Distribution Session is still INACTIVE");
    CHECK(state_of(window(now + seconds(30), now + seconds(3600)), ing) == DistSessionState::VAL_ESTABLISHED,
          "a19fbea160cb shortly before the provisioned start the Distribution Session is ESTABLISHED");
    CHECK(state_of(window(now - seconds(30), now + seconds(3600)), ing) == DistSessionState::VAL_ACTIVE,
          "3272b255b827 at the start the Distribution Session is ACTIVE");
    CHECK(state_of(window(now - seconds(86400), now + seconds(3600)), ing) == DistSessionState::VAL_ACTIVE,
          "3272b255b827 a start in the past at the point of provisioning gives ACTIVE at once");
    CHECK(state_of(window(now - seconds(7200), now - seconds(3600)), ing) == DistSessionState::VAL_INACTIVE,
          "3272b255b827 a window that is over leaves the Distribution Session INACTIVE");

    /* The next transition of a Distribution Session shortly before the start is the one to ACTIVE at the start. */
    {
        CJson json(CJson::parse(ing_body("\"actPeriods\":[" + window(now + seconds(30), now + seconds(3600)) + "]")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
        const auto next = periods.nextTransition();
        CHECK(next.second.getValue() == DistSessionState::VAL_ACTIVE && next.first.has_value() &&
                  std::chrono::abs(*next.first - (now + seconds(30))) < seconds(2),
              "3272b255b827 shortly before the start the next transition is to ACTIVE, at the provisioned start");
        CJson later(CJson::parse(ing_body("\"actPeriods\":[" + window(now + seconds(3600), now + seconds(7200)) + "]")));
        MBSUserDataIngSession provisioned_later(later, true);
        mbsf::ActivePeriods periods_later(provisioned_later.getActPeriods(), nullptr, ing);
        const auto next_later = periods_later.nextTransition();
        CHECK(next_later.second.getValue() == DistSessionState::VAL_ESTABLISHED && next_later.first.has_value() &&
                  std::chrono::abs(*next_later.first - (now + seconds(3600 - 60))) < seconds(2),
              "a19fbea160cb well before the start the next transition is to ESTABLISHED, shortly before the provisioned start");
    }

    /* actPeriodsRepRule */
    CHECK(rule_state_of(now + seconds(3600), 600, 86400, ing) == DistSessionState::VAL_INACTIVE, "a19fbea160cb a repetition rule that starts in an hour is INACTIVE");
    CHECK(rule_state_of(now + seconds(30), 600, 86400, ing) == DistSessionState::VAL_ESTABLISHED,
          "a19fbea160cb a repetition rule that starts in half a minute is ESTABLISHED");
    CHECK(rule_state_of(now - seconds(30), 600, 86400, ing) == DistSessionState::VAL_ACTIVE, "3272b255b827 a repetition rule that has started is ACTIVE");
    CHECK(rule_state_of(now - seconds(86400 * 3 + 30), 600, 86400, ing) == DistSessionState::VAL_ACTIVE,
          "3272b255b827 the occurrence that is current, days after the first, is ACTIVE");

    /* No active periods provisioned: the Ingest Session is intended to be active until further notice, so no time ends or starts it. */
    {
        mbsf::AlwaysActive always("ing-1");
        const auto next = always.nextTransition();
        CHECK(!next.first.has_value(), "09a306f28524 with no active periods there is no time at which the Distribution Session changes state");
        CHECK(!always.serviceScheduleDescriptions().has_value(), "09a306f28524 with no active periods no schedule is announced, it is active until further notice");
        CHECK(always.currentState(std::nullopt).getValue() == DistSessionState::VAL_ACTIVE, "09a306f28524 with no active periods the Distribution Session is ACTIVE");
        const auto range = always.activeTimeRange();
        CHECK(!range.first.has_value() && !range.second.has_value(), "09a306f28524 with no active periods the active time range has neither a start nor an end");
    }

    /* The t-line covers the active periods. */
    {
        CJson json(CJson::parse(ing_body("\"actPeriods\":[" + window(now + seconds(10000), now + seconds(20000)) + "," + window(now + seconds(1000), now + seconds(30000)) +
                                         "," + window(now + seconds(12000), now + seconds(15000)) + "]")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
        const auto range = periods.activeTimeRange();
        CHECK(range.first.has_value() && range.second.has_value(), "47243628da9e d88e994ffe92 periods give both a start and an end for the t-line");
        if (range.first && range.second) {
            CHECK(std::chrono::abs(*range.first - (now + seconds(1000))) < seconds(2), "47243628da9e d88e994ffe92 the t-line starts at the earliest start of the periods");
            CHECK(std::chrono::abs(*range.second - (now + seconds(30000))) < seconds(2),
                  "47243628da9e d88e994ffe92 the t-line ends at the latest end of the periods, one that encloses the others, not at the end of the last one");
            const auto descriptions = periods.serviceScheduleDescriptions();
            for (const auto &desc : descriptions.value()) {
                const std::optional<std::string> &start = desc->start(), &stop = desc->stop();
                const auto begin = mbsf::to_time_point_iso8601(*start), finish = mbsf::to_time_point_iso8601(*stop);
                CHECK(*range.first <= begin + seconds(1) && *range.second + seconds(1) >= finish,
                      "47243628da9e d88e994ffe92 every service schedule window lies inside the t-line, which is a superset of them");
            }
        }
        const auto timing = TimingInformation::makeTimingInformation(range.first.value_or(TimingInformation::NO_TIMESTAMP),
                                                                     range.second.value_or(TimingInformation::NO_TIMESTAMP));
        CHECK(timing->startTime() == *range.first && timing->endTime() == *range.second, "47243628da9e d88e994ffe92 the t-line holds the start and the end of the periods");
    }
    {
        CJson json(CJson::parse(ing_body("\"suppFeat\":\"0\"")));
        MBSUserDataIngSession provisioned(json, true);
        mbsf::ActivePeriods periods(provisioned.getActPeriods(), nullptr, ing);
        const auto range = periods.activeTimeRange();
        CHECK(!range.first.has_value() && !range.second.has_value(), "47243628da9e d88e994ffe92 with no schedule the periods give no start and no end");
        const auto timing = TimingInformation::makeTimingInformation(range.first.value_or(TimingInformation::NO_TIMESTAMP),
                                                                     range.second.value_or(TimingInformation::NO_TIMESTAMP));
        CHECK(timing->startTime() == TimingInformation::NO_TIMESTAMP && timing->endTime() == TimingInformation::NO_TIMESTAMP &&
                  std::string(*timing).find("t=0 0") != std::string::npos,
              "47243628da9e d88e994ffe92 with no schedule both values of the t-line are zero, undefined times");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
