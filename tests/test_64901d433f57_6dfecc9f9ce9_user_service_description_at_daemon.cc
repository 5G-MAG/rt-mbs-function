/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS User Service Description, the schedule and the announcement channel, test of the daemon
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

/* Cases whose rows these tests prove as well:
 * Case baf7e6d615c1:
 * TS 26.517 V19.3.0 clause 5.2.7: "The MBS Distribution Session shall be available to the MBS Client during the time interval(s) announced by the session schedule. The MBS Client shall not activate reception of that MBS Distribution Session outside this time window."
 */

/* Cases 64901d433f57 6dfecc9f9ce9 3edde6612707 06fe79fd9431 1e7d1e753b4d 76661b55fb2d 139408d6f6c6 418744f20c80 2e664a900a18 352633b570c1 61244385f216 6298377411ef
 * (the MBS User Service Descriptions document that the MBSF gives at MBS-5, with the Session Descriptions of the bundle), 144bf6f715fa (the MBS User Service Announcement
 * Channel), e49626693808 (the three ServiceAnnouncementModes), 33a7bc7608e3 (the activation at the start of each scheduled time) and c49f515478f5 (the MBSF is the entry
 * of the service mode).
 *
 * An Ingest Session is answered only when the MB-SMF has created its MBS Session and the MBSTF its Distribution Session, so the test starts the real open5gs-mbsfd (its
 * path is the first argument) with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that the NRF names. The MBSF is configured with the traffic
 * flow of the broadcast distribution and with an announcement channel. What an MBS Client gets at MBS-5 is read at the MBS AF server of the daemon: the document of
 * the MBS User Service Announcement URL of the Ingest Session (multipart/related, the JSON document and a Session Description document for each Distribution Session) and
 * the document for a service class.
 *
 * TS 26.517 V19.3.0 Table 5.2.2-1: "userServiceDescriptions | array(UserServiceDescription) | M | 1..N | A set of one or more User Service Description objects (see clause 5.2.3)."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "serviceIds | array(Uri) | M | 1..N | The set of External service identifiers for the MBS User Service as defined in table 4.5.7-1 of TS 26.502 [6]. Each value is expressed as a URI."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "names | array(object) | O | 1..N | The Service names of the MBS User Service as defined in table 4.5.7-1 of TS 26.502 [6]. Each service name is differentiated by a language as defined in the lang property."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "| name | string | M | 1 | One of the Service names."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "descriptions | array(object) | O | 1..N | The Service descriptions of the MBS User Service as defined in table 4.5.7-1 of TS 26.502 [6]."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "| description | string | M | 1 | One of the Service descriptions."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "distributionSessionDescriptions | array(DistributionSessionDescription) | M | 1..N | One or more MBS Distribution Session Descriptions for the MBS User Service (see clause 5.2.4)."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "serviceScheduleDescriptions | array(ServiceScheduleDescription) | O | 1..N | The Active periods of the MBS User Data Ingest Session as defined in clause 4.5.5 of TS 26.502 [6]. An array of service schedules indicating when the MBS User Service is scheduled to be active (see clause 5.2.7). If omitted, the MBS User Service is always active (see NOTE)."
 * TS 26.517 V19.3.0 clause 5.1.1: "Each User Service Description object shall include at least one Distribution Service Description object describing the set of MBS Distribution Sessions currently associated with the MBS User Service Session."
 * TS 26.517 V19.3.0 clause 5.1.1: "- The Distribution Session Description object shall refer to one Session Description document."
 * TS 26.517 V19.3.0 clause 5.1.1: "Each User Service Description object may include Service Schedule Description objects. If included, the UE can expect to receive MBS User Service data during the time periods described in the Service Schedule Description object."
 * TS 26.517 V19.3.0 Table 5.2.4-1: "applicationServiceDescriptions | array(ApplicationServiceDescription) | O | 1..1 | If present, an array containing a set of one or more Application Service Descriptions for the MBS User Service (see clause 5.2.6 and text below this table)."
 * TS 26.517 V19.3.0 clause 5.2.5: "Each MBS Distribution Session shall be described by a Session Description document that shall be formatted according to RFC 8866 [8]. The Session Description document may be packaged in the same MBS User Service Bundle (see clause 5.3.1A) as the MBS User Service Descriptions document."
 * TS 26.517 V19.3.0 clause 5.2.7: "The Schedule Description object may be delivered to the MBS Client prior to the MBS Distribution Session as part of the User Service Description document (see clause 5.2.2) and may be updated subsequently along with that document."
 * TS 26.517 V19.3.0 Table 5.2.7-1: "id | string | M | 1 | An identifier for the MBS User Service Session instance described by this object, unique within the scope of the MBS System. This value is invariant across all versions of the object."
 * TS 26.517 V19.3.0 Table 5.2.7-1: "version | integer | M | 1 | The version number of this scheduled MBS User Service Session instance. The value increases monotonically whenever a change to the remaining properties needs to be signalled to the MBS Client. Minimum value: 1."
 * TS 26.502 V19.6.0 clause 5.3A: "The procedures depicted in figure 5.3A-1 are optionally followed in deployments where an MBS User Service Announcement Channel is provided at reference point MBS-4-MC as part of the MBS System. Where deployed, the MBS User Service Announcement Channel shall be provisioned as an MBS Distribution Session using the OBJECT_CAROUSEL operating mode of the Object Distribution Method."
 * TS 29.580 V19.6.0 clause 6.1.6.3.3: "The enumeration ServiceAnnouncementMode represents MBS User Service Announcement Modes. It shall comply with the provisions of table 6.1.6.3.3-1."
 * TS 29.580 V19.6.0 Table 6.1.6.3.3-1: "VIA_MBS_5 | Indicates that the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client at reference point MBS-5. |"
 * TS 29.580 V19.6.0 Table 6.1.6.3.3-1: "VIA_MBS_DISTRIBUTION_SESSION | Indicates that the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client via the MBS Distribution Session at reference point MBS-4-MC. |"
 * TS 29.580 V19.6.0 Table 6.1.6.3.3-1: "PASSED_BACK | Indicates that the MBS User Service Announcement compiled by the MBSF is passed back to the MBS Application Provider by the MBSF, and then advertised to the MBSF Client via application-private means at reference point MBS-8. |"
 * TS 23.247 V19.3.0 clause 6.16: "The AF may send data starting either at the start time or at any scheduled activation times. If the AF sends data using an multicast MBS Session at a scheduled activation time, it shall first activate the multicast MBS Session at that scheduled activation time."
 * TS 23.247 V19.3.0 clause A: "For service mode, MBSF shall be used, i.e. either Configuration 2 or Configuration 3 shall be used. In this case, the MBSF instructs the MBSTF to modify the MBS data (e.g. including the FEC or MBS data transcoding)."
 */

