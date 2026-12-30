#ifndef _MBS_F_LOCATOR_NAME_HH_
#define _MBS_F_LOCATOR_NAME_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: a key of a map of the MBSF APIs as a segment of a URL and as the name of a file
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

#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The key of an MBS Distribution Session of an Ingest Session is any unique string: TS 29.580 gives no limit on the characters of a key of the map mbsDisSessInfos. The MBSF names
 * the documents of a Distribution Session (the Session Description, the MIKEY message, the Associated Delivery Procedure Description) after its key, and those names are both the
 * locators that the announcement gives (URLs relative to the base of the announcement) and the names of files in the document root of the announcement. A key with a '/', a space,
 * a '?' or a '#' is not one segment of a URL, and a key with '/' or ".." leaves the directory of the Ingest Session when it is a file name. So the key is written as one segment
 * of a URL: every octet that is not an unreserved character of RFC 3986 (a letter, a digit, '-', '.', '_' or '~') as '%' and two upper case hexadecimal digits. A key of
 * unreserved characters, which is the usual one, is the same.
 *
 * Pure function, so that the rule can be exercised without a live Open5GS.
 */
namespace locatorname {

inline std::string segment(const std::string &key)
{
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(key.size());
    for (const char c : key) {
        const unsigned char octet = static_cast<unsigned char>(c);
        const bool unreserved = (octet >= 'A' && octet <= 'Z') || (octet >= 'a' && octet <= 'z') || (octet >= '0' && octet <= '9') || octet == '-' || octet == '.' || octet == '_' ||
                                octet == '~';
        if (unreserved) {
            out.push_back(c);
        } else {
            out.push_back('%');
            out.push_back(digits[octet >> 4]);
            out.push_back(digits[octet & 0x0F]);
        }
    }
    return out;
}

} /* namespace locatorname */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_LOCATOR_NAME_HH_ */
