#ifndef _MBS_F_ING_SESSION_BODY_RULES_HH_
#define _MBS_F_ING_SESSION_BODY_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: rules on the body of an MBS User Data Ingest Session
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

#include <cctype>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "common.hh"
#include "ServTypeAttributeRules.hh"
#include "utilities.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/PacketDistrMethInfo.h"
#include "openapi/model/PktDistributionOperatingMode.h"
#include "openapi/model/PktIngestMethod.h"
#include "openapi/model/TimeWindow.h"

MBSF_NAMESPACE_START

/** The rules on the body of an MBS User Data Ingest Session that the MBSF applies alike to a create (POST) and to an update (PUT, and PATCH once it is
 * merged into the stored session), so that an update cannot give the session what a create would be refused.
 *
 * Pure functions on the provisioning model and on the servType of the parent MBS User Service, so the rules can be exercised without a live Open5GS.
 * The rules on the attributes that depend on servType are those of servTypeViolations() in ServTypeAttributeRules.hh, which this applies to each
 * Distribution Session.
 */
namespace ingbody {

/** The instant @p date_time names, or nothing when it cannot be read.
 *
 * The time zone is Z or an offset of the form +hh:mm or -hh:mm, as the DateTime of the model admits. to_time_point_iso8601() reads the form with Z and
 * not the one with an offset, so the offset is taken off and applied here, which keeps two windows with different offsets comparable.
 */
inline std::optional<std::chrono::system_clock::time_point> instantOf(const std::string &date_time)
{
    std::string local(date_time);
    std::chrono::minutes offset(0);
    const size_t n = local.size();
    if (n >= 6 && (local[n - 6] == '+' || local[n - 6] == '-') && local[n - 3] == ':') {
        const std::string hh(local.substr(n - 5, 2)), mm(local.substr(n - 2, 2));
        if (!std::isdigit(static_cast<unsigned char>(hh[0])) || !std::isdigit(static_cast<unsigned char>(hh[1])) ||
            !std::isdigit(static_cast<unsigned char>(mm[0])) || !std::isdigit(static_cast<unsigned char>(mm[1]))) {
            return std::nullopt;
        }
        offset = std::chrono::hours(std::stoi(hh)) + std::chrono::minutes(std::stoi(mm));
        if (local[n - 6] == '-') offset = -offset;
        local.resize(n - 6);
    }
    const std::chrono::system_clock::time_point instant(to_time_point_iso8601(local));
    if (instant == std::chrono::system_clock::time_point{}) return std::nullopt;
    return instant - offset;
}

/** Why the actPeriods of @p ing_session are refused, empty when they are accepted.
 *
 * The start date-time and the end date-time of the session are the startTime and the stopTime of each time window of actPeriods. A window whose stopTime
 * is earlier than its startTime is refused; one whose stopTime equals its startTime is not prior to it and is left to the scheduler. actPeriodsRepRule
 * has a start time and a duration, which cannot end before it starts. A time that cannot be read is left alone: the model refuses a malformed one, and the scheduler skips the window.
 */
inline std::optional<std::string> actPeriodsRefusal(const reftools::mbsf::MBSUserDataIngSession &ing_session)
{
    const auto &act_periods = ing_session.getActPeriods();
    if (!act_periods.has_value()) return std::nullopt;

    std::string reversed;
    size_t index = 0;
    for (const auto &window : act_periods.value()) {
        const size_t this_index = index++;
        if (!window.has_value() || !window.value()) continue;
        const std::optional<std::chrono::system_clock::time_point> start(instantOf(window.value()->getStartTime()));
        const std::optional<std::chrono::system_clock::time_point> stop(instantOf(window.value()->getStopTime()));
        if (!start.has_value() || !stop.has_value()) continue;
        /* An end date-time prior to the start date-time is an error and the MBSF is to reject it when it is provisioned.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        if (stop.value() < start.value()) {
            if (!reversed.empty()) reversed += ", ";
            reversed += "actPeriods[" + std::to_string(this_index) + "]";
        }
    }
    if (reversed.empty()) return std::nullopt;
    return reversed + ": stopTime is earlier than startTime, so the end date-time is prior to the start date-time";
}

/** Why the packets ingest method of @p info is refused for its operating mode, empty when it is accepted. */
inline std::optional<std::string> pckIngMethodRefusal(const reftools::mbsf::MBSDistributionSessionInfo &info)
{
    const auto &pkt_distr_info = info.getPckDistrInfo();
    if (!pkt_distr_info.has_value() || !pkt_distr_info.value()) return std::nullopt;
    const auto &oper_mode = pkt_distr_info.value()->getOperatingMode();
    const auto &ing_method = pkt_distr_info.value()->getPckIngMethod();
    /* Only UNICAST is applicable to the ingest method of a PACKET_FORWARD_ONLY Distribution Session.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.6. */
    if (oper_mode && ing_method &&
        oper_mode->getValue() == reftools::mbsf::PktDistributionOperatingMode::VAL_PACKET_FORWARD_ONLY &&
        ing_method->getValue() != reftools::mbsf::PktIngestMethod::VAL_UNICAST) {
        return std::string("only UNICAST is applicable when operatingMode is PACKET_FORWARD_ONLY");
    }
    return std::nullopt;
}

/** The invalidParams of an MBS User Data Ingest Session body: the actPeriods as actPeriods, and each attribute of a Distribution Session that the
 * parent MBS User Service's @p serv_type does not permit, or that its operating mode does not permit, as mbsDisSessInfos.<key>.<attribute>, each with
 * its reason. Empty when the body is accepted.
 *
 * For a create the body is the request; for an update it is the PUT body or the stored session with the PATCH merged into it. A Distribution Session
 * entry that is null (a deletion request) has nothing to refuse.
 */
inline std::map<std::string, std::string> invalidParams(const reftools::mbsf::MBSUserDataIngSession &ing_session, const std::string &serv_type)
{
    std::map<std::string, std::string> params;

    const std::optional<std::string> act_periods(actPeriodsRefusal(ing_session));
    if (act_periods.has_value()) params["actPeriods"] = act_periods.value();

    for (const auto &[key, dist_sess_info] : ing_session.getMbsDisSessInfos()) {
        if (!dist_sess_info.has_value() || !dist_sess_info.value()) continue;
        const reftools::mbsf::MBSDistributionSessionInfo &info = *dist_sess_info.value();

        ServTypeAttributes present;
        present.nrRedCapUeInfo = info.getNrRedCapUeInfo().has_value();
        present.mbsFSAId = info.getMbsFSAId().has_value();
        present.restrictedFlag = info.getRestrictedFlag().has_value();
        const auto &session_id = info.getMbsSessionId();
        present.ssmMbsSessionId = session_id.has_value() && session_id.value() && session_id.value()->getSsm().has_value();
        for (const auto &[attr_name, reason] : servTypeViolations(serv_type, present)) {
            params["mbsDisSessInfos." + key + "." + attr_name] = reason;
        }

        const std::optional<std::string> ing_method(pckIngMethodRefusal(info));
        if (ing_method.has_value()) params["mbsDisSessInfos." + key + ".pckDistrInfo.pckIngMethod"] = ing_method.value();
    }
    return params;
}

} // namespace ingbody

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ING_SESSION_BODY_RULES_HH_ */
