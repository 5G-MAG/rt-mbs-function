#ifndef _MBS_F_SERVICE_LANGUAGE_HH_
#define _MBS_F_SERVICE_LANGUAGE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the main service language that is announced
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
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

namespace servicelang {

/** The serviceLanguage of the User Service Description that goes with the main service language @p provisioned (mainServLang) of the MBS User Service.
 *
 * The attribute of the announcement is an ISO 639-2 "alpha-3" code, whereas the MBS Application Provider gives mainServLang as a free string (TS 29.580
 * V19.6.0 table 6.1.6.2.2-1). A value of three letters is the code and is announced, in lower case as ISO 639-2 writes it. Any other value is not
 * a code of that form and is not announced, as the attribute is optional: converting a two-letter code would have to choose between the bibliographic and
 * the terminologic code of the twenty languages that have both, which no clause settles.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.3.
 */
inline std::optional<std::string> announced(const std::optional<std::string> &provisioned)
{
    if (!provisioned.has_value() || provisioned->size() != 3) return std::nullopt;
    std::string code;
    for (const char c : provisioned.value()) {
        if (c >= 'a' && c <= 'z') code += c;
        else if (c >= 'A' && c <= 'Z') code += static_cast<char>(c - 'A' + 'a');
        else return std::nullopt;
    }
    return code;
}

} // namespace servicelang

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SERVICE_LANGUAGE_HH_ */
