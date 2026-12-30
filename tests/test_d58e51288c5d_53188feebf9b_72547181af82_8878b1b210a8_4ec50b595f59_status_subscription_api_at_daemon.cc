/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Nmbsf_MBSUserDataIngestSession status subscriptions API, test of the daemon with an NRF, an MB-SMF and an MBSTF that it can reach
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

/* A status subscription is for an Ingest Session that exists, and an Ingest Session exists only when the MB-SMF and the MBSTF have created what it asks of them,
 * so the test starts the real open5gs-mbsfd (its path is the first argument) with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that
 * the NRF names, and also the receiver of the notifications of the MBSF. The Ingest Session has a schedule that starts a few seconds after its creation, so that the
 * events of its activation come after the subscriptions, and it offers the MBSEventsExt feature, which the event of the activation of a Distribution Session needs.
 *
 * Cases d58e51288c5d, 46327ff9f68e, 95c43cb347b6 (Nmbsf_MBSUserDataIngestSession_StatusSubscribe), 53188feebf9b, 21971a009ed4 and 9a01c753c05b (Retrieve of the
 * subscription), 72547181af82, 8878b1b210a8, 35e3d6ed64f9, 9b80ce166958, adf9d8797d73 and 6e77fd046034 (StatusSubscribeMod), 4ec50b595f59, 416c77701bc4 and
 * b4efa0615579 (StatusUnsubscribe), e3367f879a49 and c05eff55d70e (StatusNotify).
 *
 * Cases a0cb22615514 (the answer to a PUT or PATCH that succeeded, which is the 200 with the updated representation or the 204) and f0f094211d78 (the POST of
 * the MBSUserDataIngStatNotif to the notification URI).
 *
 * TS 29.580 V19.6.0 clause 5.3.2.6.2: “2. Upon success, the MBSF shall create a new "Individual MBS User Data Ingest Session Status Subscription" resource and respond to the NF service consumer with an HTTP "201 Created" status code including an HTTP Location header field containing the URI of the created resource, i.e. "{apiRoot}/nmbsf-mbs-ud-ingest/<apiVersion>/status-subscriptions/{subscriptionId}", and the response body containing a representation of the created "Individual MBS User Data Ingest Session Status Subscription" resource within the MBSUserDataIngStatSubsc data structure.”
 * TS 29.580 V19.6.0 clause 5.3.2.7.2: “Only the list of subscribed events (i.e. the "eventSubscs" attribute) and/or the notification URI (i.e. the "notifUri" attribute) may be updated/modified by the NF service consumer.”
 * TS 29.580 V19.6.0 clause 5.3.2.7.2: “2. Upon success, the MBSF shall update/modify the corresponding "Individual MBS User Data Ingest Session Status Subscription" resource and respond to the NF service consumer with either:”
 * TS 29.580 V19.6.0 clause 5.3.2.8.2: “- respond to the NF service consumer with an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 clause 5.3.2.9.2: “1. In order to notify the NF service consumer on the occurrence of previously subscribed MBS User Data Ingest Session Status event(s), the MBSF shall send an HTTP POST request targeting the URI "{notifUri}", with the "notifUri" variable set to the notification URI received during the creation of the corresponding MBS User Data Ingest Session Status Subscription as specified in clause 5.3.2.6.2, and the request body including the MBSUserDataIngStatNotif data structure that shall include:”
 * TS 29.580 V19.6.0 clause 5.3.2.9.2: “- the reported MBS User Data Ingest Session Status event(s), within the "eventNotifs" attribute.”
 * TS 29.580 V19.6.0 clause 5.3.2.9.2: “2. Upon success, the NF Service Consumer shall respond to the MBSF with an HTTP "204 No Content" status code.”
 */

