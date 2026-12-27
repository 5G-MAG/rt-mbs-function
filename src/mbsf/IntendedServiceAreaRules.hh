#ifndef _MBS_F_INTENDED_SERVICE_AREA_RULES_HH_
#define _MBS_F_INTENDED_SERVICE_AREA_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the Intended Service Areas of Broadcast MBS sessions in the announcement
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

#include <cstdlib>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/TargetServiceArea.h"
#include "openapi/model/TargetServiceArea_geographicAreaList_inner.h"

MBSF_NAMESPACE_START

/** The Intended Service Areas (ISA) that the operator configures for the Broadcast MBS sessions it announces (mbsf.intendedServiceAreas).
 *
 * An ISA is a geographical area, a polygon or a circle, that the NG-RAN signals in SIB27 for the broadcast services of an NTN cell, and that the announcement
 * states as a target service area with a geographicAreaList. The operator names the polygon or the circle by its coordinates, which is what the announcement
 * carries. The MBSF does not read the Intended Service Area Coordinates octets that an Application Provider can give in an MBS Service Area: they go to the
 * MB-SMF as they came (ServiceArea.cc), because the specifications state no encoding rules for them (see the test of case 3f111c4c47de).
 *
 * An ISA of the configuration applies to the Broadcast sessions that name its mbsFSAId, and one without an mbsFSAId is the default for a session that names
 * none, or none that is listed, as the NR frequencies of mbsf.nrParameters do.
 *
 * Basis: 3GPP TS 38.300 V19.5.0, clause 16.14.12.
 */
namespace intendedservicearea {

/** One ISA of the configuration. */
struct Area {
    std::optional<std::string> mbsFSAId;                   /**< The MBS FSA the ISA is for; absent for the default. */
    bool circle = false;                                   /**< A circle, otherwise a polygon. */
    std::vector<std::pair<double, double>> points;         /**< Latitude and longitude in degrees: the vertices of a polygon, or the one centre of a circle. */
    double radius = 0;                                     /**< The radius of a circle in metres. */
};

/** The coordinates of a point: a latitude of -90 to 90 degrees and a longitude of -180 to 180, as TS 29.572 gives GeographicalCoordinates. */
inline std::pair<double, double> parsePoint(const std::string &text, const char *what)
{
    const size_t comma = text.find(',');
    if (comma == std::string::npos) throw std::out_of_range(std::format("Bad configuration value at {}: `{}` is not latitude,longitude", what, text));
    char *end = nullptr;
    const std::string latitude_text(text.substr(0, comma)), longitude_text(text.substr(comma + 1));
    const double latitude = std::strtod(latitude_text.c_str(), &end);
    if (latitude_text.empty() || *end != '\0' || !(latitude >= -90.0 && latitude <= 90.0))
        throw std::out_of_range(std::format("Bad configuration value at {}: the latitude in `{}` is not a number from -90 to 90", what, text));
    const double longitude = std::strtod(longitude_text.c_str(), &end);
    if (longitude_text.empty() || *end != '\0' || !(longitude >= -180.0 && longitude <= 180.0))
        throw std::out_of_range(std::format("Bad configuration value at {}: the longitude in `{}` is not a number from -180 to 180", what, text));
    return {latitude, longitude};
}

/** A polygon given as three to fifteen `latitude,longitude` pairs, separated by spaces or semicolons.
 *
 * Basis: 3GPP TS 29.572 V19.7.0, clause 6.1.6.2.9.
 */
inline Area parsePolygon(const std::optional<std::string> &mbs_fsa_id, const std::string &text)
{
    Area area;
    area.mbsFSAId = mbs_fsa_id;
    size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == ';' || text[pos] == '\t')) pos++;
        if (pos >= text.size()) break;
        size_t end = pos;
        while (end < text.size() && text[end] != ' ' && text[end] != ';' && text[end] != '\t') end++;
        area.points.push_back(parsePoint(text.substr(pos, end - pos), "mbsf.intendedServiceAreas.polygon"));
        pos = end;
    }
    if (area.points.size() < 3 || area.points.size() > 15)
        throw std::out_of_range("Bad configuration value at mbsf.intendedServiceAreas.polygon: a polygon has three to fifteen points");
    return area;
}

/** The largest radius of a circular ISA in metres: 65535 steps of 50 m.
 *
 * Basis: 3GPP TS 38.331 V19.5.0, clause 6.3.1.
 */
static constexpr double kMaxCircleRadius = 65535.0 * 50.0;

/** A circle given as `latitude,longitude,radius`, the radius in metres. */
inline Area parseCircle(const std::optional<std::string> &mbs_fsa_id, const std::string &text)
{
    Area area;
    area.mbsFSAId = mbs_fsa_id;
    area.circle = true;
    const size_t last = text.rfind(',');
    const size_t first = text.find(',');
    if (first == std::string::npos || last == first)
        throw std::out_of_range("Bad configuration value at mbsf.intendedServiceAreas.circle: it is latitude,longitude,radius");
    area.points.push_back(parsePoint(text.substr(0, last), "mbsf.intendedServiceAreas.circle"));
    const std::string radius_text(text.substr(last + 1));
    char *end = nullptr;
    area.radius = std::strtod(radius_text.c_str(), &end);
    if (radius_text.empty() || *end != '\0' || !(area.radius > 0.0 && area.radius <= kMaxCircleRadius))
        throw std::out_of_range("Bad configuration value at mbsf.intendedServiceAreas.circle: the radius in metres is above 0 and at most 3276750");
    return area;
}

/** The areas of @p configured that apply to a session whose MBS FSA id is @p mbs_fsa_id: those that name it, or, when none does, those that name none. */
inline std::vector<Area> select(const std::vector<Area> &configured, const std::optional<std::string> &mbs_fsa_id)
{
    std::vector<Area> found;
    if (mbs_fsa_id) {
        for (const auto &area : configured) {
            if (area.mbsFSAId && *area.mbsFSAId == *mbs_fsa_id) found.push_back(area);
        }
    }
    if (found.empty()) {
        for (const auto &area : configured) {
            if (!area.mbsFSAId) found.push_back(area);
        }
    }
    return found;
}

/** The target service area of the announcement that lists @p areas as its geographicAreaList: a Polygon for a polygon and a PointUncertaintyCircle, with the
 * radius as the uncertainty, for a circle. Gives nothing when there is no area.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.9.
 */
inline std::shared_ptr<reftools::mbsf::TargetServiceArea> targetServiceArea(const std::vector<Area> &areas)
{
    if (areas.empty()) return nullptr;
    auto target = std::make_shared<reftools::mbsf::TargetServiceArea>();
    for (const auto &area : areas) {
        auto coordinates = [](const std::pair<double, double> &point) {
            return std::format("{{\"lon\":{},\"lat\":{}}}", point.second, point.first);
        };
        std::string text;
        if (area.circle) {
            text = std::format("{{\"shape\":\"POINT_UNCERTAINTY_CIRCLE\",\"point\":{},\"uncertainty\":{}}}", coordinates(area.points.front()), area.radius);
        } else {
            text = "{\"shape\":\"POLYGON\",\"pointList\":[";
            bool first = true;
            for (const auto &point : area.points) {
                if (!first) text += ",";
                text += coordinates(point);
                first = false;
            }
            text += "]}";
        }
        auto json = fiveg_mag_reftools::CJson::parse(text);
        target->addGeographicAreaList(std::make_shared<reftools::mbsf::TargetServiceArea_geographicAreaList_inner>(json, false));
    }
    return target;
}

} // namespace intendedservicearea

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_INTENDED_SERVICE_AREA_RULES_HH_ */
