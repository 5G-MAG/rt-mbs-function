#ifndef _MBS_F_USER_SERVICE_PATCH_HH_
#define _MBS_F_USER_SERVICE_PATCH_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the JSON Merge Patch of an MBS User Service, the attributes it removes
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

#include <optional>
#include <set>
#include <string>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserService.h"
#include "openapi/model/ModelException.hh"

MBSF_NAMESPACE_START

namespace userservicepatch {

/** Whether @p name is an attribute that the MBSUserServicePatch type carries, which are the only attributes of an MBS User Service that a patch may change. */
inline bool patchable(const std::string &name)
{
    return name == "extServiceIds" || name == "servClass" || name == "servAnnModes" || name == "servNameDescs" || name == "mainServLang";
}

/** The attributes that @p patch, the body of a PATCH request, removes from an MBS User Service: those that it names with the value null.
 *
 * The attributes of an MBS User Service that a patch can name are those of the MBSUserServicePatch type, and of them the MBSUserService type requires all
 * but the main service language. A patch that gives a required attribute as null would leave the service without it, so it is refused.
 * Only the names of attributes that a patch can carry are looked at, as the type of a patch looks at no others.
 *
 * Nothing is changed by this, so it is called before the patch is applied and a refusal leaves the service as it was.
 *
 * @throws fiveg_mag_reftools::ModelException when a required attribute is given as null.
 */
inline std::set<std::string> removals(const fiveg_mag_reftools::CJson &patch)
{
    using fiveg_mag_reftools::CJson;
    std::set<std::string> removed;
    if (!patch.isObject()) return removed;
    for (std::size_t idx = 0; idx < patch.arraySize(); idx++) {
        const CJson member(patch.index(idx));
        if (!member.key() || !member.isNull() || !patchable(member.key())) continue;
        const std::string name(member.key());
        /* An attribute that is null is removed, and what the type requires cannot be.
           Basis: 3GPP TS 29.580 V19.6.0, clause 6.1.2.2.2. */
        if (name != "mainServLang") {
            throw fiveg_mag_reftools::ModelException("The attribute " + name + " is required by an MBS User Service and cannot be removed", "MBSUserServicePatch",
                                                     name, fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
        removed.insert(name);
    }
    return removed;
}

/** Removes from @p service the attributes of @p removed, which removals() gave. */
inline void remove(reftools::mbsf::MBSUserService &service, const std::set<std::string> &removed)
{
    if (removed.count("mainServLang")) service.setMainServLang(std::nullopt);
}

} /* namespace userservicepatch */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_USER_SERVICE_PATCH_HH_ */
