#ifndef _MBS_F_UPDATE_RESPONSE_RULES_HH_
#define _MBS_F_UPDATE_RESPONSE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the success response to a PUT or PATCH, 200 with the representation or 204 with no content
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

/** The success response to a PUT or PATCH of an MBS User Service or an MBS User Data Ingest Session, pure functions on the values given.
 *
 * The specifications give two outcomes for an update that succeeded and leave the choice to the MBSF: the 200 OK with the updated representation, and the
 * 204 No Content. The MBSF answers with the one that mbsf.updateResponse sets (200, the default, or 204) and a consumer can ask for the other in a request with
 * the Prefer header field of RFC 7240 (return=minimal for the 204, return=representation for the 200), which is answered with the Preference-Applied header
 * field. A response that has something to report in its content (the Distribution Sessions that failed, the reduced service area) is the 200 whatever is asked.
 */
namespace updateresponse {

enum class Style {
    REPRESENTATION,  ///< 200 OK, with the updated representation
    NO_CONTENT       ///< 204 No Content
};

/** The style that mbsf.updateResponse names: "200" or "204", nothing for any other value.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
inline std::optional<Style> parseConfiguration(const std::string &value)
{
    if (value == "200") return Style::REPRESENTATION;
    if (value == "204") return Style::NO_CONTENT;
    return std::nullopt;
}

/** The style that the return preference of a Prefer header field asks for, nothing when it asks for none. A preference is a token, optionally with a value, in a
 * comma separated list, and the names and values are read without regard to case.
 *  Basis: IETF RFC 7240, clause 4.2. */
inline std::optional<Style> parsePrefer(const std::string &prefer)
{
    std::optional<Style> result;
    size_t pos = 0;
    while (pos <= prefer.size()) {
        size_t end = prefer.find(',', pos);
        if (end == std::string::npos) end = prefer.size();
        std::string item(prefer.substr(pos, end - pos));
        pos = end + 1;
        /* The parameters of a preference follow a semicolon, and are of no use here. */
        const size_t semicolon = item.find(';');
        if (semicolon != std::string::npos) item.resize(semicolon);
        std::string lowered;
        for (const char ch : item) {
            if (!std::isspace(static_cast<unsigned char>(ch)) && ch != '"') lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        }
        if (lowered == "return=minimal") result = Style::NO_CONTENT;
        else if (lowered == "return=representation") result = Style::REPRESENTATION;
    }
    return result;
}

/** How a successful update is answered. */
struct Answer {
    /** The status code: @p with_content_status for the representation, 204 otherwise. */
    int status = 200;
    /** The response carries the representation. */
    bool withContent = true;
    /** The value of the Preference-Applied header field, when the request had a preference that was applied. */
    std::optional<std::string> preferenceApplied;
};

/** The answer to an update that succeeded.
 *
 * \param configured          the style mbsf.updateResponse sets.
 * \param prefer              the Prefer header field of the request, empty when it has none.
 * \param with_content_status the status code that goes with the representation.
 * \param content_required    the content has to be sent, as it reports what the 204 could not.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
inline Answer answer(Style configured, const std::string &prefer, int with_content_status, bool content_required)
{
    Answer result;
    result.status = with_content_status;
    const std::optional<Style> preferred(parsePrefer(prefer));
    Style style = preferred ? *preferred : configured;
    if (content_required) style = Style::REPRESENTATION;
    result.withContent = (style == Style::REPRESENTATION);
    if (!result.withContent) result.status = 204;
    /* The preference is applied when the answer is the one it names. */
    if (preferred && *preferred == style) result.preferenceApplied = (style == Style::NO_CONTENT) ? "return=minimal" : "return=representation";
    return result;
}

/** The answer to the PUT or the PATCH of an MBS User Data Ingest Session Status Subscription that succeeded. Nothing in it is of a kind that the 204 could not carry,
 * so no content is required and mbsf.updateResponse and the Prefer header field decide.
 *  Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.3.5.3.2. */
inline Answer subscriptionAnswer(Style configured, const std::string &prefer)
{
    return answer(configured, prefer, 200, false);
}

} /* namespace updateresponse */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_UPDATE_RESPONSE_RULES_HH_ */
