/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: validation of an MBS User Data Ingest Session body on create, PUT and PATCH unit test
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* Covers ingbody::invalidParams(), which the MBSF applies to the body of a create (POST) and of an update (PUT, and PATCH once it is merged into
 * the stored session) of an MBS User Data Ingest Session. Before it, the create refused the attributes of the three cases that follow the first, and
 * PUT and PATCH, which go through processUserDataIngSessionUpdate() and never reached the create's checks, accepted them; none of the three refused an
 * actPeriods window that ends before it starts. The handlers need a live Open5GS and are not run by the test: the rule is a function of the body and
 * of the servType of the parent MBS User Service.
 *
 * Case 0d52ac98a8c2 (ProjectTrackers card 274), the active periods of the session. The start date-time and the end date-time of the parent MBS User
 * Data Ingest Session are the startTime and stopTime of each time window of actPeriods (TS 29.580 V19.6.0 Table 6.2.6.2.2-1); actPeriodsRepRule
 * gives a start time and a duration, which cannot end before it starts.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: "It is an error for the end date–time of the parent MBS User Data Ingest Session to be prior to the start date–time. The MBSF shall reject such a configuration at the time of provisioning."
 *
 * Case 6207ab08f0b5 (card 601), restrictedFlag.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "This attribute may be present only if the parent MBS User Service is of multicast service type."
 *
 * Case 0f2289ca160f (card 601), mbsFSAId.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "This attribute may be present only if the parent MBS User Service is of broadcast service type."
 *
 * Case 30205df578a9 (card 601), pckIngMethod.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.6-1: “When the "operatingMode" attribute is set to "PACKET_FORWARD_ONLY", only the value "UNICAST" is applicable for this attribute.”
 */

#include "IngSessionBodyRules.hh"

#include "openapi/model/MBSUserDataIngSession.h"

#include <cstdio>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MBSUserDataIngSession;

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

/** One entry of mbsDisSessInfos of the Object Distribution Method, with @p extra (attributes as JSON, or empty) added to it. */
static std::string obj_session(const std::string &key, const std::string &extra = std::string())
{
    return "\"" + key + "\":{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\","
           "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\",\"objIngUri\":\"http://media-origin-server:8080/\","
           "\"objAcqIds\":[\"pc_hd_abr_v2_http.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}" +
           (extra.empty() ? std::string() : "," + extra) + "}";
}

/** One entry of mbsDisSessInfos of the Packet Distribution Method, with the given operating mode and packets ingest method. */
static std::string pck_session(const std::string &key, const std::string &operating_mode, const std::string &ingest_method)
{
    return "\"" + key + "\":{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"PACKET\","
           "\"pckDistrInfo\":{\"operatingMode\":\"" + operating_mode + "\",\"pckIngMethod\":\"" + ingest_method + "\","
           "\"ingEndpointAddrs\":{\"afEgressTunAddr\":{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":5004}}}}";
}

/** An MBS User Data Ingest Session body made of the given mbsDisSessInfos entries and, if not empty, of @p top (attributes of the session as JSON). */
static std::string body(const std::string &entries, const std::string &top = std::string())
{
    return "{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{" + entries + "}" +
           (top.empty() ? std::string() : "," + top) + "}";
}

/** The actPeriods attribute made of the given time windows, each as the pair of its startTime and its stopTime. */
static std::string windows(std::initializer_list<std::pair<const char *, const char *> > times)
{
    std::string json("\"actPeriods\":[");
    bool first = true;
    for (const auto &[start, stop] : times) {
        if (!first) json += ",";
        first = false;
        json += std::string("{\"startTime\":\"") + start + "\",\"stopTime\":\"" + stop + "\"}";
    }
    return json + "]";
}

/** The invalidParams the rule gives for @p json, which is a body as the handlers hand it to the model, on a parent MBS User Service of @p serv_type. */
static std::map<std::string, std::string> params(const std::string &json, const std::string &serv_type)
{
    CJson parsed(CJson::parse(json));
    MBSUserDataIngSession ing_session(parsed, true);
    return ingbody::invalidParams(ing_session, serv_type);
}

static bool has(const std::map<std::string, std::string> &p, const std::string &key)
{
    const auto it = p.find(key);
    return it != p.end() && !it->second.empty();
}

