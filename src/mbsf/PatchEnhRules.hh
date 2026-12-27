#ifndef _MBS_F_PATCH_ENH_RULES_HH_
#define _MBS_F_PATCH_ENH_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the PATCH body of an MBS User Data Ingest Session where MBSPatchEnh is negotiated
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
#include <string>

#include "common.hh"
#include "openapi/model/CJson.hh"

MBSF_NAMESPACE_START

/** The body of a PATCH request to an Individual MBS User Data Ingest Session, which is a JSON Merge Patch: it names what changes.
 *
 * The map entries of mbsDisSessInfos in MBSUserDataIngSessionPatchEnh are MBSDistributionSessionInfoRm, which the OpenAPI of TS 29.580 gives the mandatory
 * attributes of MBSDistributionSessionInfo (distrMethod and maxContBitRate). TS 29.580 clause 5.3.2.4.2 lists attributes of an entry that may be updated one by
 * one (the MBS Service Information, the MBS FSA Identifier and the target service areas), which a body that has to restate those two as well would not be, so an
 * entry for a Distribution Session that the Ingest Session holds is read together with the two it has, and its type is checked then. The result of the
 * merge is checked as the whole MBS User Data Ingest Session afterwards, as before. An entry for a Distribution Session the Ingest Session does not hold
 * creates it, which TS 29.580 gives as an MBSDistributionSessionInfo, and is left as it is.
 */
namespace patchenh {

/** The patch @p patch with, for each entry of mbsDisSessInfos that names a Distribution Session of @p stored, the mandatory attributes that the entry leaves out
 * given the value they have in @p stored. @p stored is the representation of the Ingest Session (with its mbsDisSessInfos). Nothing in @p patch changes: a
 * copy is returned.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
inline fiveg_mag_reftools::CJson completeEntries(const fiveg_mag_reftools::CJson &patch, const fiveg_mag_reftools::CJson &stored)
{
    using fiveg_mag_reftools::CJson;
    static const char * const mandatory[] = { "distrMethod", "maxContBitRate" };

    if (!patch.isObject()) return CJson(patch);
    const CJson patch_infos(patch.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!patch_infos.isObject()) return CJson(patch);
    const CJson stored_infos(stored.getObjectItemCaseSensitive("mbsDisSessInfos"));

    CJson result(CJson::newObject());
    for (std::size_t idx = 0; idx < patch.arraySize(); idx++) {
        const CJson member(patch.index(idx));
        if (!member.key()) continue;
        const std::string name(member.key());
        if (name != "mbsDisSessInfos") {
            result.set(name, member);
            continue;
        }

        CJson infos(CJson::newObject());
        for (std::size_t entry_idx = 0; entry_idx < patch_infos.arraySize(); entry_idx++) {
            const CJson entry(patch_infos.index(entry_idx));
            if (!entry.key()) continue;
            const std::string key(entry.key());
            const CJson stored_entry(stored_infos.getObjectItemCaseSensitive(key));
            if (!entry.isObject() || !stored_entry.isObject()) {
                infos.set(key, entry);
                continue;
            }
            CJson completed(CJson::newObject());
            for (std::size_t attr_idx = 0; attr_idx < entry.arraySize(); attr_idx++) {
                const CJson attribute(entry.index(attr_idx));
                if (attribute.key()) completed.set(std::string(attribute.key()), attribute);
            }
            for (const char *attribute_name : mandatory) {
                if (!entry.getObjectItemCaseSensitive(attribute_name).isNull()) continue;
                const CJson from_stored(stored_entry.getObjectItemCaseSensitive(attribute_name));
                if (!from_stored.isNull()) completed.set(attribute_name, from_stored);
            }
            infos.set(key, completed);
        }
        result.set(name, infos);
    }
    return result;
}

} /* namespace patchenh */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PATCH_ENH_RULES_HH_ */