#include "MbsfPeers.hh"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <thread>

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1200).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

static const char *const MBSTF = "/nmbstf-distsession/v1/dist-sessions";
static const char *const API = "/nmbsf-mbs-ud-ingest/v1/sessions";
static const char *const CLASS_QUERY = "/3gpp-mbs-user-service-discovery/v1/user-service-descriptions?service-class=urn%3Aoma%3Abcast%3Aoma_bsc%3Ast%3A1.0";

static size_t countOf(const std::string &text, const std::string &needle)
{
    size_t n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) n++;
    return n;
}

/* The text of the JSON array that is the value of the member \p name of \p json, empty when there is none. */
static std::string arrayMember(const std::string &json, const std::string &name)
{
    const auto at = json.find("\"" + name + "\":");
    if (at == std::string::npos) return std::string();
    const size_t i = json.find('[', at);
    if (i == std::string::npos) return std::string();
    int depth = 0;
    bool in_string = false;
    for (size_t j = i; j < json.size(); j++) {
        const char c = json[j];
        if (in_string) { if (c == '\\') j++; else if (c == '"') in_string = false; continue; }
        if (c == '"') in_string = true;
        else if (c == '[') depth++;
        else if (c == ']' && --depth == 0) return json.substr(i, j - i + 1);
    }
    return std::string();
}

