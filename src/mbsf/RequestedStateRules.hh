#ifndef _MBS_F_REQUESTED_STATE_RULES_HH_
#define _MBS_F_REQUESTED_STATE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the state of a Distribution Session in the request of an Application Provider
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

#include <cstddef>
#include <optional>
#include <string>

#include "common.hh"
#include "openapi/model/CJson.hh"

MBSF_NAMESPACE_START

/** The mbsDistSessState of the Distribution Sessions in the body of a POST, a PUT or a PATCH to an MBS User Data Ingest Session.
 *
 * TS 29.580 gives the attribute to the response only. The MBSF used to take it from a request as well, as the way for an Application Provider to hold a
 * Distribution Session in the state it names where it gives no active periods, which the specification does not provide for in that attribute. mbsf.requestedDistSessState
 * is ignore, the default, which leaves the state to the MBSF: the schedule, or active where there is none, or accept, which a deployment that depends on the
 * hold may choose.
 */
namespace requestedstate {

enum class Mode {
    ACCEPT,
    IGNORE
};

/** The mode of a deployment that does not configure one: the attribute of a request is ignored, as the specification gives it to the response only.
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
inline constexpr Mode defaultMode() { return Mode::IGNORE; }

/** The mode named by the configuration value "accept" or "ignore", nothing for any other value. */
inline std::optional<Mode> parseMode(const std::string &value)
{
    if (value == "accept") return Mode::ACCEPT;
    if (value == "ignore") return Mode::IGNORE;
    return std::nullopt;
}

/** The body @p body with the mbsDistSessState of every entry of mbsDisSessInfos left out. A copy is returned, and what is not an entry that has the attribute
 * is copied as it is.
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3.
 */
inline fiveg_mag_reftools::CJson withoutRequestedState(const fiveg_mag_reftools::CJson &body)
{
    using fiveg_mag_reftools::CJson;

    if (!body.isObject()) return CJson(body);
    const CJson infos(body.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return CJson(body);

    CJson result(CJson::newObject());
    for (std::size_t idx = 0; idx < body.arraySize(); idx++) {
        const CJson member(body.index(idx));
        if (!member.key()) continue;
        const std::string name(member.key());
        if (name != "mbsDisSessInfos") {
            result.set(name, member);
            continue;
        }
        CJson kept_infos(CJson::newObject());
        for (std::size_t entry_idx = 0; entry_idx < infos.arraySize(); entry_idx++) {
            const CJson entry(infos.index(entry_idx));
            if (!entry.key()) continue;
            const std::string key(entry.key());
            if (!entry.isObject()) {
                kept_infos.set(key, entry);
                continue;
            }
            CJson kept(CJson::newObject());
            for (std::size_t attr_idx = 0; attr_idx < entry.arraySize(); attr_idx++) {
                const CJson attribute(entry.index(attr_idx));
                if (attribute.key() && std::string(attribute.key()) != "mbsDistSessState") kept.set(std::string(attribute.key()), attribute);
            }
            kept_infos.set(key, kept);
        }
        result.set(name, kept_infos);
    }
    return result;
}

/** The body of the answer to a GET of an MBS User Data Ingest Session, or of the collection of them: the stored representation with the mbsDistSessState of every
 * Distribution Session left out, as the attribute is for the response to the request that created or updated the session and for no other answer. @p body is
 * the representation of one session, or the array of them.
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3.
 */
inline fiveg_mag_reftools::CJson forRetrieval(const fiveg_mag_reftools::CJson &body)
{
    using fiveg_mag_reftools::CJson;

    if (!body.isArray()) return withoutRequestedState(body);
    CJson result(CJson::newArray());
    for (std::size_t idx = 0; idx < body.arraySize(); idx++) result.append(withoutRequestedState(body.index(idx)));
    return result;
}

} /* namespace requestedstate */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_REQUESTED_STATE_RULES_HH_ */
