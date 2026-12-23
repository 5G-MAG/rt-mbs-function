#ifndef _MBS_F_SERVICE_SCHEDULE_ID_RULES_HH_
#define _MBS_F_SERVICE_SCHEDULE_ID_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the identifiers and versions of the Service Schedule Descriptions of the active periods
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

#include <chrono>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** The Service Schedule Descriptions of the active periods of an Ingest Session: one object for every window, with its own identifier.
 *
 * A pure function on the windows, so that it can be exercised without a live Open5GS. The MBS Client keeps the object with the highest version number of every
 * identifier, so windows that shared an identifier would replace each other and only the newest would stay in force.
 */
namespace servicescheduleid {

using TimePoint = std::chrono::system_clock::time_point;

struct Window {
    TimePoint start;
    TimePoint end;
};

/** A window as it was announced before the update */
struct Held {
    std::string id;
    TimePoint start;
    TimePoint end;
    int32_t version;
};

struct Assigned {
    std::string id;
    int32_t version;
};

/** The identifier and version of every window of an update, in the order of @p windows (by start time).
 *
 * A window that was announced before, with the same start and end, keeps its identifier and version. The windows that did not match are paired in start order
 * with the announced ones that did not match, take their identifier and a new version, as the schedule of that service instance has changed. A window left over is a
 * new instance: it takes the identifier of the Ingest Session if no window has it, else that identifier with its version appended.
 *
 * @p next_version gives a version that has not been used by the Ingest Session; it is called only for a window that needs one.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.7.
 */
inline std::vector<Assigned> assign(const std::vector<Held> &held, const std::vector<Window> &windows, const std::string &session_id,
                                    const std::function<int32_t()> &next_version)
{
    std::vector<Assigned> result(windows.size());
    std::vector<bool> assigned(windows.size(), false);
    std::vector<bool> reused(held.size(), false);
    std::set<std::string> taken;

    for (std::size_t i = 0; i < windows.size(); i++) {
        for (std::size_t j = 0; j < held.size(); j++) {
            if (reused[j] || held[j].start != windows[i].start || held[j].end != windows[i].end) continue;
            result[i] = Assigned{held[j].id, held[j].version};
            assigned[i] = true;
            reused[j] = true;
            taken.insert(held[j].id);
            break;
        }
    }

    std::size_t next_held = 0;
    for (std::size_t i = 0; i < windows.size(); i++) {
        if (assigned[i]) continue;
        while (next_held < held.size() && reused[next_held]) next_held++;
        if (next_held >= held.size()) break;
        result[i] = Assigned{held[next_held].id, next_version()};
        assigned[i] = true;
        reused[next_held] = true;
        taken.insert(held[next_held].id);
    }

    for (std::size_t i = 0; i < windows.size(); i++) {
        if (assigned[i]) continue;
        const int32_t version = next_version();
        result[i] = Assigned{taken.contains(session_id) ? session_id + "-" + std::to_string(version) : session_id, version};
        taken.insert(result[i].id);
    }
    return result;
}

} // namespace servicescheduleid

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SERVICE_SCHEDULE_ID_RULES_HH_ */
