/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the active period attributes of the MBS User Data Ingest Session, of its PATCH bodies and the removal of a Distribution Session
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

/* Cases c3f431d6e7e4 (actPeriods of MBSUserDataIngSession), 82099a7f3f71 (actPeriodsRepRule of MBSUserDataIngSession), f2b98574d46b (actPeriods of
 * MBSUserDataIngSessionPatch), f08c128cd938 (actPeriodsRepRule of MBSUserDataIngSessionPatch), 70d8909b2c13 (actPeriodsRepRule of
 * MBSUserDataIngSessionPatchEnh) and d6288db67b01 (mbsDisSessInfos of MBSUserDataIngSessionPatchEnh): the types that the handlers of the MBSF read a create
 * and a modification of an MBS User Data Ingest Session with. They are the models generated from the OpenAPI file of the same version (TS29580_Nmbsf_
 * MBSUserDataIngestSession.yaml V19.6.0: actPeriods is an array of TimeWindow with minItems 1, actPeriodsRepRule a RepetitionRule (RepetitionRuleRm in the
 * PATCH bodies, which a null removes), and the mbsDisSessInfos of the enhanced PATCH body an object of MBSDistributionSessionInfoRm with minProperties 1), so
 * the test gives each of them the body that the table allows and the one that it does not.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "actPeriods | array(TimeWindow) | O | 1..N | Represents periods of time during which the MBS User Data Ingest Session is active in the MBS System, expressed in the form of a set of time periods (i.e., start time and end time)."
 * TS 29.580 V19.6.0 Table 6.2.6.2.4-1: "actPeriods | array(TimeWindow) | O | 1..N | Represents the updated period(s) of time during which the MBS User Data Ingest Session is active in the MBS System, expressed in the form of a set of time periods (i.e., start time and end time)."
 * TS 29.580 V19.6.0 Table 6.2.6.2.21-1: "mbsDisSessInfos | map(MBSDistributionSessionInfoRm) | O | 1..N | Contains the requested modifications/additions/removals to the set of MBS Distribution Session(s) composing the MBS User Data Ingest Session. The key of the map shall be any unique string encoded value and shall be set to the same value as the one provided during the creation of the targeted MBS Distribution Session."
 *
 * The rules of the table that need the daemon (the merge of a PATCH into the stored session) are not run here. */

#include <cstdio>
#include <string>

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MBSUserDataIngSessionPatch.h"
#include "openapi/model/MBSUserDataIngSessionPatchEnh.h"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::MBSUserDataIngSessionPatch;
using reftools::mbsf::MBSUserDataIngSessionPatchEnh;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static const char *const WINDOW = "{\"startTime\":\"2026-12-24T17:00:00Z\",\"stopTime\":\"2026-12-24T18:00:00Z\"}";
static const char *const RULE = "{\"startTime\":\"2026-12-24T17:00:00Z\",\"duration\":3600,\"repetitionInterval\":86400}";

/* Whether the JSON text is refused by the model T, which is how the handler learns of a body that the data type does not allow. */
template <typename T> static bool refused(const std::string &json)
{
    try {
        CJson parsed(CJson::parse(json));
        T model(parsed, true);
    } catch (const ModelException &) {
        return true;
    }
    return false;
}

static std::string ing_session(const std::string &extra)
{
    return std::string("{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{\"A\":{\"mbsDistSessState\":\"INACTIVE\",") +
           "\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}}" + (extra.empty() ? "" : "," + extra) + "}";
}

