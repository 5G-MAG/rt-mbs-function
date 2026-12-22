/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Common utility functions
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
 * Author(s): David Waring <david.waring2@bbc.co.uk>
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
#include <cctype>
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <sstream>
#include <regex>

#include "ogs-core.h"
#include "ogs-proto.h"

#include "common.hh"

#include "utilities.hh"

MBSF_NAMESPACE_START

std::string trim_slashes(const std::string &path)
{
    size_t start = path.starts_with('/') ? 1 : 0;
    size_t end = path.ends_with('/') ? path.size() - 1 : path.size();

    return path.substr(start, end - start);
}

std::string time_point_to_http_datetime_str(const std::chrono::system_clock::time_point &datetime)
{
    return std::format("{0:%a}, {0:%d} {0:%b} {0:%Y} {0:%T} GMT", datetime);
}

std::string time_point_to_iso8601_utc_str(const std::chrono::system_clock::time_point &datetime)
{
    std::ostringstream oss;
    auto datetime_us = std::chrono::time_point_cast<std::chrono::microseconds>(datetime);
    oss.imbue(std::locale("C"));
    oss << std::format("{0:%F}T{0:%T}Z", datetime_us);
    return oss.str();
}

/* A DateTime is an RFC 3339 date-time, so its time zone is Z or an offset +hh:mm or -hh:mm, and the offset is applied to give the instant it names.
   Basis: 3GPP TS 29.571 V19.8.0, clause 5.2.2. */
std::chrono::system_clock::time_point to_time_point_iso8601(const std::string &datetime)
{
    using sys_us = std::chrono::time_point<std::chrono::system_clock, std::chrono::microseconds>;
    sys_us tp_us;

    std::istringstream iss(datetime);
    iss >> std::chrono::parse("%Y-%m-%dT%H:%M:%S", tp_us);

    if (iss.fail()) {
        return std::chrono::system_clock::time_point{}; // epoch indicates failure
    }

    // What follows the seconds: nothing, Z (or z), or an offset, and only trailing whitespace after that.
    std::string zone;
    if (!iss.eof()) std::getline(iss, zone);
    while (!zone.empty() && std::isspace(static_cast<unsigned char>(zone.front()))) zone.erase(zone.begin());
    while (!zone.empty() && std::isspace(static_cast<unsigned char>(zone.back()))) zone.pop_back();

    std::chrono::minutes offset(0);
    if (zone.empty() || zone == "Z" || zone == "z") {
        // UTC, or no designator
    } else if (zone.size() == 6 && (zone[0] == '+' || zone[0] == '-') && zone[3] == ':' &&
               std::isdigit(static_cast<unsigned char>(zone[1])) && std::isdigit(static_cast<unsigned char>(zone[2])) &&
               std::isdigit(static_cast<unsigned char>(zone[4])) && std::isdigit(static_cast<unsigned char>(zone[5]))) {
        const int hours = (zone[1] - '0') * 10 + (zone[2] - '0');
        const int minutes = (zone[4] - '0') * 10 + (zone[5] - '0');
        if (hours > 23 || minutes > 59) return std::chrono::system_clock::time_point{}; // not a time-numoffset
        offset = std::chrono::hours(hours) + std::chrono::minutes(minutes);
        if (zone[0] == '-') offset = -offset;
    } else {
        return std::chrono::system_clock::time_point{}; // leftover characters -> failure
    }

    // Convert microsecond-precision sys_time to system_clock::time_point; the local time minus its offset is the instant
    return std::chrono::time_point_cast<std::chrono::system_clock::duration>(tp_us) - offset;
}

std::string time_t_to_str(time_t time)
{
    std::tm tm{};
#if defined(_WIN32) || defined(_WIN64)
    if (localtime_s(&tm, &time) != 0) return std::string();
#else
    if (localtime_r(&time, &tm) == nullptr) return std::string();
#endif

    char buf[64];
    if (std::strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y\n", &tm) == 0) {
        return std::string();
    }
    return std::string(buf);
}

bool validate_mbr(const std::string &mbr) {
    static const std::regex mbr_regex(R"(^\s*[0-9]+(?:\.[0-9]+)?\s*(bps|Kbps|Mbps|Gbps|Tbps)\s*$)",
                               std::regex::ECMAScript | std::regex::icase);
    return std::regex_match(mbr, mbr_regex);
}

std::optional<uint64_t> tmgi_announcement_value(const ogs_plmn_id_t &plmn, const std::string &mbs_service_id)
{
    uint64_t mbs_service_id_val;

    try {
        std::size_t consumed = 0;
        mbs_service_id_val = std::stoull(mbs_service_id, &consumed, 16);
        if (consumed != mbs_service_id.length()) throw std::invalid_argument("trailing characters");
    } catch (const std::exception &ex) {
        ogs_error("TMGI MBS Service ID [%s] is not a hexadecimal value: %s", mbs_service_id.c_str(), ex.what());
        return std::nullopt;
    }

    /* The MBS Service ID is octets 3 to 5 and the PLMN digits octets 6 to 8, with octet 3 the most
       significant, so the octets go in in the order ogs_plmn_id_t itself stores them:

         octet 6 = (mcc2 << 4) | mcc1
         octet 7 = (mnc1 << 4) | mcc3
         octet 8 = (mnc3 << 4) | mnc2

       ogs_plmn_id_t (open5gs lib/proto/types.h) is the encoded three octets, not the digits in
       reading order: its mnc1 field is the octet-7 nibble, which TS 24.008 calls MNC digit 3 and
       which ogs_plmn_id_build() fills with 0xF for a two-digit MNC. Reading mnc1/mnc2/mnc3 as MNC
       digits 1/2/3 puts the MNC in the wrong nibbles of the announced TMGI. */
    return (mbs_service_id_val << 24) + (plmn.mcc2 << 20) + (plmn.mcc1 << 16) +
           (plmn.mnc1 << 12) + (plmn.mcc3 << 8) + (plmn.mnc3 << 4) + plmn.mnc2;
}




MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
