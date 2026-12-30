/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Nmbsf_MBSUserDataIngestSession sessions API, test of the daemon with an NRF, an MB-SMF and an MBSTF that it can reach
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
 * Case 16437b656bd8:
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: “redMbsServAreaInfo | map(ReducedMbsServArea) | O | 1..N | Contains the MBS Distribution Session(s) for which the provided MBS Service Area was only partially accepted by the MB-SMF and the corresponding retained (reduced) MBS Service Area. The key of the map shall be a string set to the same value received from the NF service consumer within "mbsDisSessInfos" attribute to enable the identification of the concerned MBS Distribution session. This attribute may be present only in a response to an MBS User Data Ingest Session update/modification request. | MBSErrorHandling”
 *
 * Case aa4d2ae0a780:
 * TS 29.581 V19.3.0 clause 5.2.2.2.1: "1. The NF Service Consumer shall send a POST request (CreateReqData) targeting the MBS Distribution Sessions collection resource of the MBSTF. The content of the POST request shall contain the following information:"
 */

/* An MBS User Data Ingest Session is answered only when the MB-SMF has created its MBS Session and the MBSTF its Distribution Session, so the test starts the
 * real open5gs-mbsfd (its path is the first argument) with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that the NRF names, and
 * sends the requests of the sessions API to the daemon. What the daemon asks of the MB-SMF and the MBSTF is what the peers have received.
 *
 * Cases c4336c0414ba, 8519e3665a9f, bcad433f933d, 17735b7d392c, 1ecc5ba2b7ec, 20c5aca51edc, bd4edc194930 and 95ef2f70866d (Nmbsf_MBSUserDataIngestSession_Create),
 * 490e9740fe43, a013cb11d45a, 9649514165de, d093cf3bc58b, d060e61d6c6f, 2c55e214660c, 69cf719fea01 and d03412f2cbae (Retrieve and the resource URIs),
 * ca511c88cbc7, c95a42bc5a4b, c677404ea2cc, 9a66ea80e14c and 80a1534602d9 (Update), 24b0793cfd09, 237cff84025f and 320f2629883e (Delete), 290b184514cd (failure),
 * 21641459eaec, ba178b3d6e20, f8f6b027613d, 342d208588ed, 6b47fcd527b8, e9347d4c6a28, 7014ad42c5c9, de10b15ca328, 2b47e7856fc1, 060fd7a630bc and f45f51635a37
 * (what the MBSF asks of the MB-SMF and the MBSTF).
 *
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: “1. In order to create a new MBS User Data Ingest Session, including a set of subordinate MBS Distribution Session(s), the NF service consumer (e.g. AF, NEF) shall send an HTTP POST request message targeting the "MBS User Data Ingest Sessions" collection resource, with the request body containing the MBSUserDataIngSession data structure that shall include:”
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: “- if no MBS session identifier is provided, i.e. the "mbsSessionId" attribute is not present, the MBSF shall later request TMGI allocation as part of the creation of the corresponding MBS session at the MB-SMF; and”
 * TS 29.580 V19.6.0 clause 5.3.2.3.2: “2. Upon success, the MBSF shall respond with an HTTP "200 OK" status code with the response body containing a representation of the requested "Individual MBS User Data Ingest Session" resource within the MBSUserDataIngSession data structure.”
 * TS 29.580 V19.6.0 clause 5.3.2.5.2: “- respond with an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: "On failure, the MBSF shall take proper error handling actions, as specified in clause 6.2.7, and respond to the NF service consumer with an appropriate error status code."
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “- the MBS Frequency Selection Area (FSA) Identifier, for a broadcast service type, within the "mbsFSAId" attribute; and”
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “The other attributes, except for the "mbsSessionId", the "mbsDistSessionId" and the "locationDependent" attributes, which shall never be updated after being provisioned, all the other attributes within each map entry of the "mbsDisSessInfos" attribute encoded using the MBSDistributionSessionInfo data structure (for an HTTP PUT request) or the MBSUserDataIngSessionPatchEnh data structure (for an HTTP PATCH request) may be updated only if the corresponding MBS Distribution Session is in the "INACTIVE" state.”
 * TS 26.502 V19.6.0 clause 5.5.1: "At the next start time indicated in the MBS User Data Ingest Session schedule of active periods, or immediately if no schedule is provisioned, the MBSF activates all MBS Distribution Sessions comprising that MBS User Data Ingest Session, as shown in figures 5.5-1 and 5.5-2 below."
 * TS 26.502 V19.6.0 clause 5.5.4: "At the next end time indicated in the MBS User Data Ingest Session schedule of active periods, the MBSF deactivates all MBS Distribution Sessions comprising that MBS User Data Ingest Session. This call flow is shown in figure 5.5-3 below:"
 * TS 29.580 V19.6.0 clause 5.3.2.2.2: “NOTE: If the active period(s) of the MBS User Data Ingest Session is/are provided using the "actPeriods" attribute, then at the end of the last time period provided within the "actPeriods" attribute, the MBS User Data Ingest Session is automatically released and deleted by the MBSF.”
 */

