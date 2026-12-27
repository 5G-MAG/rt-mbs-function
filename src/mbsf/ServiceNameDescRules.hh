#ifndef _MBS_F_SERVICE_NAME_DESC_RULES_HH_
#define _MBS_F_SERVICE_NAME_DESC_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the service names and descriptions of an announcement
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

#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The service name and the service description that an announcement gives for an entry of servNameDescs of the MBS User Service.
 *
 * The announcement has a name and a description for each language, and an entry of the MBS User Service may have one of the two only. The specifications do not agree on
 * how many an entry has, and the MBSF handles both: an entry with both gives both, an entry with only a name gives the name as the description too, and an entry with only
 * a description gives the description as the name too, so that the announcement is complete in every language that the Application Provider gave.
 *
 * Pure functions, so the rule can be exercised without a live Open5GS.
 */
namespace servicenamedesc {

/** An entry of servNameDescs, without its language. */
struct Entry {
    std::optional<std::string> name;          //!< servName
    std::optional<std::string> description;   //!< servDescrip
};

/** The name of the entry as it is announced: its own, or the description where it has none; nothing for an entry that has neither.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.7. */
inline std::optional<std::string> announcedName(const Entry &entry)
{
    return entry.name.has_value() ? entry.name : entry.description;
}

/** The description of the entry as it is announced: its own, or the name where it has none; nothing for an entry that has neither.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.7. */
inline std::optional<std::string> announcedDescription(const Entry &entry)
{
    return entry.description.has_value() ? entry.description : entry.name;
}

} // namespace servicenamedesc

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SERVICE_NAME_DESC_RULES_HH_ */
