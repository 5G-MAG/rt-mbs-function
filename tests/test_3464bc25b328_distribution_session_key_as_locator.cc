/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the key of a Distribution Session as the name of its Session Description, MIKEY message and ADPD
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

/* Case 3464bc25b328, the key of the map mbsDisSessInfos, which is any unique string. The MBSF names the documents of a Distribution Session after its key, and the names are
 * locators (URLs) and names of files, so a key that is not one segment of a URL ('/', a space, '?', '#', '%', "..", non-ASCII) has to be written as one: the octets that are not
 * unreserved characters of RFC 3986 (section 2.3) as '%' and two hexadecimal digits. A key of unreserved characters stays what it is. The daemon test of the same case
 * (test_3464bc25b328_distribution_session_key_as_locator_at_daemon.cc) shows the effect on the announcement.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "mbsDisSessInfos | map(MBSDistributionSessionInfo) | M | 1..N | Represents one or more MBS Distribution Session(s) composing the MBS User Data Ingest Session. The key of the map shall be any unique string encoded value. |"
 * TS 26.517 V19.3.0 Table 5.2.4-1: "sessionDescriptionLocator | AbsoluteUrl | M | 1 | URL to a Session Description document carrying the Session Description parameters for this MBS Distribution Session as defined in table 4.5.8-1 of TS 26.502 [6]. For details, refer to clause 5.2.5."
 */

#include <cstdio>
#include <string>

#include "AnnouncementBundleUrl.hh"
#include "AssociatedProcedureRules.hh"
#include "InBandMetadataRules.hh"
#include "LocatorName.hh"

namespace ln = com::fiveg_mag::ref_tools::mbsf::locatorname;
namespace ibm = com::fiveg_mag::ref_tools::mbsf::inbandmetadata;
namespace bundleurl = com::fiveg_mag::ref_tools::mbsf::bundleurl;
namespace adpd = com::fiveg_mag::ref_tools::mbsf::adpd;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* The key that a segment stands for: the '%' and two hexadecimal digits read back; false where the text is not one. */
static bool decode(const std::string &segment, std::string &key)
{
    key.clear();
    for (size_t i = 0; i < segment.size(); i++) {
        if (segment[i] != '%') { key.push_back(segment[i]); continue; }
        if (i + 2 >= segment.size()) return false;
        auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1); };
        const int hi = digit(segment[i + 1]), lo = digit(segment[i + 2]);
        if (hi < 0 || lo < 0) return false;
        key.push_back(static_cast<char>(hi * 16 + lo));
        i += 2;
    }
    return true;
}

int main()
{
    CHECK(ln::segment("K1") == "K1" && ln::segment("audio") == "audio" && ln::segment("Key_1.a-b~C9") == "Key_1.a-b~C9",
          "a key of unreserved characters is what it was: the names of the documents of the usual keys do not change");
    CHECK(ln::segment("Key 1/a b") == "Key%201%2Fa%20b", "a space and a '/' are written as %20 and %2F");
    CHECK(ln::segment("../evil") == "..%2Fevil", "the '/' of a key that goes up a directory is written, so that the name is one segment");
    CHECK(ln::segment("a?b#c%d") == "a%3Fb%23c%25d", "'?', '#' and '%' are written, so that they do not start the query, the fragment or an escape");
    CHECK(ln::segment("a\\b:c") == "a%5Cb%3Ac", "'\\' and ':' are written");
    CHECK(ln::segment("\xC3\xA9t\xC3\xA9") == "%C3%A9t%C3%A9", "the octets of non-ASCII characters are written one by one");
    CHECK(ln::segment("") == "", "an empty key is an empty segment");

    bool all_safe = true, round_trip = true, injective = true;
    std::string seen[256];
    for (int c = 1; c < 256; c++) {
        const std::string key(1, static_cast<char>(c));
        const std::string text = ln::segment(key);
        for (const char t : text)
            if (t == '/' || t == '\\' || t == ' ' || t == '?' || t == '#' || t == ':' || static_cast<unsigned char>(t) < 0x21 || static_cast<unsigned char>(t) > 0x7E) all_safe = false;
        std::string back;
        if (!decode(text, back) || back != key) round_trip = false;
        seen[c] = text;
        for (int d = 1; d < c; d++) if (seen[d] == text) injective = false;
    }
    CHECK(all_safe, "no octet gives a '/', '\\', ':', '?', '#', a space, a control or a non-ASCII character in the segment");
    CHECK(round_trip, "the key is what the segment decodes to, for each octet");
    CHECK(injective, "two different keys never give the same name, so the documents of the Distribution Sessions of an Ingest Session do not replace one another");

    CHECK(bundleurl::sessionDescriptionLocator("", "", "Key 1/a b") == "Key%201%2Fa%20b.sdp", "the locator of the Session Description, with no co-located server to be absolute against, is the key as a segment and .sdp");
    CHECK(ibm::mikeyLocation("Key 1/a b") == "Key%201%2Fa%20b.mikey", "the location of the MIKEY message is the key as a segment and .mikey");
    CHECK(adpd::location("Key 1/a b") == "Key%201%2Fa%20b.adpd.xml", "the location of the ADPD is the key as a segment and .adpd.xml");
    CHECK(bundleurl::sessionDescriptionLocator("", "", "K1") == "K1.sdp" && ibm::mikeyLocation("K1") == "K1.mikey" && adpd::location("K1") == "K1.adpd.xml",
          "the locations of the documents of a usual key are as they were");
    CHECK(bundleurl::sessionDescriptionLocator("", "", "../evil").find('/') == std::string::npos && adpd::location("../evil").find('/') == std::string::npos &&
              ibm::mikeyLocation("../evil").find('/') == std::string::npos,
          "no location has a '/' that a key gave it");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
