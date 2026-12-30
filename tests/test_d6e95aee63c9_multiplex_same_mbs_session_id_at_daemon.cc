/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Distribution Sessions of a multiplex have the same MBS Session Identifier, test of the daemon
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

/* Case d6e95aee63c9 (the same MBS Session Identifier for all the MBS Distribution Sessions of a multiplex), proved at the real open5gs-mbsfd (its path is the first
 * argument), with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF. The function that judges the identifiers has its own test
 * (test_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules.cc); here it is what an Ingest Session gets from the daemon: the representation that it is created
 * with, and what the MB-SMF is asked.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: "Multiplexed service flag | 0..1 | | If set, all MBS Distribution Sessions in the scope of the same parent MBS User Data Ingest Session with identical or empty sets of Target service areas shall be multiplexed onto the same MBS Session. All MBS Distribution Sessions in the multiplex shall be assigned the same MBS Session Identifier."
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “multiplexedServFlag | boolean | O | 0..1 | Represents an indication that this MBS Distribution Session belongs to a multiplex, i.e. forms part of a set of MBS Distribution Sessions under the same parent MBS User Data Ingest Session with identical or empty set(s) of target service areas and multiplexed onto the same MBS Session. This attribute shall be: - set to "true" to indicate that the MBS Distribution Session belongs to a multiplex; or - set to "false" to indicate that the MBS Distribution Session does not belong to a multiplex. The default value is "false", if omitted. |”
 */

#include "MbsfPeers.hh"

#include <thread>

using namespace daemonharness;

static const char *const MBSMF = "/nmbsmf-mbssession/v1/mbs-sessions";

/* What the peers have been asked, for the reading of a failure. */
static void dumpPeers(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 600).c_str());
}

