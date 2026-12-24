#ifndef _MBS_F_OBJ_REPAIR_INGEST_RULES_HH_
#define _MBS_F_OBJ_REPAIR_INGEST_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the repair base URLs that the MBSF puts into the Object Distribution Data of an Nmb2 request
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
#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The object repair ingest base URL (objRepairIngestBaseUrl) and the object repair exposure base URL (objRepairExpBaseUrl) of the Object Distribution Data of a
 * Distribution Session at Nmb2, pure functions on the values given.
 *
 * The ingest URL is an endpoint on the MBS AS to which the MBSTF pushes the objects it ingested, and the MBSF gives the one that the operator configures
 * (mbsf.objectRepairParameters.mbsAsIngestBaseUrl). The exposure URL is an endpoint on the MBSTF, which the MBSTF assigns and answers, and the MBSF gives it back
 * when it replaces the whole document of the Distribution Session, as it would drop it otherwise. The two are never given together.
 */
namespace objrepairingest {

/** Whether @p url is one that a base URL can be: absolute, http or https, with a host, and without a query or a fragment, which a path added to it would end up in. */
inline bool validBaseUrl(const std::string &url)
{
    std::string rest;
    if (url.compare(0, 7, "http://") == 0) rest = url.substr(7);
    else if (url.compare(0, 8, "https://") == 0) rest = url.substr(8);
    else return false;
    for (const char ch : rest) {
        if (ch == '?' || ch == '#' || std::isspace(static_cast<unsigned char>(ch))) return false;
    }
    const std::string authority(rest.substr(0, rest.find('/')));
    const std::string host(authority.substr(authority.rfind('@') == std::string::npos ? 0 : authority.rfind('@') + 1));
    return !host.empty() && host != ":" && host.front() != ':';
}

struct Urls {
    std::optional<std::string> ingest;     ///< objRepairIngestBaseUrl
    std::optional<std::string> exposure;   ///< objRepairExpBaseUrl
};

/** The repair base URLs of a request.
 *
 * \param configured_ingest   mbsf.objectRepairParameters.mbsAsIngestBaseUrl, if the operator gave one.
 * \param repair_provisioned  whether object repair is provisioned for the Distribution Session.
 * \param exposure_of_mbstf   the objRepairExpBaseUrl that the MBSTF answered for the Distribution Session, if any (a whole-document update gives it back).
 *
 * The ingest URL goes only for a Distribution Session that object repair is provisioned for, and when it goes the exposure URL does not.
 *
 * Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.5.
 */
inline Urls forRequest(const std::optional<std::string> &configured_ingest, bool repair_provisioned, const std::optional<std::string> &exposure_of_mbstf)
{
    Urls urls;
    if (repair_provisioned && configured_ingest && validBaseUrl(*configured_ingest)) urls.ingest = *configured_ingest;
    if (!urls.ingest && exposure_of_mbstf && !exposure_of_mbstf->empty()) urls.exposure = *exposure_of_mbstf;
    return urls;
}

} // namespace objrepairingest

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_OBJ_REPAIR_INGEST_RULES_HH_ */