int main(int argc, char *argv[])
{
    /* ---- Case 0d52ac98a8c2: an end date-time prior to the start date-time. ---- */
    {
        const std::string reversed(windows({{"2026-12-24T18:00:00Z", "2026-12-24T17:00:00Z"}}));
        const auto create = params(body(obj_session("A"), reversed), "BROADCAST");
        check(create.size() == 1 && has(create, "actPeriods"),
              "0d52ac98a8c2 a create or a PUT whose actPeriods window ends before it starts is refused, naming actPeriods");
        check(has(create, "actPeriods") && create.at("actPeriods").find("stopTime") != std::string::npos &&
                  create.at("actPeriods").find("startTime") != std::string::npos,
              "0d52ac98a8c2 the reason names startTime and stopTime");
        /* The merged body of a PATCH that gives actPeriods, the Distribution Sessions being the stored ones. */
        const auto patch = params(body(obj_session("STORED"), reversed), "MULTICAST");
        check(patch.size() == 1 && has(patch, "actPeriods"),
              "0d52ac98a8c2 a PATCH of actPeriods that ends a window before it starts is refused once merged, and the stored Distribution Session is not named");
    }
    check(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00Z", "2026-12-24T18:00:00Z"}})), "BROADCAST").empty(),
          "0d52ac98a8c2 an actPeriods window that ends after it starts is accepted");
    check(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00Z", "2026-12-24T17:00:00Z"}})), "BROADCAST").empty(),
          "0d52ac98a8c2 an end date-time equal to the start date-time is not prior to it, so it is not refused");
    check(has(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00Z", "2026-12-23T18:00:00Z"}})), "BROADCAST"), "actPeriods"),
          "0d52ac98a8c2 an end date-time on an earlier day than the start date-time is refused");
    check(has(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00.500Z", "2026-12-24T17:00:00.250Z"}})), "BROADCAST"), "actPeriods"),
          "0d52ac98a8c2 an end date-time earlier by a fraction of a second is refused");
    check(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00.250Z", "2026-12-24T17:00:00.500Z"}})), "BROADCAST").empty(),
          "0d52ac98a8c2 an end date-time later by a fraction of a second is accepted");
    {
        const auto p = params(body(obj_session("A"), windows({{"2026-12-24T10:00:00Z", "2026-12-24T11:00:00Z"},
                                                               {"2026-12-25T12:00:00Z", "2026-12-25T11:00:00Z"}})), "BROADCAST");
        check(p.size() == 1 && has(p, "actPeriods") && p.at("actPeriods").find("[1]") != std::string::npos &&
                  p.at("actPeriods").find("[0]") == std::string::npos,
              "0d52ac98a8c2 one window in order and one reversed: refused, and the reason names the second window and not the first");
    }
    check(params(body(obj_session("A"), windows({{"2026-12-24T18:00:00+01:00", "2026-12-24T17:30:00Z"}})), "BROADCAST").empty(),
          "0d52ac98a8c2 the instants are compared, not the text: 18:00 at +01:00 is 17:00 UTC, so an end at 17:30 UTC is after it");
    check(has(params(body(obj_session("A"), windows({{"2026-12-24T17:00:00Z", "2026-12-24T17:30:00+01:00"}})), "BROADCAST"), "actPeriods"),
          "0d52ac98a8c2 17:30 at +01:00 is 16:30 UTC, so an end there is prior to a start at 17:00 UTC and is refused");
    check(has(params(body(obj_session("A"), windows({{"2026-12-24T10:00:00-05:00", "2026-12-24T09:00:00-05:00"}})), "BROADCAST"), "actPeriods"),
          "0d52ac98a8c2 a reversed window given with a time zone offset is refused");
    check(params(body(obj_session("A"), windows({{"2026-12-24T10:00:00Z", "2026-12-24T11:00:00Z"},
                                                   {"2026-12-25T11:00:00Z", "2026-12-25T12:00:00Z"}})), "BROADCAST").empty(),
          "0d52ac98a8c2 several windows each ending after it starts are accepted, whatever their order");
    check(params(body(obj_session("A")), "BROADCAST").empty(),
          "0d52ac98a8c2 a body with no actPeriods is accepted");
    check(params(body(obj_session("A"), "\"actPeriodsRepRule\":{\"startTime\":\"2026-12-24T17:00:00Z\",\"duration\":3600,\"repetitionInterval\":86400}"),
                 "BROADCAST").empty(),
          "0d52ac98a8c2 a repetition rule, which has a start time and a duration and so no end date-time, is accepted");

    /* ---- Case 6207ab08f0b5: restrictedFlag only for a multicast service. ---- */
    {
        const std::string restricted(obj_session("A", "\"restrictedFlag\":true"));
        const auto p = params(body(restricted), "BROADCAST");
        check(p.size() == 1 && has(p, "mbsDisSessInfos.A.restrictedFlag"),
              "6207ab08f0b5 a body with restrictedFlag on a BROADCAST service is refused, naming the attribute of that Distribution Session");
        check(has(params(body(restricted), ""), "mbsDisSessInfos.A.restrictedFlag"),
              "6207ab08f0b5 restrictedFlag is refused when the service type is unknown");
        check(params(body(restricted), "MULTICAST").empty(),
              "6207ab08f0b5 restrictedFlag on a MULTICAST service is accepted");
        check(params(body(obj_session("A")), "BROADCAST").empty(),
              "6207ab08f0b5 a BROADCAST body without restrictedFlag is accepted");
        const auto merged = params(body(obj_session("STORED") + "," + obj_session("PATCHED", "\"restrictedFlag\":false")), "BROADCAST");
        check(merged.size() == 1 && has(merged, "mbsDisSessInfos.PATCHED.restrictedFlag"),
              "6207ab08f0b5 a PATCH that gives a Distribution Session restrictedFlag false on a BROADCAST service is refused, the stored one is not named");
    }

    /* ---- Case 0f2289ca160f: mbsFSAId only for a broadcast service. ---- */
    {
        const std::string fsa(obj_session("A", "\"mbsFSAId\":\"3F9B8A\""));
        const auto p = params(body(fsa), "MULTICAST");
        check(p.size() == 1 && has(p, "mbsDisSessInfos.A.mbsFSAId"),
              "0f2289ca160f a body with mbsFSAId on a MULTICAST service is refused, naming the attribute of that Distribution Session");
        check(params(body(fsa), "BROADCAST").empty(),
              "0f2289ca160f mbsFSAId on a BROADCAST service is accepted");
        check(params(body(obj_session("A")), "MULTICAST").empty(),
              "0f2289ca160f a MULTICAST body without mbsFSAId is accepted");
        const auto added = params(body(obj_session("STORED", "\"mbsFSAId\":\"3F9B8A\"") + "," + obj_session("ADDED", "\"mbsFSAId\":\"3F9B8B\"")), "MULTICAST");
        check(added.size() == 2 && has(added, "mbsDisSessInfos.STORED.mbsFSAId") && has(added, "mbsDisSessInfos.ADDED.mbsFSAId"),
              "0f2289ca160f every Distribution Session that carries mbsFSAId on a MULTICAST service is named, not only the first");
    }

    /* ---- Case 30205df578a9: PACKET_FORWARD_ONLY allows only the UNICAST ingest method. ---- */
    {
        const auto p = params(body(pck_session("A", "PACKET_FORWARD_ONLY", "MULTICAST")), "BROADCAST");
        check(p.size() == 1 && has(p, "mbsDisSessInfos.A.pckDistrInfo.pckIngMethod"),
              "30205df578a9 PACKET_FORWARD_ONLY with the MULTICAST ingest method is refused, naming pckIngMethod of that Distribution Session");
        check(params(body(pck_session("A", "PACKET_FORWARD_ONLY", "UNICAST")), "BROADCAST").empty(),
              "30205df578a9 PACKET_FORWARD_ONLY with the UNICAST ingest method is accepted");
        check(params(body(pck_session("A", "PACKET_PROXY", "MULTICAST")), "BROADCAST").empty(),
              "30205df578a9 PACKET_PROXY with the MULTICAST ingest method is accepted, the restriction is that of PACKET_FORWARD_ONLY");
        check(params(body(pck_session("A", "PACKET_PROXY", "UNICAST")), "BROADCAST").empty(),
              "30205df578a9 PACKET_PROXY with the UNICAST ingest method is accepted");
        const auto merged = params(body(pck_session("STORED", "PACKET_FORWARD_ONLY", "UNICAST") + "," +
                                        pck_session("PATCHED", "PACKET_FORWARD_ONLY", "MULTICAST")), "MULTICAST");
        check(merged.size() == 1 && has(merged, "mbsDisSessInfos.PATCHED.pckDistrInfo.pckIngMethod"),
              "30205df578a9 a PATCH that gives a Distribution Session PACKET_FORWARD_ONLY and MULTICAST is refused once merged, the stored one is not named");
    }

    /* The rules apply together: each violation is reported, so that one response names them all. */
    {
        const auto p = params(body(obj_session("A", "\"restrictedFlag\":true") + "," + pck_session("B", "PACKET_FORWARD_ONLY", "MULTICAST"),
                                   windows({{"2026-12-24T18:00:00Z", "2026-12-24T17:00:00Z"}})), "BROADCAST");
        check(p.size() == 3 && has(p, "actPeriods") && has(p, "mbsDisSessInfos.A.restrictedFlag") &&
                  has(p, "mbsDisSessInfos.B.pckDistrInfo.pckIngMethod"),
              "0d52ac98a8c2 6207ab08f0b5 30205df578a9 a body that breaks all three is refused with all three named");
    }

    std::printf("Test: IngSessionBodyRules Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