#include "MbsfPeers.hh"

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1200).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos || line.find("otif") != std::string::npos || line.find("ubsc") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-statsub");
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
        check(!service.empty(), "the MBS User Service for the Ingest Session is created");
        const std::string collection = "/nmbsf-mbs-ud-ingest/v1/status-subscriptions";

        /* An Ingest Session whose active period starts in a few seconds. */
        const std::string schedule = "\"actPeriods\":[{\"startTime\":\"" + timeIn(8) + "\",\"stopTime\":\"" + timeIn(600) + "\"}],\"suppFeat\":\"2\"";
        const Reply created = request(port, "POST", "/nmbsf-mbs-ud-ingest/v1/sessions", ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000001")), schedule));
        std::printf("INFO: Ingest Session: %ld %s\n", created.status, created.body.c_str());
        check(created.answered && created.status == 201, "the Ingest Session with a schedule is created (got " + std::to_string(created.status) + ")");
        const std::string ingest_id = createdId(created);
        const std::string ingest_path = pathOf(created.header("location"));
        const std::string dist_id = stringMember(request(port, "GET", ingest_path).body, "mbsDistSessionId");
        check(!dist_id.empty(), "the Ingest Session has the identifier of its Distribution Session (" + dist_id + ")");

        const std::string events = "[{\"statusEvent\":\"DIST_SESS_ACTIVATED\",\"mbsDistSessionId\":\"" + dist_id + "\"},{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}]";
        const std::string subscription = "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":" + events + ",\"notifUri\":\"" + peers.apiRoot() + "/notify/1\"}";
        const Reply sub = request(port, "POST", collection, subscription);
        std::printf("INFO: subscription: %ld %s %s\n", sub.status, sub.header("location").c_str(), sub.body.c_str());
        check(sub.answered && sub.status == 201, "d58e51288c5d 46327ff9f68e the POST of a status subscription is answered 201 (got " + std::to_string(sub.status) + ")");
        const std::string sub_id = createdId(sub);
        const std::string sub_path = pathOf(sub.header("location"));
        check(sub.header("location").rfind("http://", 0) == 0 && sub_path == collection + "/" + sub_id && !sub_id.empty(),
              "46327ff9f68e the Location of the 201 is the URI of the new subscription (got " + sub.header("location") + ")");
        check(sub.member("mbsIngSessionId", "\"" + ingest_id + "\"") && sub.body.find("USER_DATA_ING_SESS_TERMINATED") != std::string::npos && sub.body.find("DIST_SESS_ACTIVATED") != std::string::npos,
              "46327ff9f68e 95c43cb347b6 the body of the 201 is the subscription, with all the events that it subscribes to");
        const Reply moved = request(port, "POST", collection, "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":" + events + ",\"notifUri\":\"" + peers.apiRoot() + "/notify/moved\"}");
        check(moved.answered && moved.status == 201, "a second subscription for a receiver that has moved is created (got " + std::to_string(moved.status) + ")");

        /* The retrieval, in the collection and on its own. */
        const Reply got = request(port, "GET", sub_path);
        check(got.answered && got.status == 200 && got.member("notifUri", "\"" + peers.apiRoot() + "/notify/1\""),
              "53188feebf9b 21971a009ed4 9a01c753c05b the GET of the subscription answers 200 with the subscription that the identifier in the path names (got " + std::to_string(got.status) + ")");
        const Reply listed = request(port, "GET", collection);
        check(listed.answered && listed.status == 200 && listed.body.rfind("[", 0) == 0 && listed.body.find("/notify/1") != std::string::npos,
              "the GET of the collection answers an array with the subscription (got " + std::to_string(listed.status) + ")");
        check(request(port, "GET", collection + "/no-such-subscription").status == 404, "9a01c753c05b the GET of a subscription that does not exist is answered 404");

        /* The activation comes at the start of the active period: both receivers are notified, the one that has moved through the end point that it names. */
        check(waitFor([&peers] { return !peers.requests("POST", "/notify/1").empty(); }, 40), "e3367f879a49 f0f094211d78 the MBSF notifies the receiver of the subscription of the event");
        const auto notes = peers.requests("POST", "/notify/1");
        if (!notes.empty()) {
            std::printf("INFO: notification: %s %s\n", notes[0].header("content-type").c_str(), notes[0].body.c_str());
            check(notes[0].header("content-type").rfind("application/json", 0) == 0, "e3367f879a49 f0f094211d78 the notification is JSON");
            check(matches(notes[0].body, "\"mbsIngSessionId\"\\s*:\\s*\"" + ingest_id + "\"") && matches(notes[0].body, "\"eventNotifs\"\\s*:\\s*\\[") &&
                  matches(notes[0].body, "\"statusEvent\"\\s*:\\s*\"DIST_SESS_ACTIVATED\"") && matches(notes[0].body, "\"timeStamp\""),
                  "e3367f879a49 f0f094211d78 the notification names the Ingest Session and reports the event with its time stamp");
        }
        check(waitFor([&peers] { return !peers.requests("POST", "/notify/alternative").empty(); }, 20),
              "c05eff55d70e the MBSF sends the notification to the end point that the receiver names in the Location of its 307");

        /* The modification of the subscription. */
        const Reply patched = request(port, "PATCH", sub_path, "{\"notifUri\":\"" + peers.apiRoot() + "/notify/2\"}", "application/merge-patch+json");
        check(patched.answered && (patched.status == 200 || patched.status == 204), "8878b1b210a8 35e3d6ed64f9 6e77fd046034 a0cb22615514 the PATCH of the subscription succeeds with 200 or 204 (got " + std::to_string(patched.status) + ")");
        if (patched.status == 200) check(patched.member("notifUri", "\"" + peers.apiRoot() + "/notify/2\""), "a0cb22615514 the 200 of the PATCH has the updated subscription");
        check(request(port, "GET", sub_path).member("notifUri", "\"" + peers.apiRoot() + "/notify/2\""), "8878b1b210a8 35e3d6ed64f9 a0cb22615514 the subscription has the notification URI that the PATCH gave it");
        const Reply replaced = request(port, "PUT", sub_path, "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + peers.apiRoot() + "/notify/3\"}");
        check(replaced.answered && (replaced.status == 200 || replaced.status == 204), "72547181af82 9b80ce166958 6e77fd046034 a0cb22615514 the PUT of the subscription succeeds with 200 or 204 (got " + std::to_string(replaced.status) + ")");
        if (replaced.status == 200) check(replaced.member("notifUri", "\"" + peers.apiRoot() + "/notify/3\""), "adf9d8797d73 a0cb22615514 the 200 of the PUT has the updated subscription");
        const Reply after_put = request(port, "GET", sub_path);
        check(after_put.member("notifUri", "\"" + peers.apiRoot() + "/notify/3\"") && after_put.body.find("DIST_SESS_ACTIVATED") == std::string::npos,
              "72547181af82 9b80ce166958 a0cb22615514 the subscription has the events and the notification URI that the PUT gave it");
        const Reply other_session = request(port, "PUT", sub_path, "{\"mbsIngSessionId\":\"another\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + peers.apiRoot() + "/notify/3\"}");
        check(other_session.answered && other_session.status >= 400 && other_session.status < 500,
              "72547181af82 the Ingest Session of a subscription is not changed by a PUT (got " + std::to_string(other_session.status) + ")");

        /* The deletion. */
        const Reply deleted = request(port, "DELETE", sub_path);
        check(deleted.answered && deleted.status == 204, "4ec50b595f59 416c77701bc4 b4efa0615579 the DELETE of the subscription is answered 204 (got " + std::to_string(deleted.status) + ")");
        check(request(port, "GET", sub_path).status == 404, "4ec50b595f59 b4efa0615579 the subscription is gone after the DELETE");
        check(request(port, "DELETE", sub_path).status == 404, "4ec50b595f59 the DELETE of a subscription that does not exist is answered 404");

        /* A subscription that the MBSF refuses. */
        const Reply no_session = request(port, "POST", collection, "{\"mbsIngSessionId\":\"no-such-session\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + peers.apiRoot() + "/notify/1\"}");
        check(no_session.answered && no_session.status >= 400 && no_session.status < 500, "d58e51288c5d a subscription for an Ingest Session that does not exist is refused (got " + std::to_string(no_session.status) + ")");
        const Reply no_dist_id = request(port, "POST", collection, "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[{\"statusEvent\":\"DIST_SESS_ACTIVATED\"}],\"notifUri\":\"" + peers.apiRoot() + "/notify/1\"}");
        check(no_dist_id.answered && no_dist_id.status == 400, "95c43cb347b6 an event of a Distribution Session without the identifier of the Distribution Session is refused with 400 (got " + std::to_string(no_dist_id.status) + ")");

        /* What the MBSF reports when the Ingest Session is deleted (read only for now). */
        const Reply last = request(port, "POST", collection, "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + peers.apiRoot() + "/notify/4\"}");
        std::printf("INFO: last subscription: %ld\n", last.status);
        const Reply gone = request(port, "DELETE", ingest_path);
        std::printf("INFO: ingest DELETE: %ld\n", gone.status);
        std::this_thread::sleep_for(std::chrono::seconds(5));
        for (const auto &r : peers.server.seen()) if (r.method == "POST" && r.path.rfind("/notify/", 0) == 0) std::printf("INFO: notified %s %s\n", r.path.c_str(), r.body.c_str());
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
