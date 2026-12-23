/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Intended Service Areas of a Broadcast MBS session in the announcement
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

/* Case 3f111c4c47de, the Intended Service Area (ISA) of an MBS Broadcast session in the announcement.
 *
 * TS 38.300 V19.5.0 clause 16.14.12: “It may be included in USD within target service area [46].”
 *
 * TS 26.517 V19.3.0 clause 5.2.9: “List of geographic areas in the form of polygons or circles.”
 *
 * The announcement of a Broadcast session carried no ISA: an ISA is a geographical area, and the target service areas of the announcement were only cell and
 * tracking area lists. intendedservicearea:: lists the ISAs the operator configures (mbsf.intendedServiceAreas) for a session's MBS FSA id as one more
 * target service area, whose geographicAreaList has a Polygon for a polygon and a PointUncertaintyCircle for a circle. None is configured by default, and
 * then none is announced.
 *
 * What is not done, and why. The Intended Service Area Coordinates that an Application Provider may give in an MBS Service Area are octets, and no
 * specification states how they are coded:
 *
 * TS 38.413 V19.4.0 clause 9.3.1.273: “Includes the areaCoordinates contained in the IntendedServiceAreaInfo IE as defined in TS 38.331”
 *
 * TS 38.331 V19.5.0 clause 6.3.1 gives the ASN.1 of areaCoordinates, a CHOICE of polygonArea and circleArea, and for the first only
 *
 * TS 38.331 V19.5.0 clause 6.3.1: “polygonArea Parameter type Polygon defined in TS 37.355 [49]. The first/leftmost bit of the first octet contains the most significant bit.”
 *
 * and for the radius of the second
 *
 * TS 38.331 V19.5.0 clause 6.3.1: “radius Each step represents 50m.”
 *
 * The centre of a circleArea is a ReferenceLocation-r17, an OCTET STRING of which TS 38.331 clause 6.3.2 states no content, and no clause gives encoding rules for
 * the CHOICE read by itself (whether the octets are its unaligned PER coding, with the choice index and the length determinants, or only the Polygon). So the
 * MBSF gives those octets on to the MB-SMF as they came, which ServiceArea.cc already does, and does not read them. This is a silence of the specifications,
 * not a gap of the MBSF. */

#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "openapi/model/CJson.hh"
#include "openapi/model/MbsServiceArea.h"

#include "AvailabilityInfo.hh"
#include "IntendedServiceAreaRules.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
namespace isa = com::fiveg_mag::ref_tools::mbsf::intendedservicearea;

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

template <class F>
static bool throws(F &&function)
{
    try {
        function();
    } catch (const std::out_of_range &) {
        return true;
    }
    return false;
}

/** The serialisation without its layout, so that members can be looked for as written. */
static std::string compact(const std::string &json)
{
    std::string result;
    for (char ch : json) if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') result.push_back(ch);
    return result;
}

