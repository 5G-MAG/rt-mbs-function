/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the absolute URL of the Session Description in the announcement and in the bundle, test of the daemon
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

/* Case 0c05789bdac4. The sessionDescriptionLocator of each Distribution Session Description of the announcement is an absolute http URL, the one under which the
 * co-located server (the MBS AF) serves the Session Description, and the body part of that document in the User Service Descriptions bundle has the same URL as its
 * Content-Location. The MBSF gave the relative path "<key>.sdp" for both.
 *
 * The real open5gs-mbsfd (its path is the first argument) is started with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF, and with an
 * announcement document root. An Ingest Session of two Distribution Sessions is created, the usual key and one that needs writing as a segment of a URL.
 *
 * TS 26.517 V19.3.0 Table 5.2.4-1: “sessionDescriptionLocator | AbsoluteUrl | M | 1 | URL to a Session Description document carrying the Session Description parameters for this MBS Distribution Session as defined in table 4.5.8-1 of TS 26.502 [6]. For details, refer to clause 5.2.5.”
 * TS 26.510 V19.2.0 Table 7.3.2-1: “AbsoluteUrl | string | Absolute Uniform Resource Locator, conforming with the absolute-URI production of the URI Generic Syntax in which the scheme part is http or https. The query suffix is permitted but the fragment suffix is not. | RFC 3986 [35], section 4.3”
 * TS 26.517 V19.3.0 clause 5.3.1A: “- Every other body part in the entity shall have a URI indicated in its Content-Location header per RFC 2557 [39] so that it may be cross-referenced by other resources in the same entity. The value of this header may be an absolute URI, or it may be expressed as a path that can be resolved relative to the base URI of the enclosing body part using the rules specified in clause 5 of [39].”
 */

#include "MbsfPeers.hh"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <thread>

using namespace daemonharness;

static const char *const API = "/nmbsf-mbs-ud-ingest/v1/sessions";

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 600).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

static size_t countOf(const std::string &text, const std::string &needle)
{
    size_t n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) n++;
    return n;
}

/* A part of a multipart/related body. */
struct Part {
    std::map<std::string, std::string> headers;   /* names in lower case */
    std::string body;
};

/* The parts of the multipart body of \p reply, split at the boundary that its Content-Type names. */
static std::vector<Part> partsOf(const Reply &reply)
{
    std::vector<Part> parts;
    const std::string type = reply.header("content-type");
    const size_t b = type.find("boundary=");
    if (b == std::string::npos) return parts;
    std::string boundary;
    if (type[b + 9] == '"') {
        const size_t end = type.find('"', b + 10);
        boundary = type.substr(b + 10, end == std::string::npos ? std::string::npos : end - b - 10);
    } else {
        const size_t end = type.find(';', b + 9);
        boundary = type.substr(b + 9, end == std::string::npos ? std::string::npos : end - b - 9);
    }
    const std::string delimiter = "--" + boundary;
    const std::string &body = reply.body;
    size_t at = body.find(delimiter);
    while (at != std::string::npos) {
        if (body.compare(at + delimiter.size(), 2, "--") == 0) break;
        const size_t line_end = body.find('\n', at);
        if (line_end == std::string::npos) break;
        const size_t next = body.find(delimiter, line_end + 1);
        if (next == std::string::npos) break;
        std::string chunk = body.substr(line_end + 1, next - line_end - 1);
        if (chunk.size() >= 2 && chunk.compare(chunk.size() - 2, 2, "\r\n") == 0) chunk.resize(chunk.size() - 2);
        else if (!chunk.empty() && chunk.back() == '\n') chunk.pop_back();
        size_t split = chunk.find("\r\n\r\n"), skip = 4;
        if (split == std::string::npos) { split = chunk.find("\n\n"); skip = 2; }
        Part part;
        const std::string head = split == std::string::npos ? chunk : chunk.substr(0, split);
        part.body = split == std::string::npos ? std::string() : chunk.substr(split + skip);
        std::istringstream lines(head);
        std::string line;
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string name = line.substr(0, colon), value = line.substr(colon + 1);
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
            while (!value.empty() && value.front() == ' ') value.erase(value.begin());
            part.headers[name] = value;
        }
        parts.push_back(part);
        at = next;
    }
    return parts;
}

static std::string headerOf(const Part &part, const std::string &name)
{
    const auto found = part.headers.find(name);
    return found == part.headers.end() ? std::string() : found->second;
}

/* The PUT of \p body to \p path, repeated until the answer is 200 and has the announcement with \p locators Session Descriptions (it has one when all the Distribution
 * Sessions are ESTABLISHED or ACTIVE), for at most \p seconds; the last answer. */
