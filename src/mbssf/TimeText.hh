#ifndef _MBSSF_TIME_TEXT_HH_
#define _MBSSF_TIME_TEXT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the date and time of the JSON bodies of the 5GC service operations
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <chrono>
#include <cstdio>
#include <ctime>
#include <optional>
#include <string>

#include "common.hh"
#include "KeyStore.hh"

MBSSF_NAMESPACE_START

/** An xs:dateTime or an RFC 3339 time in UTC or with an offset, as seconds since the epoch. */
inline std::optional<TimePoint> parseTimeText(const std::string &text)
{
    int year, month, day, hour, minute;
    double second = 0;
    int consumed = 0;
    if (std::sscanf(text.c_str(), "%4d-%2d-%2dT%2d:%2d:%lf%n", &year, &month, &day, &hour, &minute, &second, &consumed) < 6) return std::nullopt;
    std::string rest = text.substr(static_cast<std::size_t>(consumed));
    long offset_seconds = 0;
    if (!rest.empty() && rest != "Z") {
        int oh = 0, om = 0;
        if ((rest[0] != '+' && rest[0] != '-') || std::sscanf(rest.c_str() + 1, "%2d:%2d", &oh, &om) != 2) return std::nullopt;
        offset_seconds = (oh * 3600L + om * 60L) * (rest[0] == '-' ? -1 : 1);
    }
    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_sec = static_cast<int>(second);
    const std::time_t t = timegm(&tm);
    if (t == static_cast<std::time_t>(-1)) return std::nullopt;
    return std::chrono::system_clock::from_time_t(t - offset_seconds);
}


MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_TIME_TEXT_HH_ */