#include "MbsfPeers.hh"

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1200).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-ingest");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30);
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const std::string service = createBroadcastUserService(port);
        check(!service.empty(), "the MBS User Service for the Ingest Sessions is created");
        const std::string collection = "/nmbsf-mbs-ud-ingest/v1/sessions";

        /* The first Ingest Session: one Distribution Session with its MBS Session Identifier given, and the attributes that go to the MB-SMF. */
        const std::string info = packetSession("1 Mbps", tmgiSessionId("000001") + ",\"associatedSessionId\":\"assoc-1\",\"mbsFSAId\":\"A1B2C3\","
            "\"mbsServInfo\":{\"mbsMediaComps\":{\"1\":{\"mbsMedCompNum\":1,\"mbsQoSReq\":{\"5qi\":9,\"maxBitRate\":\"2 Mbps\"}}}}");
        const std::string body = ingestBody(service, "\"K1\":" + info);
        const Reply created = request(port, "POST", collection, body);
        std::printf("INFO: created: %ld %s %s\n", created.status, created.header("location").c_str(), created.body.c_str());
        check(created.answered && created.status == 201, "c4336c0414ba the POST of an Ingest Session is answered 201 (got " + std::to_string(created.status) + ")");
        const std::string id = createdId(created);
        const std::string path = pathOf(created.header("location"));
        check(created.header("location").rfind("http://", 0) == 0 && path == collection + "/" + id && !id.empty(),
              "c4336c0414ba 8519e3665a9f the Location is the URI of the new resource, the collection and the identifier (got " + created.header("location") + ")");
        check(created.member("mbsUserServId", "\"" + service + "\""), "bcad433f933d the representation of the created Ingest Session has the identifier of the MBS User Service");
        check(created.body.find("\"K1\"") != std::string::npos && created.body.find("mbsDistSessionId") != std::string::npos,
              "bcad433f933d the representation of the created Ingest Session has the Distribution Session K1 with the identifier that the MBSF gave it");
        check(!id.empty() && id != service, "17735b7d392c the MBSF assigns an identifier to the Ingest Session (" + id + ")");

        const auto mbsmf = peers.requestsTo("POST", "/nmbsmf-mbssession/v1/mbs-sessions");
        const auto mbstf = peers.requestsTo("POST", "/nmbstf-distsession/v1/dist-sessions");
        check(mbsmf.size() == 1, "the MBSF asks the MB-SMF once for the MBS Session (asked " + std::to_string(mbsmf.size()) + " times)");
        check(mbstf.size() == 1, "aa4d2ae0a780 the MBSF asks the MBSTF once for the Distribution Session (asked " + std::to_string(mbstf.size()) + " times)");
        const std::string smf_body = mbsmf.empty() ? std::string() : mbsmf[0].body;
        const std::string tf_body = mbstf.empty() ? std::string() : mbstf[0].body;
        std::printf("INFO: MB-SMF request: %s\nINFO: MBSTF request: %s\n", smf_body.c_str(), tf_body.c_str());
        check(!mbstf.empty() && mbstf[0].method == "POST" && mbstf[0].path == "/nmbstf-distsession/v1/dist-sessions" && mbstf[0].header("content-type").rfind("application/json", 0) == 0 &&
              matches(tf_body, "\"distSession\"\\s*:\\s*\\{") && matches(tf_body, "\"distSessionId\"\\s*:\\s*\"[^\"]+\""),
              "aa4d2ae0a780 the request to the MBSTF is a POST of the CreateReqData to the collection of the Distribution Sessions, with the Distribution Session and its identifier");
        check(matches(tf_body, "\"distSessionSubscription\"") && matches(tf_body, "\"notifyUri\"\\s*:\\s*\"http://") && matches(tf_body, "\"notifyCorrelationId\""),
              "de10b15ca328 the MBSF subscribes to the events of the Distribution Session at the MBSTF, with the notification URI and a correlation identifier");
        check(matches(smf_body, "\"associatedSessionId\"\\s*:\\s*\"assoc-1\""), "ba178b3d6e20 f8f6b027613d the Associated Session ID of the AF is in the creation of the broadcast MBS Session at the MB-SMF");
        check(matches(smf_body, "\"mbsFsaIdList\"\\s*:\\s*\\[\\s*\"A1B2C3\"\\s*\\]"), "342d208588ed 6b47fcd527b8 the MBS FSA ID of the AF is in the creation of the broadcast MBS Session at the MB-SMF");
        check(matches(smf_body, "\"5qi\"\\s*:\\s*9"), "e9347d4c6a28 the QoS requirement of the media component is in the creation of the MBS Session at the MB-SMF");
        check(!matches(smf_body, "\"tmgiAllocReq\"\\s*:\\s*true"), "21641459eaec no TMGI allocation is asked when the Distribution Session has its MBS Session Identifier");
        check(matches(smf_body, "\"serviceType\"\\s*:\\s*\"BROADCAST\""), "the MBS Session of a broadcast MBS User Service is created as broadcast");
        check(peers.requests("POST", "/nmbsmf-tmgi/v1/tmgi").empty(), "21641459eaec no TMGI is allocated at the MB-SMF when the Distribution Session has its MBS Session Identifier");

        /* The Ingest Session is retrieved, as a resource and in the collection. */
        const Reply got = request(port, "GET", path);
        check(got.answered && got.status == 200, "490e9740fe43 a013cb11d45a the GET of the Ingest Session is answered 200 (got " + std::to_string(got.status) + ")");
        check(got.member("mbsUserServId", "\"" + service + "\"") && got.body.find("\"K1\"") != std::string::npos,
              "9649514165de d093cf3bc58b the GET answers the MBSUserDataIngSession of the Ingest Session, with its Distribution Session");
        check(got.header("content-type").rfind("application/json", 0) == 0, "9649514165de the representation is JSON (got " + got.header("content-type") + ")");
        const Reply listed = request(port, "GET", collection);
        check(listed.answered && listed.status == 200 && listed.body.rfind("[", 0) == 0 && listed.body.find(service) != std::string::npos,
              "2c55e214660c the GET of the collection answers an array with the Ingest Session (got " + std::to_string(listed.status) + " " + listed.body.substr(0, 60) + ")");
        const Reply unknown = request(port, "GET", collection + "/no-such-session");
        check(unknown.answered && unknown.status == 404 && unknown.header("content-type").rfind("application/problem+json", 0) == 0,
              "290b184514cd 69cf719fea01 a request for an Ingest Session that does not exist is answered 404 with a ProblemDetails (got " + std::to_string(unknown.status) + ")");
        const Reply options = request(port, "OPTIONS", path);
        check(options.answered && matches(options.header("allow"), "GET") && matches(options.header("allow"), "PUT") && matches(options.header("allow"), "PATCH") &&
              matches(options.header("allow"), "DELETE"), "d060e61d6c6f 95ef2f70866d the Individual Ingest Session has GET, PUT, PATCH and DELETE (Allow: " + options.header("allow") + ")");

        /* The first activation: no schedule, so the Distribution Session is activated at once, by a state change at the MBSTF and at the MB-SMF. */
        check(waitFor([&peers] { return !peers.requests("PATCH", "/nmbstf-distsession/v1/dist-sessions/").empty(); }, 20),
              "060fd7a630bc the MBSF asks the MBSTF to change the state of the Distribution Session when no schedule is provisioned");
        const auto patches = peers.requests("PATCH", "/nmbstf-distsession/v1/dist-sessions/");
        if (!patches.empty()) {
            std::printf("INFO: MBSTF PATCH: %s %s\n", patches[0].header("content-type").c_str(), patches[0].body.c_str());
            check(patches[0].header("content-type").rfind("application/json-patch+json", 0) == 0, "7014ad42c5c9 the PATCH of the Distribution Session is a JSON patch");
            check(matches(patches[0].body, "^\\s*\\[") && matches(patches[0].body, "\"op\"\\s*:\\s*\"replace\"") && matches(patches[0].body, "ACTIVE"),
                  "060fd7a630bc 7014ad42c5c9 the PatchData replaces the state of the Distribution Session with ACTIVE");
        }

        /* The update of the Ingest Session: while the Distribution Session is ACTIVE, the attributes that may be updated at any time are updated, and the others are not. */
        const std::string qos = "\"mbsServInfo\":{\"mbsMediaComps\":{\"1\":{\"mbsMedCompNum\":1,\"mbsQoSReq\":{\"5qi\":9,\"maxBitRate\":\"4 Mbps\"}}}}";
        const std::string put_body = ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000001") + ",\"associatedSessionId\":\"assoc-1\",\"mbsFSAId\":\"D4E5F6\"," + qos));
        const Reply put = request(port, "PUT", path, put_body);
        std::printf("INFO: PUT: %ld %s\n", put.status, put.body.c_str());
        check(put.answered && (put.status == 200 || put.status == 204), "ca511c88cbc7 c677404ea2cc 80a1534602d9 the PUT of the Ingest Session succeeds with 200 or 204 (got " + std::to_string(put.status) + ")");
        const Reply after_put = request(port, "GET", path);
        check(after_put.member("mbsFSAId", "\"D4E5F6\"") && after_put.body.find("4 Mbps") != std::string::npos,
              "ca511c88cbc7 80a1534602d9 the Ingest Session has the MBS FSA ID and the QoS requirement that the PUT gave it");
        const auto smf_patches = peers.requestsTo("PATCH", "/nmbsmf-mbssession/v1/mbs-sessions/mbs1");
        bool fsa_sent = false;
        for (const auto &patch_request : smf_patches) fsa_sent = fsa_sent || (matches(patch_request.body, "mbsFsaIdList") && matches(patch_request.body, "D4E5F6"));
        check(fsa_sent, "80a1534602d9 the MBSF gives the update of the MBS FSA ID to the MB-SMF");
        const Reply refused = request(port, "PUT", path, ingestBody(service, "\"K1\":" + packetSession("2 Mbps", tmgiSessionId("000001") + ",\"associatedSessionId\":\"assoc-1\",\"mbsFSAId\":\"D4E5F6\"," + qos)));
        check(refused.answered && refused.status == 403 && refused.member("cause", "\"MODIFICATION_NOT_ALLOWED\""),
              "80a1534602d9 the maximum content bit rate of an ACTIVE Distribution Session is not updated: 403 MODIFICATION_NOT_ALLOWED (got " + std::to_string(refused.status) + ")");
        const Reply patch = request(port, "PATCH", path, "{\"mbsDisSessInfos\":{\"K1\":{\"distrMethod\":\"PACKET\",\"maxContBitRate\":\"1 Mbps\",\"mbsFSAId\":\"0A0B0C\"}}}", "application/merge-patch+json");
        std::printf("INFO: PATCH: %ld %s\n", patch.status, patch.body.c_str());
        check(patch.answered && (patch.status == 200 || patch.status == 204), "c95a42bc5a4b 9a66ea80e14c 80a1534602d9 the PATCH of the Ingest Session succeeds with 200 or 204 (got " + std::to_string(patch.status) + ")");
        const Reply after_patch = request(port, "GET", path);
        check(after_patch.member("mbsFSAId", "\"0A0B0C\""), "c95a42bc5a4b 9a66ea80e14c the Ingest Session has the MBS FSA ID that the PATCH gave it");

        /* The deletion: the MBSTF is asked to delete the Distribution Session before the MB-SMF is asked to release the MBS Session. */
        const Reply deleted = request(port, "DELETE", path);
        check(deleted.answered && deleted.status == 204, "24b0793cfd09 237cff84025f 320f2629883e the DELETE of the Ingest Session is answered 204 (got " + std::to_string(deleted.status) + ")");
        check(request(port, "GET", path).status == 404, "320f2629883e the Ingest Session is gone after the DELETE");
        const auto all = peers.server.seen();
        long stop = -1, release = -1;
        for (std::size_t i = 0; i < all.size(); i++) {
            if (all[i].method == "DELETE" && all[i].path.rfind("/nmbstf-distsession/v1/dist-sessions/", 0) == 0 && all[i].path.find("/subscriptions/") == std::string::npos && stop < 0) stop = static_cast<long>(i);
            if (all[i].method == "DELETE" && all[i].path.rfind("/nmbsmf-mbssession/v1/mbs-sessions/", 0) == 0 && release < 0) release = static_cast<long>(i);
        }
        check(stop >= 0 && release >= 0 && stop < release, "2b47e7856fc1 the MBSF stops the Distribution Session at the MBSTF before it releases the MBS Session at the MB-SMF");

        /* An Ingest Session with a schedule: the Distribution Session is activated at the start of the active period and deactivated at its end, where the Ingest Session
         * is released and deleted. */
        const Reply scheduled = request(port, "POST", collection, ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000009")),
                                        "\"actPeriods\":[{\"startTime\":\"" + timeIn(6) + "\",\"stopTime\":\"" + timeIn(14) + "\"}]"));
        check(scheduled.answered && scheduled.status == 201, "060fd7a630bc the Ingest Session with an active period is created (got " + std::to_string(scheduled.status) + ")");
        const std::string scheduled_dist = stringMember(scheduled.body, "mbsDistSessionId");
        const std::string scheduled_path = pathOf(scheduled.header("location"));
        const std::string dist_path = "/nmbstf-distsession/v1/dist-sessions/" + scheduled_dist;
        auto states = [&peers, &dist_path](const std::string &state) {
            int count = 0;
            for (const auto &patch_request : peers.requestsTo("PATCH", dist_path)) if (matches(patch_request.body, "\"value\"\\s*:\\s*\"" + state + "\"")) count++;
            return count;
        };
        std::this_thread::sleep_for(std::chrono::seconds(2));
        check(!scheduled_dist.empty() && states("ACTIVE") == 0, "060fd7a630bc the Distribution Session is not activated before the start of the active period");
        check(waitFor([&states] { return states("ACTIVE") > 0; }, 30), "060fd7a630bc the MBSF activates the Distribution Session at the start of the active period");
        check(waitFor([&states] { return states("INACTIVE") > 0; }, 30), "f45f51635a37 the MBSF deactivates the Distribution Session at the end of the active period");
        check(waitFor([&peers, &dist_path] { return !peers.requestsTo("DELETE", dist_path).empty(); }, 30),
              "f45f51635a37 the Distribution Session is deleted at the MBSTF at the end of the last active period");
        check(waitFor([port, &scheduled_path] { return request(port, "GET", scheduled_path).status == 404; }, 30),
              "f45f51635a37 the Ingest Session is released and deleted by the MBSF at the end of the last active period");

        /* An Ingest Session with no MBS Session Identifier: the MB-SMF is asked to allocate a TMGI. */
        const Reply allocated = request(port, "POST", collection, ingestBody(service, "\"K1\":" + packetSession("1 Mbps")));
        std::printf("INFO: without id: %ld %s\n", allocated.status, allocated.body.c_str());
        check(allocated.answered && allocated.status == 201, "21641459eaec the POST of an Ingest Session with no MBS Session Identifier is answered 201 (got " + std::to_string(allocated.status) + ")");
        const auto asked = peers.requestsTo("POST", "/nmbsmf-mbssession/v1/mbs-sessions");
        check(asked.size() == 3 && matches(asked.back().body, "\"tmgiAllocReq\"\\s*:\\s*true"),
              "21641459eaec the MBSF asks the MB-SMF for a TMGI in the creation of the MBS Session when the Distribution Session has no MBS Session Identifier");

        /* The failure of the MB-SMF is the failure of the creation. */
        peers.mbsSessionStatus = 500;
        const Reply failed = request(port, "POST", collection, ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000003"))));
        std::printf("INFO: failed: %ld %s\n", failed.status, failed.body.c_str());
        check(failed.answered && failed.status >= 400 && failed.header("content-type").rfind("application/problem+json", 0) == 0,
              "290b184514cd the creation is answered with an error status and a ProblemDetails when the MB-SMF does not create the MBS Session (got " + std::to_string(failed.status) + ")");
        peers.mbsSessionStatus = 201;
        const Reply bad = request(port, "POST", collection, "{\"mbsUserServId\":");
        check(bad.answered && bad.status == 400 && bad.header("content-type").rfind("application/problem+json", 0) == 0,
              "290b184514cd a body that is not JSON is answered 400 with a ProblemDetails (got " + std::to_string(bad.status) + ")");
        const Reply no_service = request(port, "POST", collection, ingestBody("no-such-service", "\"K1\":" + packetSession("1 Mbps")));
        check(no_service.answered && no_service.status >= 400 && no_service.status < 500, "290b184514cd an Ingest Session of an MBS User Service that does not exist is refused (got " + std::to_string(no_service.status) + ")");
        /* The MB-SMF keeps only part of the service area. The response to the creation does not say so; the response to an update that adds a Distribution Session
         * does, under the key that the consumer used for the Distribution Session. */
        const std::string area = "\"tgtServAreas\":{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"000001\"},{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"000002\"}]}";
        peers.mbsSessionExtra = "\"redMbsServArea\":{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"000001\"}]}";
        const std::string alpha = "\"Alpha\":" + packetSession("1 Mbps", tmgiSessionId("000007") + "," + area + ",\"mbsFSAId\":\"112233\"");
        const Reply reduced = request(port, "POST", collection, ingestBody(service, alpha, "\"suppFeat\":\"4\""));
        std::printf("INFO: reduced: %ld\n", reduced.status);
        check(reduced.answered && reduced.status == 201 && reduced.body.find("redMbsServAreaInfo") == std::string::npos,
              "42545ff592fd the response to the creation of an Ingest Session has no reduced service area, even where the MB-SMF reduced it (got " + std::to_string(reduced.status) + ")");
        const std::string reduced_path = pathOf(reduced.header("location"));
        const std::string beta = "\"Beta\":" + packetSession("1 Mbps", tmgiSessionId("000008") + "," + area + ",\"mbsFSAId\":\"112233\"");
        const Reply reduced_update = request(port, "PUT", reduced_path, ingestBody(service, alpha + "," + beta, "\"suppFeat\":\"4\""));
        std::printf("INFO: reduced update: %ld %s\n", reduced_update.status, reduced_update.body.c_str());
        const std::string reduced_info = objectMember(reduced_update.body, "redMbsServAreaInfo");
        check(reduced_update.answered && reduced_update.status == 200 && reduced_info.find("\"Alpha\"") != std::string::npos && reduced_info.find("\"Beta\"") != std::string::npos,
              "16437b656bd8 42545ff592fd the response to the update is the reduced service area under the key of each Distribution Session that the consumer gave, Alpha and Beta (got " +
              std::to_string(reduced_update.status) + " " + reduced_info.substr(0, 80) + ")");
        peers.mbsSessionExtra.clear();
        check(request(port, "DELETE", reduced_path).status == 204, "the Ingest Session with the reduced service area is deleted");

        const Reply not_allowed = request(port, "POST", collection + "/" + id, body);
        check(not_allowed.answered && not_allowed.status == 405, "bd4edc194930 the POST of the Individual Ingest Session is not allowed (got " + std::to_string(not_allowed.status) + ")");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