int main()
{
    /* MBSUserDataIngSession (create, replace) */
    {
        CJson json(CJson::parse(ing_session(std::string("\"actPeriods\":[") + WINDOW + "," + WINDOW + "]")));
        MBSUserDataIngSession model(json, true);
        CHECK(model.getActPeriods().has_value() && model.getActPeriods()->size() == 2, "c3f431d6e7e4 actPeriods of the Ingest Session holds the time windows that were given");
        CHECK(model.getActPeriods().has_value() && model.getActPeriods()->front().has_value() &&
                  model.getActPeriods()->front().value()->getStartTime() == "2026-12-24T17:00:00Z" && model.getActPeriods()->front().value()->getStopTime() == "2026-12-24T18:00:00Z",
              "c3f431d6e7e4 each window has its start and its end");
        CHECK(!model.getActPeriodsRepRule().has_value(), "c3f431d6e7e4 actPeriods given, no repetition rule is read");
    }
    CHECK(!MBSUserDataIngSession(*std::make_unique<CJson>(CJson::parse(ing_session(""))), true).getActPeriods().has_value(), "c3f431d6e7e4 actPeriods is optional");
    CHECK(refused<MBSUserDataIngSession>(ing_session("\"actPeriods\":[]")), "c3f431d6e7e4 an actPeriods array with no window is refused, the cardinality is 1..N");
    CHECK(refused<MBSUserDataIngSession>(ing_session("\"actPeriods\":[{\"startTime\":\"2026-12-24T17:00:00Z\"}]")), "c3f431d6e7e4 a window with no end is refused");
    {
        CJson json(CJson::parse(ing_session(std::string("\"actPeriodsRepRule\":") + RULE)));
        MBSUserDataIngSession model(json, true);
        CHECK(model.getActPeriodsRepRule().has_value() && model.getActPeriodsRepRule().value() &&
                  model.getActPeriodsRepRule().value()->getStartTime() == "2026-12-24T17:00:00Z" && model.getActPeriodsRepRule().value()->getDuration() == 3600 &&
                  model.getActPeriodsRepRule().value()->getRepetitionInterval() == 86400,
              "82099a7f3f71 actPeriodsRepRule of the Ingest Session is a repetition rule with its start time, duration and interval");
        CHECK(!model.getActPeriods().has_value(), "82099a7f3f71 a repetition rule given, no time windows are read");
    }
    CHECK(refused<MBSUserDataIngSession>(ing_session("\"actPeriodsRepRule\":{\"startTime\":\"2026-12-24T17:00:00Z\",\"duration\":3600}")),
          "82099a7f3f71 a repetition rule without its interval is refused");

    /* MBSUserDataIngSessionPatch */
    {
        CJson json(CJson::parse(std::string("{\"actPeriods\":[") + WINDOW + "]}"));
        MBSUserDataIngSessionPatch patch(json, true);
        CHECK(patch.getActPeriods().has_value() && patch.getActPeriods()->size() == 1 && patch.getActPeriods()->front().has_value() &&
                  patch.getActPeriods()->front().value()->getStopTime() == "2026-12-24T18:00:00Z",
              "f2b98574d46b the PATCH body gives the updated time windows");
    }
    CHECK(refused<MBSUserDataIngSessionPatch>("{\"actPeriods\":[]}"), "f2b98574d46b an updated actPeriods with no window is refused, the cardinality is 1..N");
    {
        CJson json(CJson::parse(std::string("{\"actPeriodsRepRule\":") + RULE + "}"));
        MBSUserDataIngSessionPatch patch(json, true);
        CHECK(patch.getActPeriodsRepRule().has_value() && patch.getActPeriodsRepRule().value() && patch.getActPeriodsRepRule().value()->getDuration() == 3600,
              "f08c128cd938 the PATCH body gives the repetition rule");
        CJson removed(CJson::parse("{\"actPeriodsRepRule\":null}"));
        MBSUserDataIngSessionPatch removal(removed, true);
        CHECK(!removal.getActPeriodsRepRule().has_value() || !removal.getActPeriodsRepRule().value(), "f08c128cd938 a null repetition rule (RepetitionRuleRm) is read, and as no rule");
    }

    /* MBSUserDataIngSessionPatchEnh */
    {
        CJson json(CJson::parse(std::string("{\"actPeriodsRepRule\":") + RULE + "}"));
        MBSUserDataIngSessionPatchEnh patch(json, true);
        CHECK(patch.getActPeriodsRepRule().has_value() && patch.getActPeriodsRepRule().value() && patch.getActPeriodsRepRule().value()->getRepetitionInterval() == 86400,
              "70d8909b2c13 the enhanced PATCH body gives the repetition rule");
        CJson removed(CJson::parse("{\"actPeriodsRepRule\":null}"));
        MBSUserDataIngSessionPatchEnh removal(removed, true);
        CHECK(!removal.getActPeriodsRepRule().has_value() || !removal.getActPeriodsRepRule().value(), "70d8909b2c13 a null repetition rule is read, and as no rule");
    }
    {
        const std::string modified = "{\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
                                     std::string("\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}");
        CJson json(CJson::parse("{\"mbsDisSessInfos\":{\"B\":" + modified + "}}"));
        MBSUserDataIngSessionPatchEnh patch(json, true);
        const auto &infos = patch.getMbsDisSessInfos();
        CHECK(infos.has_value() && infos->size() == 1 && infos->count("B") == 1, "d6288db67b01 the enhanced PATCH body names the Distribution Sessions that it modifies, by their key");
        CHECK(infos.has_value() && infos->count("B") == 1 && infos->at("B").has_value() && infos->at("B").value(),
              "d6288db67b01 an entry that is an object is a modification of the Distribution Session of that key");
    }
    CHECK(refused<MBSUserDataIngSessionPatchEnh>("{\"mbsDisSessInfos\":{}}"), "d6288db67b01 an mbsDisSessInfos with no entry is refused, the cardinality is 1..N");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