static bool contains(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

int main(int, char *[])
{
    const std::optional<std::string> none;
    const std::optional<std::string> fsa1("fsa-1"), fsa2("fsa-2");

    /* The coordinates the operator writes. */
    const isa::Area polygon = isa::parsePolygon(fsa1, "47.0,6.0 47.0,7.0;46.0,6.5");
    check(!polygon.circle && polygon.points.size() == 3 && polygon.points[1] == std::make_pair(47.0, 7.0) && polygon.mbsFSAId == fsa1,
          "a polygon is read as latitude,longitude points separated by spaces or semicolons");
    const isa::Area circle = isa::parseCircle(none, "46.2,6.15,5000");
    check(circle.circle && circle.points.size() == 1 && circle.points[0] == std::make_pair(46.2, 6.15) && circle.radius == 5000.0 && !circle.mbsFSAId,
          "a circle is read as latitude,longitude,radius with the radius in metres");
    check(throws([&] { isa::parsePolygon(none, "47.0,6.0 47.0,7.0"); }), "a polygon of two points is refused: it has three to fifteen");
    {
        std::string sixteen;
        for (int i = 0; i < 16; i++) sixteen += std::to_string(40 + i) + ",6.0 ";
        check(throws([&] { isa::parsePolygon(none, sixteen); }), "a polygon of sixteen points is refused");
        check(!throws([&] { isa::parsePolygon(none, sixteen.substr(0, sixteen.rfind("55,6.0"))); }), "a polygon of fifteen points is accepted");
    }
    check(throws([&] { isa::parsePolygon(none, "91.0,6.0 47.0,7.0 46.0,6.5"); }), "a latitude above 90 is refused");
    check(throws([&] { isa::parsePolygon(none, "47.0,181.0 47.0,7.0 46.0,6.5"); }), "a longitude above 180 is refused");
    check(throws([&] { isa::parsePolygon(none, "47.0;6.0 47.0,7.0 46.0,6.5"); }), "a point that is not latitude,longitude is refused");
    check(throws([&] { isa::parsePolygon(none, "north,6.0 47.0,7.0 46.0,6.5"); }), "a latitude that is not a number is refused");
    check(throws([&] { isa::parseCircle(none, "46.2,6.15"); }), "a circle without a radius is refused");
    check(throws([&] { isa::parseCircle(none, "46.2,6.15,0"); }), "a circle of radius 0 is refused");
    check(throws([&] { isa::parseCircle(none, "46.2,6.15,3276751"); }), "a circle larger than 65535 steps of 50 m is refused");
    check(!throws([&] { isa::parseCircle(none, "46.2,6.15,3276750"); }), "a circle of 65535 steps of 50 m is accepted");

    /* Which ISAs a session gets. */
    const std::vector<isa::Area> configured{polygon, isa::parseCircle(none, "46.2,6.15,5000"), isa::parseCircle(fsa2, "45.0,5.0,100")};
    check(isa::select(configured, fsa1).size() == 1 && isa::select(configured, fsa1)[0].mbsFSAId == fsa1, "a session gets the ISAs that name its MBS FSA id");
    check(isa::select(configured, fsa2).size() == 1 && isa::select(configured, fsa2)[0].radius == 100.0, "and not those of another");
    check(isa::select(configured, std::optional<std::string>("fsa-9")).size() == 1 && !isa::select(configured, std::optional<std::string>("fsa-9"))[0].mbsFSAId,
          "a session whose MBS FSA id is not listed gets the one without an MBS FSA id");
    check(isa::select(configured, none).size() == 1 && !isa::select(configured, none)[0].mbsFSAId, "and so does one that names none");
    check(isa::select({}, fsa1).empty(), "with nothing configured a session gets no ISA");

    /* Nothing configured: nothing announced. */
    check(isa::targetServiceArea({}) == nullptr, "no ISA is announced when none is configured");

    /* The announcement. */
    const auto target = isa::targetServiceArea({polygon, circle});
    check(target != nullptr, "an ISA that is configured is announced as a target service area");
    const std::string target_json = compact(target ? target->toJSON(false).serialise() : std::string());
    check(contains(target_json, "geographicAreaList"), "which has a geographicAreaList");
    check(!contains(target_json, "ncgiList") && !contains(target_json, "taiList"), "and no other of the three alternatives");
    check(contains(target_json, "\"shape\":\"POLYGON\"") && contains(target_json, "\"pointList\""), "a polygon is a Polygon with its points");
    check(contains(target_json, "\"lon\":7") && contains(target_json, "\"lat\":46"), "with the longitude and the latitude of each point");
    check(contains(target_json, "\"shape\":\"POINT_UNCERTAINTY_CIRCLE\"") && contains(target_json, "\"uncertainty\":5000"),
          "a circle is a PointUncertaintyCircle with the radius as its uncertainty");

    /* In the availability information of the session, with the areas it has already. */
    {
        const std::optional<std::shared_ptr<reftools::mbsf::MbsServiceArea>> no_area;
        AvailabilityInfo info(no_area, fsa1);
        check(info.targetServiceAreas().has_value() == false || info.targetServiceAreas()->empty(), "a session with no area has no target service area to begin with");
        info.addTargetServiceArea(isa::targetServiceArea(isa::select(configured, fsa1)));
        check(info.targetServiceAreas().has_value() && info.targetServiceAreas()->size() == 1, "the availability information then has the ISA as a target service area");
        const std::string json = compact(info.json(false).serialise());
        check(contains(json, "targetServiceAreas") && contains(json, "geographicAreaList") && contains(json, "POLYGON"),
              "and announces it in targetServiceAreas");
        info.addTargetServiceArea(nullptr);
        check(info.targetServiceAreas().has_value() && info.targetServiceAreas()->size() == 1, "giving it no area adds none");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
