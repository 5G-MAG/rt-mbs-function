/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: reading a DateTime with a time zone offset unit test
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

/* Covers to_time_point_iso8601(), which reads every DateTime that the MBSF takes from a peer or from the provisioning: the startTime and stopTime of an
 * active period (ActivePeriods, which skipped a window it could not read, so the session never became ACTIVE), the timeStamp of a Distribution Session
 * event report and of a subscribed event. It read a time that ends in Z and refused one that ends in an offset, +hh:mm or -hh:mm, although the DateTime
 * of the model admits both: the date-time format is RFC 3339 date-time, whose time-offset is Z or a numeric offset.
 *
 * TS 29.571 V19.8.0 Table 5.2.2-1: “String with format "date-time" as defined in OpenAPI Specification [3]”
 *
 * The instants are compared, not the text: 18:00 at +01:00 and 17:00 at Z are the same instant.
 */

#include "utilities.hh"
#include "IngSessionBodyRules.hh"

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using namespace std::chrono_literals;
using std::chrono::system_clock;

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

/** 2026-12-24T17:00:00Z, the instant that the offset forms below are written to name. */
static system_clock::time_point base()
{
    return std::chrono::sys_days{std::chrono::year{2026} / std::chrono::December / 24} + 17h;
}

static const system_clock::time_point g_failure{};

/** True when @p text is read as the instant @p expected. */
static bool reads_as(const std::string &text, system_clock::time_point expected)
{
    return to_time_point_iso8601(text) == expected;
}

/** True when @p text is refused, which to_time_point_iso8601() reports as the epoch. */
static bool refused(const std::string &text)
{
    return to_time_point_iso8601(text) == g_failure;
}

int main()
{
    /* The forms that were read before: Z, and no time zone designator at all (read as UTC). */
    check(reads_as("2026-12-24T17:00:00Z", base()), "a time with Z is read as UTC");
    check(reads_as("2026-12-24T17:00:00z", base()), "a time with a lower case z is read as UTC");
    check(reads_as("2026-12-24T17:00:00", base()), "a time with no designator is read as UTC, as it was");
    check(reads_as("2026-12-24T17:00:00.250Z", base() + 250ms), "fractional seconds with Z are kept");
    check(reads_as("2026-12-24T17:00:00 ", base()), "trailing white space is allowed, as it was");

    /* A numeric offset is taken off: the instant is the local time minus the offset. */
    check(reads_as("2026-12-24T18:00:00+01:00", base()), "18:00 at +01:00 is 17:00 UTC");
    check(reads_as("2026-12-24T12:00:00-05:00", base()), "12:00 at -05:00 is 17:00 UTC");
    check(reads_as("2026-12-24T22:30:00+05:30", base()), "22:30 at +05:30 is 17:00 UTC, an offset that is not a whole hour");
    check(reads_as("2026-12-24T17:00:00+00:00", base()), "+00:00 is UTC");
    check(reads_as("2026-12-24T17:00:00-00:00", base()), "-00:00 is UTC");
    check(reads_as("2026-12-24T08:15:00-08:45", base()), "the minutes of the offset are applied with the sign of the offset");
    check(reads_as("2026-12-25T07:00:00+14:00", base()), "+14:00 crosses midnight into the next day");
    check(reads_as("2026-12-24T00:00:00+12:00", base() - 29h), "an offset that moves the instant into the previous day");

    /* Fractional seconds are kept with an offset as well. */
    check(reads_as("2026-12-24T18:00:00.250+01:00", base() + 250ms), "fractional seconds with +01:00 are kept");
    check(reads_as("2026-12-24T12:00:00.5-05:00", base() + 500ms), "one fractional digit with -05:00 is kept");
    check(reads_as("2026-12-24T18:00:00.123456+01:00", base() + 123456us), "microseconds with +01:00 are kept");
    check(reads_as("2026-12-24T18:00:00+01:00 ", base()), "trailing white space after an offset is allowed");

    /* Compared as instants: the same instant written two ways is equal, and the order follows the instants, not the text. */
    check(to_time_point_iso8601("2026-12-24T18:00:00+01:00") == to_time_point_iso8601("2026-12-24T17:00:00Z"),
          "the same instant with and without an offset compares equal");
    check(to_time_point_iso8601("2026-12-24T18:00:00+01:00") < to_time_point_iso8601("2026-12-24T17:30:00Z"),
          "18:00 at +01:00 is before 17:30 UTC although its text is later");
    check(to_time_point_iso8601("2026-12-24T13:00:00-05:00") > to_time_point_iso8601("2026-12-24T17:30:00Z"),
          "13:00 at -05:00 is 18:00 UTC, after 17:30 UTC although its text is earlier");

    /* What is not a date-time stays refused. */
    check(refused(""), "an empty string is refused");
    check(refused("garbage"), "text that is not a date-time is refused");
    check(refused("2026-12-24T18:00:00+0100"), "an offset without the colon is refused");
    check(refused("2026-12-24T18:00:00+1:00"), "an offset with a one digit hour is refused");
    check(refused("2026-12-24T18:00:00+01"), "an offset with no minutes is refused");
    check(refused("2026-12-24T18:00:00+24:00"), "an offset of 24 hours is refused");
    check(refused("2026-12-24T18:00:00+01:60"), "an offset of 60 minutes is refused");
    check(refused("2026-12-24T18:00:00+ab:cd"), "an offset that is not numeric is refused");
    check(refused("2026-12-24T18:00:00+01:00x"), "text after the offset is refused");
    check(refused("2026-12-24T18:00:00Zx"), "text after the Z is refused");
    check(refused("2026-12-24T18:00:00+01:00+01:00"), "two offsets are refused");

    /* The update-time validation reads the same time with the same result, so the active periods rule and the scheduler agree. */
    {
        const std::optional<system_clock::time_point> a(ingbody::instantOf("2026-12-24T18:00:00+01:00"));
        const std::optional<system_clock::time_point> b(ingbody::instantOf("2026-12-24T17:00:00Z"));
        check(a.has_value() && b.has_value() && a.value() == b.value() && a.value() == base(),
              "the validation of an update and the scheduler read the same instant from a time with an offset");
        check(!ingbody::instantOf("2026-12-24T18:00:00+01:60").has_value(), "the validation of an update does not read an offset that the scheduler refuses");
    }

    std::printf("Test: DateTime offsets Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