/* The objects that are the elements of the JSON array \p array. */
static std::vector<std::string> elementsOf(const std::string &array)
{
    std::vector<std::string> objects;
    int depth = 0;
    bool in_string = false;
    size_t begin = 0;
    for (size_t j = 1; j < array.size(); j++) {
        const char c = array[j];
        if (in_string) { if (c == '\\') j++; else if (c == '"') in_string = false; continue; }
        if (c == '"') in_string = true;
        else if (c == '{') { if (depth++ == 0) begin = j; }
        else if (c == '}' && --depth == 0) objects.push_back(array.substr(begin, j - begin + 1));
    }
    return objects;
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

/* The lines of an SDP document, without the line ends. */
static std::vector<std::string> sdpLines(const std::string &sdp)
{
    std::vector<std::string> lines;
    std::istringstream in(sdp);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

/* The SDP document \p sdp has the structure that RFC 8866 gives a session description: the lines v, o, s, then (the session level) c b t r z k a in that order, then
 * the media description that starts with m; each line is <type>=<value> and the value of o, s, t and m are of their form. */
static bool isSessionDescription(const std::string &sdp, std::string &why)
{
    const std::vector<std::string> lines = sdpLines(sdp);
    const std::string order = "voseiupcbtrzka";   /* the order of the session level lines (RFC 8866, section 5) */
    size_t rank = 0;
    bool in_media = false;
    std::string seen;
    for (const std::string &line : lines) {
        if (line.size() < 3 || line[1] != '=') { why = "not a <type>=<value> line: " + line; return false; }
        const char type = line[0];
        seen += type;
        if (type == 'm') { in_media = true; continue; }
        if (in_media) continue;
        const size_t at = order.find(type);
        if (at == std::string::npos || at < rank) { why = std::string("line out of order: ") + line; return false; }
        rank = at;
    }
    if (lines.empty() || lines[0] != "v=0") { why = "the first line is not v=0"; return false; }
    if (seen.size() < 4 || seen[1] != 'o' || seen[2] != 's') { why = "no o= and s= after v=: " + seen; return false; }
    if (seen.find('t') == std::string::npos || seen.find('m') == std::string::npos) { why = "no t= or m= line: " + seen; return false; }
    for (const std::string &line : lines) {
        if (line[0] == 'o' && !matches(line, "^o=\\S+ [0-9]+ [0-9]+ IN IP[46] \\S+$")) { why = "o= is not <username> <sess-id> <sess-version> <nettype> <addrtype> <address>: " + line; return false; }
        if (line[0] == 's' && line.size() < 3) { why = "s= is empty"; return false; }
        if (line[0] == 't' && !matches(line, "^t=[0-9]+ [0-9]+$")) { why = "t= is not <start-time> <stop-time>: " + line; return false; }
        if (line[0] == 'm' && !matches(line, "^m=[a-z]+ [0-9]+ \\S+ \\S+")) { why = "m= is not <media> <port> <proto> <fmt>: " + line; return false; }
    }
    return true;
}

/* An MBS User Service of the broadcast type with the external service identifiers \p ids (the text of JSON strings), the announcement modes \p modes, and names and
 * descriptions in two languages; its identifier. */
static std::string createDescribed(unsigned port, const std::string &ids, const std::string &modes)
{
    const Reply reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
        "{\"extServiceIds\":[" + ids + "],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"BROADCAST\",\"servAnnModes\":[" + modes + "],"
        "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Name EN\",\"servDescrip\":\"Desc EN\"},{\"language\":\"fra\",\"servName\":\"Nom FR\",\"servDescrip\":\"Desc FR\"}],"
        "\"mainServLang\":\"eng\"}");
    return reply.status == 201 ? createdId(reply) : std::string();
}

/* The date and time \p at, as the date-time of the OpenAPI specifications has it. */
static std::string isoAt(std::time_t at)
{
    std::tm parts{};
    gmtime_r(&at, &parts);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &parts);
    return text;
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

/* A reading of the state of the Distribution Session of an Ingest Session, at a time. */
struct Sample {
    double at;            /* seconds since the epoch */
    std::string state;    /* empty when the Ingest Session is not there */
};

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-user-service-description");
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
        "  actPeriodGoToEstablishedState: 1000\n"
        "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n"
        "  userServiceAnnouncement:\n    mbr: 1 Mbps\n    ssmSourceAddress: 10.0.0.2\n    ssmDestinationAddress: 232.1.1.2\n    ssmPort: 4001\n    docRoot: " + docroot + "\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");

        /* The MBSF is the entry of the service mode: the one NF instance of the type MBSF offers the user service API and the ingest API, and its requests are what the
         * MB-SMF and the MBSTF get for an Ingest Session. */
        const auto registrations = peers.requests("PUT", "/nnrf-nfm/v1/nf-instances/");
        check(!registrations.empty() && matches(registrations[0].body, "\"nfType\"\\s*:\\s*\"MBSF\"") && matches(registrations[0].body, "\"serviceName\"\\s*:\\s*\"nmbsf-mbs-us\"") &&
                  matches(registrations[0].body, "\"serviceName\"\\s*:\\s*\"nmbsf-mbs-ud-ingest\""),
              "c49f515478f5 the MBSF is one NF instance of the type MBSF that offers the nmbsf-mbs-us and the nmbsf-mbs-ud-ingest services, the entry of an MBS Application Provider for the service mode");

        /* The three ServiceAnnouncementModes are accepted, each alone and all together. */
        for (const char *mode : {"VIA_MBS_5", "VIA_MBS_DISTRIBUTION_SESSION", "PASSED_BACK"}) {
            const Reply reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
                std::string("{\"extServiceIds\":[\"urn:example:mode-") + mode + "\"],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"" + mode +
                "\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Service\"}],\"mainServLang\":\"eng\"}");
            check(reply.status == 201 && matches(reply.body, std::string("\"servAnnModes\"\\s*:\\s*\\[\\s*\"") + mode + "\"\\s*\\]"),
                  std::string("e49626693808 the ServiceAnnouncementMode ") + mode + " is accepted and is what the MBS User Service has (got " + std::to_string(reply.status) + ")");
        }
        const std::string all_modes = createDescribed(port, "\"urn:example:all-modes\"", "\"VIA_MBS_5\",\"VIA_MBS_DISTRIBUTION_SESSION\",\"PASSED_BACK\"");
        check(!all_modes.empty() && matches(request(port, "GET", "/nmbsf-mbs-us/v1/mbs-user-services/" + all_modes).body,
                  "\"servAnnModes\"\\s*:\\s*\\[\\s*\"VIA_MBS_5\"\\s*,\\s*\"VIA_MBS_DISTRIBUTION_SESSION\"\\s*,\\s*\"PASSED_BACK\"\\s*\\]"),
              "e49626693808 a service that has all three modes is created and has the three");

        /* The MBS User Service Announcement Channel: provisioned at the MBSTF as an Object Distribution Session in the carousel operating mode. */
        check(waitFor([&peers] {
                  for (const auto &r : peers.requestsTo("POST", MBSTF)) if (matches(r.body, "\"objAcquisitionIdPush\"\\s*:\\s*\"carousel\"")) return true;
                  return false;
              }, 40),
              "144bf6f715fa the MBSF creates the Distribution Session of the MBS User Service Announcement Channel at the MBSTF");
        std::string channel;
        for (const auto &r : peers.requestsTo("POST", MBSTF)) if (matches(r.body, "\"objAcquisitionIdPush\"\\s*:\\s*\"carousel\"")) channel = r.body;
        const std::string channel_data = objectMember(channel, "objDistributionData");
        check(matches(channel_data, "\"objDistributionOperatingMode\"\\s*:\\s*\"CAROUSEL\"") && channel.find("pktDistributionData") == std::string::npos,
              "144bf6f715fa the channel is an MBS Distribution Session of the Object Distribution Method (objDistributionData, no packet data) in the carousel operating mode");
        check(matches(channel, "\"destIpAddr\"\\s*:\\s*\\{\\s*\"ipv4Addr\"\\s*:\\s*\"232.1.1.2\"") && matches(channel, "\"srcIpAddr\"\\s*:\\s*\\{\\s*\"ipv4Addr\"\\s*:\\s*\"10.0.0.2\"") &&
                  matches(channel, "\"portNumber\"\\s*:\\s*4001") && matches(channel, "\"mbr\"\\s*:\\s*\"1 Mbps\""),
              "144bf6f715fa the Distribution Session of the channel has the multicast address, the source, the port and the bit rate of the configuration of the channel");

        /* The user service that has two service identifiers, names and descriptions in two languages, and an Ingest Session of a streaming Object Distribution Session
         * and a packet one, with active periods that are far in the future. */
        const std::string service_b = createDescribed(port, "\"urn:example:s1\",\"urn:example:s2\"", "\"PASSED_BACK\",\"VIA_MBS_5\"");
        check(!service_b.empty(), "the MBS User Service of the two service identifiers is created");
        const std::string stream = "{\"maxContBitRate\":\"2 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\","
            "\"objAcqIds\":[\"live/manifest.mpd\"],\"objIngUri\":\"http://127.0.0.1:9/ingest/\"}}";
        const std::time_t now = std::time(nullptr);
        const std::time_t b_start1 = now + 600, b_stop1 = now + 630, b_start2 = now + 660, b_stop2 = now + 690;
        const std::string windows_b = "\"actPeriods\":[{\"startTime\":\"" + isoAt(b_start1) + "\",\"stopTime\":\"" + isoAt(b_stop1) + "\"},{\"startTime\":\"" + isoAt(b_start2) +
            "\",\"stopTime\":\"" + isoAt(b_stop2) + "\"}]";
        const std::string infos_b = "\"S1\":" + stream + ",\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000041"));
        const std::string body_b = ingestBody(service_b, infos_b, windows_b);
        const Reply created_b = request(port, "POST", API, body_b);
        check(created_b.status == 201, "the Ingest Session of the two Distribution Sessions is created (got " + std::to_string(created_b.status) + ")");
        const std::string path_b = pathOf(created_b.header("location"));
        const Reply announced_b = putUntilAnnounced(port, path_b, body_b, 2, 60);
        check(announced_b.status == 200 && countOf(announced_b.body, "\"sessionDescriptionLocator\"") == 2, "the two Distribution Sessions are established and announced (got " +
                  std::to_string(countOf(announced_b.body, "\"sessionDescriptionLocator\"")) + " Session Descriptions)");

        /* The service with one packet session and no active periods. */
        const std::string service_c = createDescribed(port, "\"urn:example:c1\"", "\"PASSED_BACK\",\"VIA_MBS_5\"");
        const std::string body_c = ingestBody(service_c, "\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000042")));
        const Reply created_c = request(port, "POST", API, body_c);
        check(created_c.status == 201, "the Ingest Session with no active periods is created (got " + std::to_string(created_c.status) + ")");
        const Reply announced_c = putUntilAnnounced(port, pathOf(created_c.header("location")), body_c, 1, 60);
        check(announced_c.status == 200 && announced_c.body.find("mbsUserServiceAnmtUrl") != std::string::npos, "and it is announced");

        /* The document at the MBS User Service Announcement URL: the JSON document and a Session Description for each Distribution Session. */
        const std::string url_b = stringMember(announced_b.body, "mbsUserServiceAnmtUrl");
        const std::string url_path_b = url_b.find("/3gpp-mbs") == std::string::npos ? std::string() : url_b.substr(url_b.find("/3gpp-mbs"));
        const Reply bundle = request(g_mbsafPort, "GET", url_path_b, "", "application/json", {"Accept: multipart/related"}, true);
        check(bundle.status == 200 && bundle.header("content-type").find("multipart/related") == 0, "the MBS User Service Announcement URL gives the bundle as multipart/related (got " +
                  std::to_string(bundle.status) + " " + bundle.header("content-type") + ")");
        const std::vector<Part> parts = partsOf(bundle);
        check(parts.size() == 3, "the bundle has the document and the Session Description of each of the two Distribution Sessions (got " + std::to_string(parts.size()) + " parts)");
        const std::string doc = parts.empty() ? std::string() : parts[0].body;
        check(headerOf(parts.empty() ? Part() : parts[0], "content-type").find("application/3gpp-mbs-user-service-descriptions+json") == 0,
              "the first part is the MBS User Service Descriptions document");
        std::printf("INFO: document: %s\n", doc.c_str());

        const std::vector<std::string> descriptions = elementsOf(arrayMember(doc, "userServiceDescriptions"));
        check(descriptions.size() == 1, "64901d433f57 the document of the Ingest Session has the userServiceDescriptions array with one User Service Description object (got " +
                  std::to_string(descriptions.size()) + ")");
        const std::string one = descriptions.empty() ? std::string() : descriptions[0];
        check(matches(arrayMember(one, "serviceIds"), "^\\[\\s*\"urn:example:s1\"\\s*,\\s*\"urn:example:s2\"\\s*\\]$"),
              "76661b55fb2d serviceIds has the External service identifiers of the MBS User Service, each as a URI");

        const std::vector<std::string> names = elementsOf(arrayMember(one, "names"));
        check(names.size() == 2 && matches(names[0], "\"name\"\\s*:\\s*\"Name EN\"") && matches(names[0], "\"lang\"\\s*:\\s*\"eng\"") && matches(names[1], "\"name\"\\s*:\\s*\"Nom FR\"") &&
                  matches(names[1], "\"lang\"\\s*:\\s*\"fra\""),
              "6dfecc9f9ce9 3edde6612707 names has one entry for each language of the provisioned names, with the name and its ISO 639-2 alpha-3 language");
        const std::vector<std::string> texts = elementsOf(arrayMember(one, "descriptions"));
        check(texts.size() == 2 && matches(texts[0], "\"description\"\\s*:\\s*\"Desc EN\"") && matches(texts[0], "\"lang\"\\s*:\\s*\"eng\"") &&
                  matches(texts[1], "\"description\"\\s*:\\s*\"Desc FR\"") && matches(texts[1], "\"lang\"\\s*:\\s*\"fra\""),
              "06fe79fd9431 1e7d1e753b4d descriptions has one entry for each language of the provisioned descriptions, with the description and its language");

        const std::vector<std::string> sessions = elementsOf(arrayMember(one, "distributionSessionDescriptions"));
        check(sessions.size() == 2, "139408d6f6c6 distributionSessionDescriptions has a description for each of the two Distribution Sessions (got " + std::to_string(sessions.size()) + ")");
        std::string packet_description, object_description;
        for (const std::string &s : sessions) {
            if (matches(s, "\"distributionMethod\"\\s*:\\s*\"PACKET\"")) packet_description = s;
            if (matches(s, "\"distributionMethod\"\\s*:\\s*\"OBJECT\"")) object_description = s;
        }
        check(!packet_description.empty() && !object_description.empty(), "139408d6f6c6 one is for the Packet Distribution Method and one for the Object Distribution Method");

        /* Each Distribution Session Description refers to one Session Description document, which is in the bundle. */
        std::vector<std::string> locations;
        for (size_t i = 1; i < parts.size(); i++) locations.push_back(headerOf(parts[i], "content-location"));
        const std::string packet_locator = stringMember(packet_description, "sessionDescriptionLocator"), object_locator = stringMember(object_description, "sessionDescriptionLocator");
        check(!packet_locator.empty() && !object_locator.empty() && packet_locator != object_locator && std::count(locations.begin(), locations.end(), packet_locator) == 1 &&
                  std::count(locations.begin(), locations.end(), object_locator) == 1 && locations.size() == 2,
              "418744f20c80 each Distribution Session Description refers to one Session Description document: its sessionDescriptionLocator (" + packet_locator + ", " + object_locator +
                  ") is the Content-Location of one document of the bundle, and each document is referred to once");

        /* The Session Description documents are in the form of RFC 8866. */
        bool all_sdp = parts.size() > 1, all_crlf = parts.size() > 1;
        std::string reason;
        for (size_t i = 1; i < parts.size(); i++) {
            if (headerOf(parts[i], "content-type") != "application/sdp" || !isSessionDescription(parts[i].body, reason)) all_sdp = false;
            if (parts[i].body.find("\r\n") == std::string::npos || sdpLines(parts[i].body).size() != countOf(parts[i].body, "\r\n")) all_crlf = false;
            std::printf("INFO: %s: %s\n", headerOf(parts[i], "content-location").c_str(), parts[i].body.c_str());
        }
        check(all_sdp, "2e664a900a18 each Session Description document is application/sdp in the form of RFC 8866: v=0, o=, s=, t= and the media description m= with its connection (" + reason + ")");
        std::printf("INFO: every line of the Session Descriptions ends with CRLF: %s\n", all_crlf ? "yes" : "no");
        check(parts.size() == 3 && matches(parts[1].body, "(^|\n)c=IN IP4 232\\.1\\.1\\.1\r?\n") && matches(parts[1].body, "(^|\n)a=source-filter:incl IN IP4 \\* 10\\.0\\.0\\.1\r?\n"),
              "2e664a900a18 the Session Description of a Distribution Session gives the multicast address and the source of the traffic flow that the MBSF nominated");

        /* The application service description is for the Object Distribution Session that has an entry point. */
        const std::vector<std::string> app = elementsOf(arrayMember(object_description, "applicationServiceDescriptions"));
        check(app.size() == 1 && matches(app[0], "\"entryPointLocator\"\\s*:\\s*\"http://127.0.0.1:9/ingest/live/manifest.mpd\"") && matches(app[0], "\"contentType\"\\s*:\\s*\"application/dash\\+xml\""),
              "352633b570c1 the Object Distribution Session of the streaming has the applicationServiceDescriptions with the entry point (the manifest, application/dash+xml)");
        check(packet_description.find("applicationServiceDescriptions") == std::string::npos,
              "352633b570c1 and the Packet Distribution Session, which has no entry point, has none");

        /* The schedule of the active periods. */
        const std::vector<std::string> schedules = elementsOf(arrayMember(one, "serviceScheduleDescriptions"));
        bool well_formed = schedules.size() == 2;
        for (const std::string &s : schedules)
            well_formed = well_formed && !stringMember(s, "id").empty() && matches(s, "\"version\"\\s*:\\s*[1-9][0-9]*") && !stringMember(s, "start").empty() && !stringMember(s, "stop").empty();
        check(well_formed && stringMember(schedules[0], "start").compare(0, 19, isoAt(b_start1), 0, 19) == 0 && stringMember(schedules[0], "stop").compare(0, 19, isoAt(b_stop1), 0, 19) == 0 &&
                  stringMember(schedules[1], "start").compare(0, 19, isoAt(b_start2), 0, 19) == 0 && stringMember(schedules[1], "stop").compare(0, 19, isoAt(b_stop2), 0, 19) == 0 &&
                  stringMember(schedules[0], "id") != stringMember(schedules[1], "id"),
              "61244385f216 the User Service Description has a Service Schedule Description for each active period of the Ingest Session (the id, a version from 1, the start and the stop), "
              "and they are in the document before the first period has begun");
        const Reply by_class = request(g_mbsafPort, "GET", CLASS_QUERY, "", "application/json", {"Accept: multipart/related"}, true);
        const std::vector<Part> class_parts = partsOf(by_class);
        const std::vector<std::string> by_class_objects = class_parts.empty() ? std::vector<std::string>() : elementsOf(arrayMember(class_parts[0].body, "userServiceDescriptions"));
        check(by_class.status == 200 && by_class_objects.size() == 2, "64901d433f57 the document for a service class has a User Service Description object for each of the two services of the class (got " +
                  std::to_string(by_class_objects.size()) + ")");
        size_t with_schedule = 0, without_schedule = 0;
        for (const std::string &o : by_class_objects) (o.find("serviceScheduleDescriptions") != std::string::npos ? with_schedule : without_schedule)++;
        check(with_schedule == 1 && without_schedule == 1, "61244385f216 the User Service Description of the service that has no active period has no Service Schedule Descriptions, the other has them");
        const Reply passed_back = announced_b;
        check(countOf(objectMember(passed_back.body, "mbsUserServiceAnmt"), "\"start\"") == 2, "61244385f216 the announcement that is passed back to the Application Provider has the same two schedules");

        /* The schedule is revised along with the document when the active periods change. */
        const std::time_t c_start = now + 800, c_stop = now + 830;
        const std::string revised_body = ingestBody(service_b, infos_b, "\"actPeriods\":[{\"startTime\":\"" + isoAt(c_start) + "\",\"stopTime\":\"" + isoAt(c_stop) + "\"}]");
        const Reply revised = request(port, "PUT", path_b, revised_body);
        check(revised.status == 200, "the PUT that changes the active periods is answered 200 (got " + std::to_string(revised.status) + ")");
        std::vector<std::string> revised_schedules;
        waitFor([&] {
            const Reply again = request(g_mbsafPort, "GET", url_path_b, "", "application/json", {"Accept: multipart/related"}, true);
            const std::vector<Part> again_parts = partsOf(again);
            if (again.status != 200 || again_parts.empty()) return false;
            const std::vector<std::string> again_descriptions = elementsOf(arrayMember(again_parts[0].body, "userServiceDescriptions"));
            if (again_descriptions.empty()) return false;
            revised_schedules = elementsOf(arrayMember(again_descriptions[0], "serviceScheduleDescriptions"));
            return revised_schedules.size() == 1;
        }, 40);
        check(revised_schedules.size() == 1 && stringMember(revised_schedules[0], "start").compare(0, 19, isoAt(c_start), 0, 19) == 0 &&
                  stringMember(revised_schedules[0], "stop").compare(0, 19, isoAt(c_stop), 0, 19) == 0,
              "6298377411ef the schedule in the document is updated along with it: after the active periods of the Ingest Session are changed it has the one new period");

        /* The activation at the start of each scheduled time: an Ingest Session of one Distribution Session, with two active periods; its state is read all the while. */
        const std::string service_a = createDescribed(port, "\"urn:example:a1\"", "\"PASSED_BACK\",\"VIA_MBS_5\"");
        const std::time_t a_now = std::time(nullptr);
        const std::time_t a_start1 = a_now + 14, a_stop1 = a_now + 20, a_start2 = a_now + 26, a_stop2 = a_now + 32;
        const std::string body_a = ingestBody(service_a, "\"A1\":" + packetSession("1 Mbps", tmgiSessionId("000043")),
            "\"actPeriods\":[{\"startTime\":\"" + isoAt(a_start1) + "\",\"stopTime\":\"" + isoAt(a_stop1) + "\"},{\"startTime\":\"" + isoAt(a_start2) + "\",\"stopTime\":\"" + isoAt(a_stop2) + "\"}]");
        const Reply created_a = request(port, "POST", API, body_a);
        check(created_a.status == 201, "the Ingest Session of the two active periods is created (got " + std::to_string(created_a.status) + ")");
        const std::string path_a = pathOf(created_a.header("location"));
        std::vector<Sample> samples;
        std::mutex samples_mutex;
        std::atomic<bool> stop(false);
        std::thread reader([&] {
            while (!stop) {
                const Reply got = request(port, "PUT", path_a, body_a);
                const double at = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
                std::smatch found;
                std::string state;
                if (got.status == 200 && std::regex_search(got.body, found, std::regex("\"mbsDistSessState\"\\s*:\\s*\"([A-Z_]+)\""))) state = found[1];
                {
                    std::lock_guard<std::mutex> lock(samples_mutex);
                    samples.push_back({at, state});
                }
                if (got.status == 404) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(700));
            }
        });
        const auto reading_from = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - reading_from < std::chrono::seconds(70)) {
            {
                std::lock_guard<std::mutex> lock(samples_mutex);
                if (!samples.empty() && samples.back().state.empty() && samples.back().at > static_cast<double>(a_stop2)) break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
        stop = true;
        reader.join();
        std::string sequence, previous = "?";
        for (const Sample &s : samples) {
            if (s.state == previous) continue;
            previous = s.state;
            sequence += (sequence.empty() ? "" : " ") + (s.state.empty() ? std::string("-") : s.state);
        }
        std::printf("INFO: states read: %s\n", sequence.c_str());
        auto stateAt = [&](double from, double to, const std::string &state) {
            for (const Sample &s : samples) if (s.at >= from && s.at <= to && s.state == state) return true;
            return false;
        };
        auto stateOnly = [&](double from, double to, const std::string &state) {
            bool any = false;
            for (const Sample &s : samples) if (s.at >= from && s.at <= to) { any = true; if (s.state != state) return false; }
            return any;
        };
        const double s1 = static_cast<double>(a_start1), e1 = static_cast<double>(a_stop1), s2 = static_cast<double>(a_start2), e2 = static_cast<double>(a_stop2);
        check(stateAt(0, s1 - 1.5, "ESTABLISHED") && !stateAt(0, s1 - 1.5, "ACTIVE"),
              "33a7bc7608e3 baf7e6d615c1 the Distribution Session is established before the first scheduled time, and is not active before it");
        check(stateAt(s1 + 1.5, e1 - 1.0, "ACTIVE") && stateOnly(s1 + 1.5, e1 - 1.0, "ACTIVE"), "33a7bc7608e3 baf7e6d615c1 it is ACTIVE from the start of the first scheduled time (the AF may send data from the start time)");
        check(stateAt(e1 + 1.5, s2 - 1.0, "ESTABLISHED") && !stateAt(e1 + 1.5, s2 - 1.0, "ACTIVE"), "33a7bc7608e3 it is ESTABLISHED, not active, between the two scheduled times");
        check(stateAt(s2 + 1.5, e2 - 1.0, "ACTIVE") && stateOnly(s2 + 1.5, e2 - 1.0, "ACTIVE"), "33a7bc7608e3 it is ACTIVE again from the start of the second scheduled time (the AF may send data at any scheduled activation time)");
        const std::string a_dist_id = stringMember(created_a.body, "mbsDistSessionId");
        /* What the MBSTF was told of the state of the Distribution Session, in order, each state once for a run of it: a PUT of the Ingest Session tells the state again, so that
         * the count of the PATCH requests depends on how many PUTs came while the session was in a state, and the runs are what is counted. */
        size_t activations = 0;
        std::string told_before;
        std::string told;
        for (const auto &r : peers.requests("PATCH", std::string(MBSTF) + "/" + a_dist_id)) {
            std::smatch value;
            if (!std::regex_search(r.body, value, std::regex("\"value\"\\s*:\\s*\"([A-Z_]+)\""))) continue;
            if (value[1] == told_before) continue;
            told_before = value[1];
            told += (told.empty() ? "" : " ") + told_before;
            if (told_before == "ACTIVE") activations++;
        }
        std::printf("INFO: the MBSTF was told: %s\n", told.c_str());
        check(!a_dist_id.empty() && activations == 2, "33a7bc7608e3 the MBSTF is told to make the Distribution Session ACTIVE once at the start of each of the two scheduled times (" +
                  std::to_string(activations) + " times: " + told + ")");
        check(!stateAt(e2 + 3, e2 + 60, "ACTIVE"), "33a7bc7608e3 and it is not active after the last scheduled time");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
