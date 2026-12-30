/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: nrParameters of a Broadcast Distribution Session, test of the daemon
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

/* Case 7bfb92f39cec. A Broadcast MBS Distribution Session is announced with nrParameters, the radio frequencies that the operator configured for its MBS FSA identifier
 * (mbsf.nrParameters). The MBSF has nothing to announce a session with when the operator listed no frequency for its FSA identifier (and none as the default), so a
 * create or an update of such a Broadcast session is refused, with the 400 that the rules of the body give, naming mbsFSAId. Before, the session was accepted and its
 * announcement left nrParameters out.
 *
 * The real open5gs-mbsfd (its path is the first argument) is started with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF. Its mbsf.nrParameters
 * lists one frequency, for the FSA identifier 00B001, and no default.
 *
 * TS 26.517 V19.3.0 Table 5.2.9-1: “nrParameters | array(NrParameterSet) | M | 1..N | (Broadcast MBS Distribution Session only.) The New Radio transmission parameters in the parent service areas, expressed using the data type specified in table 5.2.9-2.”
 * TS 26.517 V19.3.0 clause 5.2.9: “NOTE 2: The radio frequencies may be obtained by interrogating the OAM using the value of the mbsFSAId property as a lookup key.”
 * TS 26.502 V19.6.0 Table 4.5.8-1: “Radio parameters | 0..* | MBSF | (Broadcast MBS Session only.) Radio transmission parameters of the advertised MBS Distribution Session in its target service areas. The values are obtained by the MBSF from the OAM using the MBS Frequency Selection Area (FSA) Identifier (see above) as the lookup key.”
 */

#include "MbsfPeers.hh"

#include <algorithm>
#include <filesystem>
#include <fstream>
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

/* The PUT of \p body to \p path, repeated until the answer is 200 and has the announcement with \p locators Session Descriptions, for at most \p seconds; the last answer. */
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

/* An ingest body of one Broadcast Distribution Session \p key, with the MBS FSA identifier \p fsa when it is not empty. */
static std::string broadcastBody(const std::string &service, const std::string &key, int tmgi, const std::string &fsa)
{
    const std::string extra = tmgiSessionId("0000" + std::to_string(tmgi)) + (fsa.empty() ? std::string() : ",\"mbsFSAId\":\"" + fsa + "\"");
    return ingestBody(service, "\"" + key + "\":" + packetSession("1 Mbps", extra));
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-nr-parameters");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();
    g_nrParameters = "  nrParameters:\n    - mbsFSAId: 00B001\n      freqBandIndicator: 78\n      aRFCNValue: 633334\n";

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
            "{\"extServiceIds\":[\"urn:example:nr\"],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\",\"VIA_MBS_5\"],"
            "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Nr\"}],\"mainServLang\":\"eng\"}");
        const std::string service = service_reply.status == 201 ? createdId(service_reply) : std::string();
        check(!service.empty(), "the MBS User Service of a broadcast service is created");

        /* The FSA identifier that has a frequency: accepted, and announced with it. */
        const std::string listed = broadcastBody(service, "K1", 81, "00B001");
        const Reply created = request(port, "POST", API, listed);
        check(created.status == 201, "7bfb92f39cec a Broadcast session whose FSA identifier has a configured frequency is created (got " + std::to_string(created.status) + ")");
        const std::string path = pathOf(created.header("location"));
        const Reply announced = putUntilAnnounced(port, path, listed, 1, 60);
        check(announced.status == 200 && countOf(announced.body, "\"sessionDescriptionLocator\"") == 1,
              "the Distribution Session is established and announced (got " + std::to_string(announced.status) + ")");
        check(matches(announced.body, "\"nrParameters\"\\s*:\\s*\\[\\s*\\{[^}]*\"freqBandIndicator\"\\s*:\\s*78[^}]*\"aRFCNValue\"\\s*:\\s*633334") ||
              matches(announced.body, "\"nrParameters\"\\s*:\\s*\\[\\s*\\{[^}]*\"aRFCNValue\"\\s*:\\s*633334[^}]*\"freqBandIndicator\"\\s*:\\s*78"),
              "7bfb92f39cec the announcement of the Broadcast session has nrParameters with the frequency that the operator configured for its FSA identifier");

        /* The FSA identifier that has none, and a session that names none (there is no default): refused where they are provisioned. */
        const Reply unlisted = request(port, "POST", API, broadcastBody(service, "K2", 82, "00B002"));
        check(unlisted.status == 400 && matches(unlisted.body, "mbsDisSessInfos\\.K2\\.mbsFSAId") && matches(unlisted.body, "nrParameters"),
              "7bfb92f39cec a Broadcast session whose FSA identifier has no configured frequency is refused with 400 naming mbsFSAId (got " + std::to_string(unlisted.status) + ")");
        const Reply unnamed = request(port, "POST", API, broadcastBody(service, "K3", 83, std::string()));
        check(unnamed.status == 400 && matches(unnamed.body, "mbsDisSessInfos\\.K3\\.mbsFSAId"),
              "7bfb92f39cec a Broadcast session that names no FSA identifier, with no default frequency, is refused with 400 naming mbsFSAId (got " + std::to_string(unnamed.status) + ")");

        /* An update gives the session what a create would be refused: the same 400. */
        const Reply updated = request(port, "PUT", path, broadcastBody(service, "K1", 81, "00B002"));
        check(updated.status == 400 && matches(updated.body, "mbsDisSessInfos\\.K1\\.mbsFSAId"),
              "7bfb92f39cec an update that gives the Broadcast session an FSA identifier without a frequency is refused with 400 as a create is (got " + std::to_string(updated.status) + ")");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