/* The identifier (the mbsServiceId of the TMGI) of the MBS Session of the Distribution Session \p key of the representation \p json, empty when it has none. */
static std::string tmgiOf(const std::string &json, const std::string &key)
{
    return stringMember(objectMember(objectMember(json, key), "mbsSessionId"), "mbsServiceId");
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-multiplex");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30, "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const std::string service = createBroadcastUserService(port);
        check(!service.empty(), "the MBS User Service is created");
        const std::string collection = "/nmbsf-mbs-ud-ingest/v1/sessions";
        const std::string multiplexed = "\"multiplexedServFlag\":true";

        /* The Distribution Sessions that are flagged as a multiplex and name no MBS Session Identifier: they get one MBS Session, which has one identifier. */
        size_t before = peers.requestsTo("POST", MBSMF).size();
        const Reply anonymous = request(port, "POST", collection, ingestBody(service, "\"M1\":" + packetSession("1 Mbps", multiplexed) + ",\"M2\":" + packetSession("1 Mbps", multiplexed)));
        check(anonymous.status == 201, "two Distribution Sessions that are flagged as a multiplex are created (got " + std::to_string(anonymous.status) + ")");
        check(waitFor([&] { return peers.requestsTo("POST", MBSMF).size() > before; }, 20), "the MB-SMF is asked to create an MBS Session");
        std::this_thread::sleep_for(std::chrono::seconds(2));
        check(peers.requestsTo("POST", MBSMF).size() == before + 1 && matches(peers.requestsTo("POST", MBSMF)[before].body, "\"tmgiAllocReq\"\\s*:\\s*true"),
              "d6e95aee63c9 the multiplex is one MBS Session at the MB-SMF, whose TMGI the MBSF has allocated, not one for each of its Distribution Sessions (" +
                  std::to_string(peers.requestsTo("POST", MBSMF).size() - before) + " creations)");
        check(!tmgiOf(anonymous.body, "M1").empty() && tmgiOf(anonymous.body, "M1") == tmgiOf(anonymous.body, "M2"),
              "d6e95aee63c9 all the Distribution Sessions of the multiplex are assigned the same MBS Session Identifier: the TMGI that was allocated (" + tmgiOf(anonymous.body, "M1") +
                  ", " + tmgiOf(anonymous.body, "M2") + ")");
        const Reply retrieved = request(port, "GET", pathOf(anonymous.header("location")));
        check(!tmgiOf(retrieved.body, "M1").empty() && tmgiOf(retrieved.body, "M1") == tmgiOf(retrieved.body, "M2") && tmgiOf(retrieved.body, "M1") == tmgiOf(anonymous.body, "M1"),
              "d6e95aee63c9 and the representation that is retrieved has it so as well");

        /* The multiplex that gives the MBS Session Identifier in each, and in one only. */
        before = peers.requestsTo("POST", MBSMF).size();
        const Reply same = request(port, "POST", collection,
            ingestBody(service, "\"M1\":" + packetSession("1 Mbps", multiplexed + "," + tmgiSessionId("000051")) + ",\"M2\":" + packetSession("1 Mbps", multiplexed + "," + tmgiSessionId("000051"))));
        check(same.status == 201 && tmgiOf(same.body, "M1") == "000051" && tmgiOf(same.body, "M2") == "000051",
              "d6e95aee63c9 the Distribution Sessions of a multiplex that name the same MBS Session Identifier are created with it (got " + std::to_string(same.status) + ")");
        check(waitFor([&] { return peers.requestsTo("POST", MBSMF).size() > before; }, 20), "the MB-SMF is asked to create the MBS Session of the identifier");
        std::this_thread::sleep_for(std::chrono::seconds(2));
        check(peers.requestsTo("POST", MBSMF).size() == before + 1 && matches(peers.requestsTo("POST", MBSMF)[before].body, "\"mbsServiceId\"\\s*:\\s*\"000051\""),
              "d6e95aee63c9 and the MB-SMF is asked for one MBS Session with that identifier");

        before = peers.requestsTo("POST", MBSMF).size();
        const Reply one_names = request(port, "POST", collection,
            ingestBody(service, "\"M1\":" + packetSession("1 Mbps", multiplexed + "," + tmgiSessionId("000054")) + ",\"M2\":" + packetSession("1 Mbps", multiplexed)));
        check(one_names.status == 201 && tmgiOf(one_names.body, "M1") == "000054", "a multiplex of which one member names an MBS Session Identifier and one names none is created (got " +
                  std::to_string(one_names.status) + ")");
        check(waitFor([&] { return peers.requestsTo("POST", MBSMF).size() > before; }, 20), "the MB-SMF is asked to create the MBS Session of the identifier that one member names");
        std::this_thread::sleep_for(std::chrono::seconds(2));
        check(peers.requestsTo("POST", MBSMF).size() == before + 1 && matches(peers.requestsTo("POST", MBSMF)[before].body, "\"mbsServiceId\"\\s*:\\s*\"000054\"") &&
                  !matches(peers.requestsTo("POST", MBSMF)[before].body, "\"tmgiAllocReq\""),
              "d6e95aee63c9 the member that names no identifier is of the one MBS Session that has the identifier of the other: there is no second MBS Session for it, and no TMGI is "
              "allocated for it (" + std::to_string(peers.requestsTo("POST", MBSMF).size() - before) + " creations)");
        std::printf("INFO: the member that names no identifier has in its representation: '%s' (the attribute may be present, it is not required to be)\n", tmgiOf(one_names.body, "M2").c_str());

        /* The multiplex whose members name different identifiers is refused, and the MB-SMF is not asked for any MBS Session. */
        before = peers.requestsTo("POST", MBSMF).size();
        const Reply different = request(port, "POST", collection,
            ingestBody(service, "\"M1\":" + packetSession("1 Mbps", multiplexed + "," + tmgiSessionId("000052")) + ",\"M2\":" + packetSession("1 Mbps", multiplexed + "," + tmgiSessionId("000053"))));
        check(different.status == 400, "d6e95aee63c9 the Distribution Sessions of a multiplex that name different MBS Session Identifiers are refused with 400 (got " + std::to_string(different.status) + ")");
        std::this_thread::sleep_for(std::chrono::seconds(1));
        check(peers.requestsTo("POST", MBSMF).size() == before, "d6e95aee63c9 and the MB-SMF is not asked to create an MBS Session for them");

        /* Distribution Sessions that are not flagged cannot share an identifier at all: the flag is what allows the identifier to be the same. */
        const Reply not_flagged = request(port, "POST", collection,
            ingestBody(service, "\"M1\":" + packetSession("1 Mbps", tmgiSessionId("000055")) + ",\"M2\":" + packetSession("1 Mbps", tmgiSessionId("000055"))));
        check(not_flagged.status == 400, "d6e95aee63c9 two Distribution Sessions that are not flagged as a multiplex cannot have the same identifier: the refusal (400) is of the same identifier "
              "without the flag (got " + std::to_string(not_flagged.status) + ")");
    }
    if (g_fail != 0) dumpPeers(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
