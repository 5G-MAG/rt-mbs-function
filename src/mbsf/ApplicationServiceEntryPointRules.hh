#ifndef _MBS_F_APPLICATION_SERVICE_ENTRY_POINT_RULES_HH_
#define _MBS_F_APPLICATION_SERVICE_ENTRY_POINT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the Application Service Entry Point documents of an announced Distribution Session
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

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** The entries of the applicationServiceDescriptions array of a Distribution Session Description, and the format that each of them is announced with.
 *
 * Pure functions on the object acquisition identifiers, so that they can be exercised without a live Open5GS. Of the object acquisition identifiers of a
 * Distribution Session only those of an OBJECT_STREAMING session are Application Service Entry Point documents, and only a document whose format is
 * known can be announced with its content type.
 */
namespace entrypoint {

/** One member of the applicationServiceDescriptions array */
struct Announced {
    std::string locator;
    std::string contentType;
};

/** The MIME content type of the Application Service Entry Point document at @p locator, from the extension of its path, or nothing for a document of a format
 * that the MBSF does not know as one of an entry point (the table does not depend on the host).
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.6A.
 */
inline std::optional<std::string> contentType(const std::string &locator)
{
    std::string path = locator.substr(0, locator.find_first_of("?#"));
    const auto slash = path.find_last_of('/');
    const auto dot = path.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return std::nullopt;
    std::string extension = path.substr(dot + 1);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == "mpd") return "application/dash+xml";
    if (extension == "m3u8") return "application/vnd.apple.mpegurl";
    if (extension == "html" || extension == "htm") return "text/html";
    return std::nullopt;
}

/** The members of the applicationServiceDescriptions array of a Distribution Session: the first of the identifiers that is an entry point document of a known format, or none.
 *
 * A Distribution Session Description has at most one Application Service Description in this release, so the document that the Application Provider gave first is the one
 * announced and the others are not: the MBS Client has nothing to select among on a distinct MIME content type.
 *
 * @p streaming whether the operating mode is OBJECT_STREAMING, the only one whose object acquisition identifiers are Application Service Entry Point documents;
 * those of the other modes are the URL of an object manifest or objects, which no entry point format describes.
 * @p prefix the URL that the identifiers are resolved against, with its trailing slash.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clauses 5.1.1 and 5.2.4.
 */
inline std::vector<Announced> announced(bool streaming, const std::string &prefix, const std::vector<std::string> &acquisition_ids)
{
    std::vector<Announced> result;
    if (!streaming) return result;
    for (const auto &id : acquisition_ids) {
        const auto type = contentType(id);
        if (!type) continue;
        result.push_back(Announced{prefix + id, *type});
        break;
    }
    return result;
}

} // namespace entrypoint

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_APPLICATION_SERVICE_ENTRY_POINT_RULES_HH_ */
