#ifndef _MBS_F_IN_BAND_METADATA_RULES_HH_
#define _MBS_F_IN_BAND_METADATA_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the new version of the Session Description of a download session, sent in-band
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

#include <chrono>
#include <string>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** The Session Description (SDP) of a download session when its end time is extended: a new version of the Session Description, which is sent in-band of the download session. For
 * the MBSTF that sends the FLUTE session, the MBSF gives it the Session Description as a file to send in that session, with the request of the MBSTF for in-band metadata.
 *
 * The request is not in TS 29.581: it is the operation that the MBSTF of the 5G-MAG Reference Tools offers for it, a POST of the file to the in-band-metadata of the Distribution
 * Session, with the media type of the file as the Content-Type and the URL that identifies the file in the FLUTE session as the Content-Location. The specifications are silent on
 * both the producer of the new Session Description and the interface to the sender: TS 26.346 clause 9.3.7.3 names neither.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS.
 */
namespace inbandmetadata {

using Time = std::chrono::system_clock::time_point;

/** The media type of a Session Description. */
inline const char *sdpMediaType() { return "application/sdp"; }

/** The path components of the in-band metadata of the Distribution Session that the MBSTF knows by @p dist_session_id. */
inline std::vector<std::string> resource(const std::string &dist_session_id)
{
    return {"dist-sessions", dist_session_id, "in-band-metadata"};
}

/** The URL that identifies the Session Description in the FLUTE session: the locator that the announcement gives it, which is relative to the base of the session. */
inline std::string sessionDescriptionLocation(const std::string &dist_session_info_key)
{
    return dist_session_info_key + ".sdp";
}

/** Whether the session end time of the Session Description was extended: the time that the Session Description gave before (@p old_end; @p none where it gave none, and the session
 * has no end) is earlier than the one it gives now, or the end is taken away.
 * Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
inline bool endExtended(const Time &old_end, const Time &new_end, const Time &none)
{
    if (old_end == none) return false;
    if (new_end == none) return true;
    return new_end > old_end;
}

/** @p text without its origin line (o=), which carries the version of the Session Description. */
inline std::string withoutOrigin(const std::string &text)
{
    std::string result;
    std::string::size_type begin = 0;
    while (begin < text.size()) {
        auto end = text.find('\n', begin);
        const std::string line = text.substr(begin, end == std::string::npos ? std::string::npos : end - begin + 1);
        if (line.rfind("o=", 0) != 0) result += line;
        if (end == std::string::npos) break;
        begin = end + 1;
    }
    return result;
}

/** Whether the Session Description says something other than the one before it, so that it is a new version of it and not the same one regenerated: it is not the first one, and
 * what it says differs, whatever its origin gives as the version (the Session Description library moves that version with every change that is made to the object, even one that
 * leaves the text as it was). @p before and @p after are the Session Descriptions as text. */
inline bool newVersion(const std::string &before, const std::string &after)
{
    return !before.empty() && withoutOrigin(before) != withoutOrigin(after);
}

/** Whether the new version of the Session Description is sent in-band now: the end time was extended, the Distribution Session is one of download (Object Distribution Method, a
 * FLUTE session) and it is ACTIVE, since a session that is not sending has no in-band to send in and the announcement gives the new version to the clients that join it.
 * Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
inline bool toSend(bool end_extended, bool object_distribution, bool active)
{
    return end_extended && object_distribution && active;
}

/** What the MBSTF answered to the POST of the in-band metadata. */
struct Answer {
    bool accepted = false;
    std::string problem;     //!< what went wrong, for the log, when it was not accepted
};

/** The answer of the MBSTF: 204 accepts the file; 400 (INVALID_MSG_FORMAT) is a request without the Content-Type, the Content-Location or the body; 404 a Distribution Session that the
 * MBSTF does not know; 405 a method that it does not offer; 409 a session that is not ACTIVE, a packet session, or a carousel. */
inline Answer readAnswer(int status)
{
    Answer answer;
    switch (status) {
    case 204: answer.accepted = true; break;
    case 400: answer.problem = "the request lacks the Content-Type, the Content-Location or the body"; break;
    case 404: answer.problem = "the MBSTF does not know the Distribution Session"; break;
    case 405: answer.problem = "the MBSTF does not offer the POST of in-band metadata"; break;
    case 409: answer.problem = "the Distribution Session is not ACTIVE, is a packet session or is a carousel"; break;
    default: answer.problem = "the MBSTF answered with status " + std::to_string(status); break;
    }
    return answer;
}

} // namespace inbandmetadata

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_IN_BAND_METADATA_RULES_HH_ */
