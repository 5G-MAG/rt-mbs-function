/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the connection data of the Session Description of a Packet Distribution Session is at session level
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

/* Defect D8 of the multi-repository conformance tests (rt-mbs-examples, mbs-conformance): the Session Description of a Packet Distribution Session had the
 * "c=" line in each media description and none at session level. UserServiceAnnBundle writes the Session Description of a Distribution Session and puts the
 * destination address in it with sdpconnection::place(); the test makes the Session Description of a Packet Distribution Session of two media components
 * and of an Object Distribution Session, and reads what the library writes.
 *
 * TS 26.517 V19.3.0 clause 7.2.3.1: “The Session Description document for the Packet Distribution Method is based on the Session Description parameters as defined in clauses 8.3, 8A.3 and 8B.3 of TS 26.346 [7] with the following restrictions and extensions.”
 * TS 26.346 V19.3.0 clause 8B.3.2.3: “The "c=" parameter shall be a session level attribute.”
 * TS 26.346 V19.3.0 clause 8B.3.2.3: “In case multiple media sessions are present, all of them shall share the same destination multicast IP address.”
 *
 * None of the restrictions of clause 7.2.3.1 of TS 26.517 is about where the connection data goes, so the clause of TS 26.346 holds for the Packet Distribution
 * Method. The Object Distribution Method is not changed: clause 7.3.2.3 of TS 26.346 defines the destination address by the "c=" field and says nothing of its level.
 */

#include <chrono>
#include <cstdio>
#include <format>
#include <sstream>
#include <string>
#include <vector>

#include <sys/socket.h>

#include "SdpConnectionRules.hh"

#include <rtsdp/ConnectionInformation.hh>
#include <rtsdp/MediaDescription.hh>
#include <rtsdp/Originator.hh>
#include <rtsdp/SDP.hh>
#include <rtsdp/TimingInformation.hh>

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
LIBRTSDP_NAMESPACE_USING(ConnectionInformation);
LIBRTSDP_NAMESPACE_USING(MediaDescription);
LIBRTSDP_NAMESPACE_USING(Originator);
LIBRTSDP_NAMESPACE_USING(SDP);
LIBRTSDP_NAMESPACE_USING(TimingInformation);

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

/** The lines of a Session Description as it is written. */
static std::vector<std::string> lines_of(const SDP &sdp)
{
    std::vector<std::string> lines;
    std::istringstream in(std::format("{}", sdp));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

/** The Session Description of a session of a video and an audio component, as UserServiceAnnBundle makes the media descriptions: the connection data of
 *  each is there before the placement, as the first version of the code wrote it. */
static std::shared_ptr<SDP> session_description(const std::string &destination)
{
    const auto t0 = std::chrono::system_clock::time_point(std::chrono::seconds(1767225600));
    auto sdp = SDP::makeSDP(Originator::makeOriginator("10.0.0.1"), "service", TimingInformation::makeTimingInformation(t0, t0 + std::chrono::hours(1)));
    auto video = MediaDescription::makeMediaDescription("video", 5000, "RTP/AVP", "96");
    auto audio = MediaDescription::makeMediaDescription("audio", 5000, "RTP/AVP", "97");
    video->connectionInformationAdd(ConnectionInformation::makeConnectionInformation(destination, AF_INET));
    audio->connectionInformationAdd(ConnectionInformation::makeConnectionInformation(destination, AF_INET));
    sdp->mediaDescriptionAdd(video);
    sdp->mediaDescriptionAdd(audio);
    return sdp;
}

/** The position of the first media line, or the number of lines when there is none. */
static std::size_t first_media(const std::vector<std::string> &lines)
{
    for (std::size_t i = 0; i < lines.size(); i++) if (lines[i].rfind("m=", 0) == 0) return i;
    return lines.size();
}

static std::vector<std::size_t> connection_lines(const std::vector<std::string> &lines)
{
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < lines.size(); i++) if (lines[i].rfind("c=", 0) == 0) found.push_back(i);
    return found;
}

int main()
{
    /* A Packet Distribution Session of two media components: one "c=" line, before the first media description, and none in a media description. */
    {
        auto sdp = session_description("232.1.1.1");
        mbsf::sdpconnection::place(*sdp, false, "232.1.1.1", AF_INET);
        const auto lines = lines_of(*sdp);
        const auto connections = connection_lines(lines);
        check(connections.size() == 1, "a Packet Distribution Session has one connection data line");
        check(!connections.empty() && connections[0] < first_media(lines), "which is at session level, before the first media description");
        check(!connections.empty() && lines[connections[0]].find("232.1.1.1") != std::string::npos, "and holds the destination multicast address of the session");
        check(first_media(lines) < lines.size() && lines.size() - first_media(lines) >= 2, "both media descriptions are still there");
    }

    /* The placement of a Session Description that is made again is the same, it does not pile up connection data. */
    {
        auto sdp = session_description("232.1.1.1");
        mbsf::sdpconnection::place(*sdp, false, "232.1.1.1", AF_INET);
        mbsf::sdpconnection::place(*sdp, false, "232.1.1.2", AF_INET);
        const auto lines = lines_of(*sdp);
        const auto connections = connection_lines(lines);
        check(connections.size() == 1 && lines[connections[0]].find("232.1.1.2") != std::string::npos, "a second placement replaces the connection data of the first");
    }

    /* The Object Distribution Method is as it was: the connection data of the media description, none at session level. */
    {
        auto sdp = session_description("232.1.1.1");
        mbsf::sdpconnection::place(*sdp, true, "232.1.1.1", AF_INET);
        const auto lines = lines_of(*sdp);
        const auto connections = connection_lines(lines);
        check(connections.size() == 2 && connections[0] > first_media(lines), "an Object Distribution Session has its connection data in the media descriptions");
    }

    /* A session that has no destination address is left as it is. */
    {
        auto sdp = session_description("232.1.1.1");
        mbsf::sdpconnection::place(*sdp, false, "", AF_INET);
        const auto lines = lines_of(*sdp);
        check(connection_lines(lines).size() == 2, "no destination, no change");
    }

    std::printf("Test: connection data of the Session Description Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
