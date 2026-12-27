/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the identifiers and versions of the Service Schedule Descriptions of the active periods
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

/* Case 6e1e79e7c04f, the identifier of a Service Schedule Description.
 *
 * TS 26.517 V19.3.0 clause 5.2.7: “An identifier for the MBS User Service Session instance described by this object, unique within the scope of the MBS System. This value is invariant across all versions of the object.”
 * TS 26.517 V19.3.0 clause 5.2.7: “The Service Schedule Description object with the highest version number shall take priority, such that schedule parameters received prior to the MBS Distribution Session are regarded as "initial defaults", and schedule parameters received during the MBS Distribution Session overwrite the earlier received schedule parameters.”
 * TS 26.517 V19.3.0 clause 5.2.7: “The value increases monotonically whenever a change to the remaining properties needs to be signalled to the MBS Client. Minimum value: 1.”
 *
 * The MBS Client keeps the object of the highest version of each identifier, so two windows of one Ingest Session that were given the same identifier would
 * replace each other. Every window is one instance of the MBS User Service Session, so it has an identifier of its own that stays the same while its version
 * rises. */

#include <chrono>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "common.hh"
#include "ServiceScheduleIdRules.hh"

MBSF_NAMESPACE_USING;
using namespace com::fiveg_mag::ref_tools::mbsf::servicescheduleid;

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

static TimePoint hours(int n) { return TimePoint{} + std::chrono::hours(n); }

static Window window(int from, int to) { return Window{hours(from), hours(to)}; }

/* The counter of the Ingest Session: every version it gives is new */
struct Counter {
    int32_t next = 1;
    int calls = 0;
    std::function<int32_t()> fn() { return [this]() { calls++; return next++; }; }
};

static bool distinct(const std::vector<Assigned> &assigned)
{
    std::set<std::string> ids;
    for (const auto &a : assigned) ids.insert(a.id);
    return ids.size() == assigned.size();
}

static std::vector<Held> announced(const std::vector<Window> &windows, const std::vector<Assigned> &assigned)
{
    std::vector<Held> held;
    for (std::size_t i = 0; i < windows.size() && i < assigned.size(); i++) {
        held.push_back(Held{assigned[i].id, windows[i].start, windows[i].end, assigned[i].version});
    }
    return held;
}

int main()
{
    const std::string sid = "ingest-1";

    {
        Counter counter;
        const std::vector<Window> windows{window(1, 2), window(3, 4), window(5, 6)};
        const auto first = assign({}, windows, sid, counter.fn());
        check(first.size() == 3, "an object for each of three windows");
        check(first.size() == 3 && distinct(first), "the three windows have three different identifiers");
        check(!first.empty() && first[0].id == sid, "the first window takes the identifier of the Ingest Session");
        check(first.size() == 3 && first[0].version != first[1].version && first[1].version != first[2].version, "each window has a version of its own");
        if (first.size() != 3) {
            std::printf("%d checks passed, %d failed.\n", g_pass, g_fail + 1);
            return 1;
        }

        /* the same windows sent again: nothing changed, so nothing is announced as changed */
        Counter again;
        again.next = 100;
        const auto second = assign(announced(windows, first), windows, sid, again.fn());
        check(second.size() == 3 && second[0].id == first[0].id && second[1].id == first[1].id && second[2].id == first[2].id,
              "the same windows sent again keep their identifiers");
        check(second.size() == 3 && second[0].version == first[0].version && second[1].version == first[1].version && second[2].version == first[2].version,
              "the same windows sent again keep their versions");
        check(again.calls == 0, "no new version is used for windows that did not change");

        /* the second window moves: it is still that instance, with a new version */
        const std::vector<Window> moved{window(1, 2), window(3, 5), window(5, 6)};
        const auto third = assign(announced(windows, first), moved, sid, again.fn());
        check(third.size() == 3 && third[1].id == first[1].id, "a window that moved keeps its identifier");
        check(third.size() == 3 && third[1].version == 100, "a window that moved takes a new version");
        check(third.size() == 3 && third[0].id == first[0].id && third[0].version == first[0].version && third[2].id == first[2].id &&
              third[2].version == first[2].version, "the windows that did not move keep their identifier and version");

        /* a fourth window is a new instance */
        const std::vector<Window> more{window(1, 2), window(3, 4), window(5, 6), window(7, 8)};
        const auto fourth = assign(announced(windows, first), more, sid, again.fn());
        check(fourth.size() == 4 && distinct(fourth), "a fourth window has an identifier that none of the others has");
        check(fourth.size() == 4 && fourth[0].id == first[0].id && fourth[1].id == first[1].id && fourth[2].id == first[2].id,
              "the windows that were there keep their identifiers");

        /* one window removed: the others are not renumbered */
        const std::vector<Window> fewer{window(1, 2), window(5, 6)};
        const auto fifth = assign(announced(windows, first), fewer, sid, again.fn());
        check(fifth.size() == 2 && fifth[0].id == first[0].id && fifth[1].id == first[2].id, "after a window is removed the others keep their identifiers");
        check(fifth.size() == 2 && fifth[0].version == first[0].version && fifth[1].version == first[2].version,
              "after a window is removed the others keep their versions");
    }

    {
        /* one window replaced by one other: the instance is rescheduled, not a second one added */
        Counter counter;
        const std::vector<Window> before{window(1, 2)};
        const auto first = assign({}, before, sid, counter.fn());
        const std::vector<Window> after{window(10, 12)};
        const auto second = assign(announced(before, first), after, sid, counter.fn());
        check(first.size() == 1 && second.size() == 1 && second[0].id == first[0].id, "a single window that is rescheduled keeps its identifier");
        check(first.size() == 1 && second.size() == 1 && second[0].version > first[0].version, "a single window that is rescheduled takes a higher version");
    }

    {
        /* when the first window has gone, a new one does not take the identifier of one that is still there */
        Counter counter;
        const std::vector<Window> windows{window(1, 2), window(3, 4)};
        const auto first = assign({}, windows, sid, counter.fn());
        const std::vector<Window> only_second{window(3, 4)};
        const auto second = assign(announced(windows, first), only_second, sid, counter.fn());
        const std::vector<Window> plus{window(3, 4), window(9, 10)};
        const auto third = assign(announced(only_second, second), plus, sid, counter.fn());
        check(third.size() == 2 && distinct(third), "a window added after the first was removed does not share an identifier");
    }

    {
        /* nothing to announce */
        Counter counter;
        check(assign({}, {}, sid, counter.fn()).empty(), "no windows, no objects");
    }

    std::printf("%d checks passed, %d failed.\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