static Reply putUntilAnnounced(unsigned port, const std::string &path, const std::string &body, size_t locators, int seconds)
{
    Reply last;
    const auto begin = std::chrono::steady_clock::now();
    do {
        last = request(port, "PUT", path, body);
        if (last.status == 200 && countOf(last.body, "\"sessionDescriptionLocator\"") == locators && last.body.find("\"mbsUserServiceAnmt\"") != std::string::npos) return last;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    } while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds));
    return last;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-abs-locator");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    const std::string docroot = g_dir + "/docroot";
    ::mkdir(docroot.c_str(), 0755);
    Daemon d;
    const bool up = start(d, argv[1], port, 30,
        "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n"
        "  userServiceAnnouncement:\n    mbr: 1 Mbps\n    ssmSourceAddress: 10.0.0.2\n    ssmDestinationAddress: 232.1.1.2\n    ssmPort: 4001\n    docRoot: " + docroot + "\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const Reply service_reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
            "{\"extServiceIds\":[\"urn:example:absolute\"],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\",\"VIA_MBS_5\"],"
            "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Absolute\"}],\"mainServLang\":\"eng\"}");
        const std::string service = service_reply.status == 201 ? createdId(service_reply) : std::string();
        check(service_reply.status == 201 && !service.empty(), "the MBS User Service is created");

        /* The keys, and the names of their Session Descriptions as one segment of a URL. */
        const std::vector<std::pair<std::string, std::string>> keys = {{"K1", "K1"}, {"a?b#c d", "a%3Fb%23c%20d"}};
        std::string infos;
        int tmgi = 91;
        for (const auto &k : keys) infos += (infos.empty() ? "" : ",") + std::string("\"") + k.first + "\":" + packetSession("1 Mbps", tmgiSessionId("0000" + std::to_string(tmgi++)));
        const std::string body = ingestBody(service, infos);
        const Reply created = request(port, "POST", API, body);
        check(created.status == 201, "an Ingest Session of two Distribution Sessions is created (got " + std::to_string(created.status) + ")");
        const std::string path = pathOf(created.header("location"));
        const std::string ingest_id = path.substr(path.rfind('/') + 1);
        const Reply announced = putUntilAnnounced(port, path, body, keys.size(), 60);
        check(announced.status == 200 && countOf(announced.body, "\"sessionDescriptionLocator\"") == keys.size(),
              "the Distribution Sessions are established and announced, a Session Description for each (got " + std::to_string(announced.status) + ", " +
                  std::to_string(countOf(announced.body, "\"sessionDescriptionLocator\"")) + " locators)");

        /* The locators of the announcement. */
        std::set<std::string> locators;
        for (size_t at = announced.body.find("\"sessionDescriptionLocator\""); at != std::string::npos; at = announced.body.find("\"sessionDescriptionLocator\"", at + 1)) {
            const size_t open = announced.body.find('"', announced.body.find(':', at));
            const size_t close = announced.body.find('"', open + 1);
            locators.insert(announced.body.substr(open + 1, close - open - 1));
        }
        const std::string base = "http://127.0.0.1:" + std::to_string(g_mbsafPort) + "/x-5gmag-service-announcements/v1/mbs-1/user-data-ingest-session/" + ingest_id + "/";
        std::set<std::string> expected;
        for (const auto &k : keys) expected.insert(base + k.second + ".sdp");
        check(locators == expected, "0c05789bdac4 the sessionDescriptionLocator of each Distribution Session is the URL under which the MBS AF serves its Session Description");
        bool absolute = !locators.empty();
        for (const std::string &l : locators)
            if (!(l.rfind("http://", 0) == 0 || l.rfind("https://", 0) == 0) || l.find('#') != std::string::npos || l.find(' ') != std::string::npos) absolute = false;
        check(absolute, "0c05789bdac4 each locator is an absolute http or https URL without a fragment");

        /* The bundle at the MBS User Service Announcement URL: the Content-Location of each Session Description document is the locator that the announcement gives. */
        const std::string url = stringMember(announced.body, "mbsUserServiceAnmtUrl");
        const Reply bundle = request(g_mbsafPort, "GET", url.find("/3gpp-mbs") == std::string::npos ? std::string() : url.substr(url.find("/3gpp-mbs")), "", "application/json",
                                     {"Accept: multipart/related"}, true);
        const std::vector<Part> parts = partsOf(bundle);
        std::set<std::string> locations;
        bool all_sdp = parts.size() == keys.size() + 1;
        size_t location_headers = 0;
        for (size_t i = 1; i < parts.size(); i++) {
            locations.insert(headerOf(parts[i], "content-location"));
            location_headers++;
            if (headerOf(parts[i], "content-type") != "application/sdp" || parts[i].body.compare(0, 3, "v=0") != 0) all_sdp = false;
        }
        check(bundle.status == 200 && all_sdp && locations == locators && location_headers == keys.size(),
              "0c05789bdac4 the body part of each Session Description in the bundle has the locator of the announcement as its Content-Location (got " +
                  std::to_string(bundle.status) + ", " + std::to_string(parts.size()) + " parts)");

        /* The URL leads to the document. */
        const std::string first = *expected.begin();
        const Reply sdp = request(g_mbsafPort, "GET", pathOf(first), "", "application/json", {}, true);
        check(sdp.status == 200 && sdp.body.compare(0, 3, "v=0") == 0 && sdp.header("content-type").find("application/sdp") == 0,
              "0c05789bdac4 a GET of the locator at the MBS AF gives the Session Description (got " + std::to_string(sdp.status) + ")");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
