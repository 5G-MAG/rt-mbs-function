/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: extTgtServAreas is not accepted at Nmb10/Nmb5 unit test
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

/* Covers extservarea::invalidParams(), which the MBSF applies to the body of a create (POST) and of an update (PUT, and PATCH once it is merged into
 * the stored session) of an MBS User Data Ingest Session: a Distribution Session that carries extTgtServAreas is refused, and one that carries
 * tgtServAreas or no service area is accepted. The handlers that call it need a live Open5GS and are not run by the test.
 *
 * Case dd54e8c68c4d. The MBSF is reached at Nmb10/Nmb5, so it is given its service area as a TAI list and/or a Cell ID list (tgtServAreas) and never
 * has an external area to translate. The attribute belongs to N33, where the NEF translates it.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "This attribute may be present only over the N33 interface and only provided by an untrusted/external AF (MBS Application Provider)."
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "This attribute may be present only over the Nmb10/Nmb5 interface and only provided by a trusted/internal AF (i.e. MBS Application Provider)."
 *
 * TS 26.502 V19.6.0 Table 4.5.9-1: "Target service area is signalled to the MBSF at reference point Nmb10/Nmb5 in the form of a Tracking Area Identifier (TAI) list and/or Cell ID list."
 *
 * TS 26.502 V19.6.0 Table 4.5.9-1: "External-facing target service area identification at reference point N33 is translated by the NEF into the appropriate form(s) as required."
 *
 * TS 29.571 V19.8.0 Table 5.9.4.6-1: "This IE may be present only over the N33 interface; it shall not be present over other interfaces."
 */

#include "ExtTgtServAreasRule.hh"

#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MBSUserDataIngSession.h"

#include <cstdio>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MBSDistributionSessionInfo;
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

/* The attribute of the external form: a civic address, as in a body sent over N33. */
static const char *const EXT_AREA =
    "\"extTgtServAreas\":{\"civicAddressList\":[{\"country\":\"UK\",\"A1\":\"England\",\"A3\":\"London\",\"RD\":\"High Street\",\"HNO\":\"121\"}]}";
/* The attribute of the Nmb10/Nmb5 form: a TAI list. */
static const char *const TGT_AREA =
    "\"tgtServAreas\":{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"000001\"}]}";

/** One entry of mbsDisSessInfos, with @p area_attr (an attribute as JSON, or empty) as its service area. */
static std::string session(const std::string &key, const std::string &area_attr)
{
    return "\"" + key + "\":{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\","
           "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\",\"objIngUri\":\"http://media-origin-server:8080/\","
           "\"objAcqIds\":[\"pc_hd_abr_v2_http.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}" +
           (area_attr.empty() ? std::string() : "," + area_attr) + "}";
}

/** An MBS User Data Ingest Session body made of the given mbsDisSessInfos entries. */
static std::string body(const std::string &entries)
{
    return "{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{" + entries + "}}";
}

/** The invalidParams the rule gives for @p json, which is a body as the handlers hand it to the model. */
static std::map<std::string, std::string> params(const std::string &json)
{
    CJson parsed(CJson::parse(json));
    MBSUserDataIngSession ing_session(parsed, true);
    return extservarea::invalidParams(ing_session);
}

static bool names(const std::map<std::string, std::string> &p, const std::string &key)
{
    const auto it = p.find(key);
    return it != p.end() && it->second.find("extTgtServAreas") != std::string::npos;
}

int main(int argc, char *argv[])
{
    /* Create (POST): the body is the request. */
    {
        const auto p = params(body(session("AP_MBS_SESSION_1", EXT_AREA)));
        check(p.size() == 1 && names(p, "mbsDisSessInfos.AP_MBS_SESSION_1.extTgtServAreas"),
              "dd54e8c68c4d a create with extTgtServAreas is refused, and the invalid parameter names the attribute of that Distribution Session");
    }
    check(params(body(session("AP_MBS_SESSION_1", TGT_AREA))).empty(),
          "dd54e8c68c4d a create with tgtServAreas, the TAI list of Nmb10/Nmb5, is accepted");
    check(params(body(session("AP_MBS_SESSION_1", ""))).empty(),
          "dd54e8c68c4d a create with no service area is accepted");
    {
        const auto p = params(body(session("A", EXT_AREA) + "," + session("B", EXT_AREA)));
        check(names(p, "mbsDisSessInfos.A.extTgtServAreas") && names(p, "mbsDisSessInfos.B.extTgtServAreas") && p.size() == 2,
              "dd54e8c68c4d a create with extTgtServAreas on two Distribution Sessions names both, not only the first");
    }
    {
        const auto p = params(body(session("A", TGT_AREA) + "," + session("B", EXT_AREA)));
        check(p.size() == 1 && names(p, "mbsDisSessInfos.B.extTgtServAreas"),
              "dd54e8c68c4d a create names only the Distribution Session that carries extTgtServAreas");
    }

    /* Update (PUT): the body replaces the session, and may add a Distribution Session. */
    {
        const auto p = params(body(session("AP_MBS_SESSION_1", EXT_AREA)));
        check(names(p, "mbsDisSessInfos.AP_MBS_SESSION_1.extTgtServAreas"),
              "dd54e8c68c4d an update that gives an existing Distribution Session extTgtServAreas is refused");
    }
    {
        const auto p = params(body(session("AP_MBS_SESSION_1", TGT_AREA) + "," + session("ADDED", EXT_AREA)));
        check(p.size() == 1 && names(p, "mbsDisSessInfos.ADDED.extTgtServAreas"),
              "dd54e8c68c4d an update that adds a Distribution Session with extTgtServAreas is refused, naming the added one");
    }
    check(params(body(session("AP_MBS_SESSION_1", TGT_AREA) + "," + session("ADDED", TGT_AREA))).empty(),
          "dd54e8c68c4d an update that adds a Distribution Session with tgtServAreas is accepted");

    /* Update (PATCH): the handler merges the patch into the stored session, so what is checked is the whole merged body, and the stored
     * Distribution Sessions, which never held extTgtServAreas, are not named. */
    {
        const auto p = params(body(session("STORED", TGT_AREA) + "," + session("PATCHED", EXT_AREA)));
        check(p.size() == 1 && names(p, "mbsDisSessInfos.PATCHED.extTgtServAreas"),
              "dd54e8c68c4d a patch that gives a Distribution Session extTgtServAreas is refused, and the stored one is not named");
    }

    /* The rule on one Distribution Session. */
    {
        CJson with_ext(CJson::parse("{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\","
                                    "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\",\"objIngUri\":\"http://media-origin-server:8080/\","
                                    "\"objAcqIds\":[\"pc_hd_abr_v2_http.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}," + std::string(EXT_AREA) + "}"));
        MBSDistributionSessionInfo info(with_ext, true);
        const auto reason = extservarea::refusal(info);
        check(reason.has_value() && !reason->empty() && reason->find("extTgtServAreas") != std::string::npos &&
                  reason->find("tgtServAreas") != std::string::npos,
              "dd54e8c68c4d the reason names extTgtServAreas and says tgtServAreas is the form to use");
        info.setExtTgtServAreas(std::nullopt);
        check(!extservarea::refusal(info).has_value(),
              "dd54e8c68c4d a Distribution Session without extTgtServAreas is not refused");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
