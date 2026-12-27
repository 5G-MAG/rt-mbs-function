/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the SDP attributes that a Packet Distribution Session is not announced with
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

/* Cases 87a3811a86bd (Mode of MBMS bearer per media), 05ef86e505cc (QoE Metrics), 2c3e13f03c03 (ROHC) and 7a2467edcdcd (Alternative TMGI): the restrictions of
 * the Session Description of the Packet Distribution Method.
 *
 * TS 26.517 V19.3.0 clause 7.2.3.1: “The Mode of MBMS bearer per media parameter (clauses 8.3.1.5 and 8B.3.2 of [7]) shall not be used.”
 * TS 26.517 V19.3.0 clause 7.2.3.1: “The QoE Metrics (as defined in clauses 8.3.2.1 and 8.4 of [7]) shall not be used.”
 * TS 26.517 V19.3.0 clause 7.2.3.1: “ROHC header compression (as defined in clauses 8A.4 and 8B.4 of [7]) shall not be used.”
 * TS 26.517 V19.3.0 clause 7.2.3.1: “The Alternative TMGI (clause 7.3.2.12 of [7]) shall not be used.”
 *
 * The attributes that these are, in TS 26.346 V19.3.0:
 *
 * TS 26.346 V19.3.0 clause 7.3.2.7: “a=mbms-mode:broadcast 123869108302929 1”
 *
 * TS 26.346 V19.3.0 clause 8.3.2.1: “QoE-Metrics-line = "a" "=" "3GPP-QoE-Metrics:”
 *
 * TS 26.346 V19.3.0 clause 8B.4.2: “ROHC usage shall be indicated by the "a=3gpp-rohc:1" attribute in the session description.”
 *
 * TS 26.346 V19.3.0 clause 7.3.2.12: “"a=alternative-tmgi:" tmgi-list CRLF”
 *
 * The MBSF copied every "a" line of the Codec-Data of the Application Provider into the media of the announced Session Description (all but the four that give
 * a direction), so a provider that had one of these in its Codec-Data had it announced. */

#include "UserServiceAnnBundle.hh"

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

using com::fiveg_mag::ref_tools::mbsf::UserServiceAnnBundle;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* The Codec-Data of a media component, in the form that packetMediaFromCodecData() reads: the direction, the word, then the SDP lines */
static std::string codecData(const std::vector<std::string> &a_lines)
{
    std::string data("downlink\noffer\nm=video 49170 RTP/AVP 99\n");
    for (const auto &line : a_lines) data += line + "\n";
    return data;
}

static bool has(const UserServiceAnnBundle::PacketMedia &media, const std::string &name)
{
    for (const auto &[attribute_name, value] : media.attributes) {
        (void)value;
        if (attribute_name == name) return true;
    }
    return false;
}

int main()
{
    const auto media = UserServiceAnnBundle::packetMediaFromCodecData({codecData({
        "a=rtpmap:99 H264/90000",
        "a=fmtp:99 packetization-mode=1",
        "a=mbms-mode:broadcast 123869108302929 1",
        "a=3GPP-QoE-Metrics:metrics={Rebuffering_Duration};rate=End",
        "a=3gpp-rohc:1",
        "a=alternative-tmgi:123869108302929,123869108302930",
        "a=sendonly"})});
    CHECK(media.has_value(), "87a3811a86bd the Codec-Data is read");
    if (!media) return 1;

    CHECK(!has(*media, "mbms-mode"), "87a3811a86bd the Mode of MBMS bearer per media is not announced");
    CHECK(!has(*media, "3GPP-QoE-Metrics"), "05ef86e505cc the QoE Metrics are not announced");
    CHECK(!has(*media, "3gpp-rohc"), "2c3e13f03c03 the ROHC indication is not announced");
    CHECK(!has(*media, "alternative-tmgi"), "7a2467edcdcd the Alternative TMGI is not announced");

    /* What is not restricted is still announced, and the direction-only lines are still left out */
    CHECK(has(*media, "rtpmap") && has(*media, "fmtp"), "the attributes of the media that are not restricted are announced");
    CHECK(media->attributes.size() == 2, "nothing else is announced, the direction is not either");
    CHECK(media->media == "video" && media->proto == "RTP/AVP" && media->fmt == "99", "the media line is read as before");

    /* The names of the attributes are ABNF strings, which are not case sensitive (RFC 5234 clause 2.3) */
    const auto cased = UserServiceAnnBundle::packetMediaFromCodecData({codecData({
        "a=MBMS-Mode:broadcast-mbsfn 123869108302929",
        "a=3gpp-qoe-metrics:metrics={Rebuffering_Duration};rate=End",
        "a=3GPP-ROHC:1",
        "a=Alternative-TMGI:123869108302929",
        "a=rtpmap:99 H264/90000"})});
    CHECK(cased.has_value() && cased->attributes.size() == 1 && has(*cased, "rtpmap"),
          "the restricted attributes are left out whatever the case of their names");

    /* A neighbour of the restricted ones in TS 26.346 that the Packet Distribution Method does not exclude */
    const auto neighbour = UserServiceAnnBundle::packetMediaFromCodecData({codecData({
        "a=mbms-framing-header: 1 4 a=b",
        "a=rtpmap:99 H264/90000"})});
    CHECK(neighbour.has_value() && has(*neighbour, "mbms-framing-header") && has(*neighbour, "rtpmap"),
          "an attribute that TS 26.517 does not exclude is announced");

    /* An attribute without a value is read by its name too */
    const auto bare = UserServiceAnnBundle::packetMediaFromCodecData({codecData({"a=3gpp-rohc", "a=rtpmap:99 H264/90000"})});
    CHECK(bare.has_value() && bare->attributes.size() == 1, "a restricted attribute without a value is left out");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
