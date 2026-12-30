/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the status subscription resources of the Nmbsf_MBSUserDataIngestSession API, with the notifications and the data types, at the daemon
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

/* The PATCH of a body that is not an MBSUserDataIngStatSubscPatch, which the MBSF answered 200 as a patch that changes nothing (check 9e36115452ef below), is a request whose IE does not comply with the schema:
 * TS 29.500 V19.7.1 clause 5.2.7.2: “If a received HTTP request contains IEs or query parameters not compliant with the schema defined in the corresponding OpenAPI specification, the NF should reject the request with the appropriate error code, e.g. "400 Bad Request (INVALID_MSG_FORMAT)", even when the failed IEs are defined as optional by the schema.”
 */

/* The MBSF as the receiver of the notification of the MBSTF:
 * Case 23a46b840767:
 * TS 29.581 V19.3.0 clause 5.2.2.8.1: “2a. On success, the MBSF shall return a "204 No Content" response.”
 */

/* The events that the MBSF itself originates reach the consumer directly:
 * Case 559c45c508c7:
 * TS 26.502 V19.6.0 clause 4.6.2: "- If the event originates in the MBSF itself, it is propagated directly to the MBS Application Provider (AF/AS) at reference point Nmb10 (or via the NEF at reference point Nmb5)."
 */

/* The status subscription resources of the Nmbsf_MBSUserDataIngestSession API (TS 29.580 clause 6.2.3), the notification (clause 6.2.5) and the data types
 * (clause 6.2.6), at the daemon: the real open5gs-mbsfd (its path is the first argument), with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the
 * MB-SMF and the MBSTF that the NRF names, and the receiver of the notifications. The Ingest Session has a schedule that starts a while after its creation, so that
 * the activation of its Distribution Session comes after the subscriptions, and it offers the MBSEventsExt feature, which that event needs.
 *
 * Cases 002a1f35e06e 40f8d6d39329 1d5f1dd53522 e146170e202e 4359f7310a50 ec95eae55c16 5e937931431b (create), 10d0bd92ed38 b76e54628d0b (the collection), d9c556d7216d
 * 9ca9e8ab8f80 80410bfbb7e2 (retrieve), a250d4022faa 0dca16c91ead 2fca55a9a9a7 41e4528eebbf eb3d8923b233 f5bca0509c52 (PUT), 9e36115452ef eae6a413f3fa 2bef8b481c21
 * f5f355169833 e58d7b9faeaf af19e4cf0816 10ccdcce2f24 828edd92d26c (PATCH), 5aafcb63c4c2 fd2304204fdf 4f5a5c5deeaf (DELETE), e9ba01c7b73f (the individual resource),
 * 13b713ff535e 6c9dec69b308 ee3e64ee895f 5fc755d37174 (mandatory attributes), 31dd56f82005 e441fd4fbdc4 5a606d2bf41e 9d733c214257 2f48b9aea7c5 8bbbc6097179 059d42fa66bc
 * e0199bf81390 a121ba2ecdab f977730b4e76 036974423ae2 eb9880f04d69 559c45c508c7 cbf685af7732 (the notification) and 23a46b840767 (the MBSF as the receiver of the
 * notification of the MBSTF).
 *
 * The specification allows 200 with the resource or 204 with no content for a successful PUT and PATCH: the MBSF answers 200, an implementation choice that the test
 * accepts as the specification has it (the check of the 200 body is separate).
 *
 * TS 29.580 V19.6.0 clause 5.3.2.6.2: “2. Upon success, the MBSF shall create a new "Individual MBS User Data Ingest Session Status Subscription" resource and respond to the NF service consumer with an HTTP "201 Created" status code including an HTTP Location header field containing the URI of the created resource, i.e. "{apiRoot}/nmbsf-mbs-ud-ingest/<apiVersion>/status-subscriptions/{subscriptionId}", and the response body containing a representation of the created "Individual MBS User Data Ingest Session Status Subscription" resource within the MBSUserDataIngStatSubsc data structure.”
 * TS 29.580 V19.6.0 Table 6.2.3.4.3.2-3: “MBSUserDataIngStatSubsc | M | 1 | 201 Created | Successful case. The MBS User Data Ingest Session Status Subscription is successfully created and a representation of the created "Individual MBS User Data Ingest Session Status Subscription" resource is returned. An HTTP "Location" header that contains the URI of the created "Individual MBS User Data Ingest Session Status Subscription" resource shall also be included.”
 * TS 29.580 V19.6.0 Table 6.2.3.4.3.2-4: "Location | string | M | 1 | Contains the URI of the newly created resource, according to the structure: {apiRoot}/nmbsf-mbs-ud-ingest/<apiVersion>/status-subscriptions/{subscriptionId}"
 * TS 29.580 V19.6.0 clause 6.2.3.4.3.2: "This method shall support the request data structures specified in table 6.2.3.4.3.2-2 and the response data structures and response codes specified in table 6.2.3.4.3.2-3."
 * TS 29.580 V19.6.0 clause 6.2.3.4.3.1: "The GET method allows an NF service consumer (e.g. AF, NEF) to retrieve all the active MBS User Data Ingest Session Status Subscriptions managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.1-3: “MBSUserDataIngStatSubsc | M | 1 | 200 OK | Successful case. The requested "Individual MBS User Data Ingest Session Status Subscription" resource is returned.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.2-2: “MBSUserDataIngStatSubsc | M | 1 | Contains the updated representation of the existing "Individual MBS User Data Ingest Session Status Subscription" resource that is to be updated.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.2-3: “MBSUserDataIngStatSubsc | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Data Ingest Session Status Subscription" resource is successfully updated and a representation of the updated resource is returned to the NF service consumer in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.2-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Data Ingest Session Status Subscription" resource is successfully updated and no content is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.3-2: “MBSUserDataIngStatSubscPatch | M | 1 | Contains the parameters to request the modification of an existing "Individual MBS User Data Ingest Session Status Subscription" resource.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.3-3: “MBSUserDataIngStatSubsc | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Data Ingest Session Status Subscription" resource is successfully modified and a representation of the updated resource is returned to the NF service consumer in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.3-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Data Ingest Session Status Subscription" resource is successfully modified and no content is returned in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.5.3.4-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Data Ingest Session Status Subscription" resource is successfully deleted.”
 * TS 29.580 V19.6.0 clause 5.3.2.7.2: “Only the list of subscribed events (i.e. the "eventSubscs" attribute) and/or the notification URI (i.e. the "notifUri" attribute) may be updated/modified by the NF service consumer.”
 * TS 29.580 V19.6.0 clause 5.3.2.8.2: “- respond to the NF service consumer with an HTTP "204 No Content" status code.”
 * TS 29.580 V19.6.0 Table 6.2.6.2.7-1: "mbsIngSessionId | string | M | 1 | Represents the identifier of the MBS User Data Ingest Session to which the subscription is related. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.7-1: "eventSubscs | array(SubscribedEvent) | M | 1..N | Represents the list of subscribed MBS User Data Ingest Session Status event(s). |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.7-1: "notifUri | Uri | M | 1 | Represents the notification URI to be used for MBS User Data Ingest Session Status event(s) reporting. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.8-1: "statusEvent | Event | M | 1 | Represents the subscribed MBS User Data Ingest Session Status event. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.9-1: "mbsIngSessionId | string | M | 1 | Represents the identifier for the MBS User Data Ingest Session to which the notification is related . |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.9-1: "eventNotifs | array(EventNotification) | M | 1..N | Represents the set of reported MBS User Data Ingest Session Status event(s) and the related information. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: "statusEvent | Event | M | 1. | Represents the reported MBS User Data Ingest Session Status event. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: "mbsDisSessionId | string | C | 0..1 | Represents the identifier for the MBS Distribution Session to which the reported event is related. This attribute shall be provided if the reported event relates to a particular MBS Distribution Session within the concerned MBS User Data Ingest Session instance. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: "timeStamp | DateTime | M | 1 | Represents the time at which the MBS User Data Ingest Session Status event is observed. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: “statusAddInfo | string | O | 0..1 | Represents additional information on the reported MBS User Data Ingest Session Status event within the "statusEvent" attribute. |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.16-1: "eventSubscs | array(SubscribedEvent) | O | 1..N | Represents the updated list of subscribed MBS User Data Ingest Session Status event(s). |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.16-1: "notifUri | Uri | O | 0..1 | Represents the updated notification URI to be used for MBS User Data Ingest Session Status event(s) reporting. |"
 * TS 29.580 V19.6.0 Table 6.2.5.2.3.1-1: "MBSUserDataIngStatNotif | M | 1 | Represents an MBS User Data Ingest Session Status Notification."
 * TS 29.580 V19.6.0 Table 6.2.5.2.3.1-2: "n/a | | | 204 No Content | The MBS User Data Ingest Session Status Notification is successfully received."
 * TS 29.580 V19.6.0 clause 5.3.2.9.2: “- the reported MBS User Data Ingest Session Status event(s), within the "eventNotifs" attribute.”
 * TS 29.580 V19.6.0 Table 6.2.5.1-1: "MBS User Data Ingest Session Status Notification | {notifUri} | POST | This operation enables the MBSF to notify the NF service consumer (e.g. AF, NEF) on status changes of an MBS User Data Ingest Session."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "Individual MBS User Data Ingest Session Status Subscription | /status-subscriptions/{subscriptionId} | PUT | Update an existing MBS User Data Ingest Session Status Subscription managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "Individual MBS User Data Ingest Session Status Subscription | /status-subscriptions/{subscriptionId} | PATCH | Modify an existing MBS User Data Ingest Session Status Subscription managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "Individual MBS User Data Ingest Session Status Subscription | /status-subscriptions/{subscriptionId} | DELETE | Delete an existing MBS User Data Ingest Session Status Subscription managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "Individual MBS User Data Ingest Session Status Subscription | /status-subscriptions/{subscriptionId} | GET | Retrieve an existing MBS User Data Ingest Session Status Subscription managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "MBS User Data Ingest Session Status Subscriptions | /status-subscriptions | POST | Request the creation of a new MBS User Data Ingest Session Status Subscription."
 * TS 29.580 V19.6.0 Table 6.2.3.1-1: "MBS User Data Ingest Session Status Subscriptions | /status-subscriptions | GET | Retrieve all the active MBS User Data Ingest Session Status Subscriptions managed by the MBSF."
 */

#include "MbsfPeers.hh"

#include <fstream>
#include <regex>
#include <thread>

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1200).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos || line.find("otif") != std::string::npos || line.find("ubsc") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

static const char *const MBSTF = "/nmbstf-distsession/v1/dist-sessions";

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

/* The notifications that the stand-in receiver got at exactly \p path whose eventNotifs have the event \p event. */
static std::vector<PeerRequest> notificationsOf(const MbsfPeers &peers, const std::string &path, const std::string &event)
{
    std::vector<PeerRequest> found;
    for (const auto &r : peers.requestsTo("POST", path)) if (matches(r.body, "\"statusEvent\"\\s*:\\s*\"" + event + "\"")) found.push_back(r);
    return found;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-statsub-res");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30,
        "  actPeriodGoToEstablishedState: 1000\n"
        "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n"
        "  userServiceAnnouncement:\n    mbr: 1 Mbps\n    ssmSourceAddress: 10.0.0.2\n    ssmDestinationAddress: 232.1.1.2\n    ssmPort: 4001\n    docRoot: " + g_dir + "/docroot\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const std::string service = createBroadcastUserService(port);
        check(!service.empty(), "the MBS User Service for the Ingest Session is created");
        const std::string api = "/nmbsf-mbs-ud-ingest/v1";
        const std::string collection = api + "/status-subscriptions";

        /* An Ingest Session whose active period starts a while after its creation, so that the activation of its Distribution Session comes after the subscriptions. */
        const std::string schedule = "\"actPeriods\":[{\"startTime\":\"" + timeIn(16) + "\",\"stopTime\":\"" + timeIn(600) + "\"}],\"suppFeat\":\"2\"";
        const Reply created = request(port, "POST", api + "/sessions", ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000001")), schedule));
        check(created.answered && created.status == 201, "the Ingest Session with a schedule is created (got " + std::to_string(created.status) + ")");
        const std::string ingest_id = createdId(created);
        const std::string ingest_path = pathOf(created.header("location"));
        const std::string dist_id = stringMember(request(port, "GET", ingest_path).body, "mbsDistSessionId");
        check(!dist_id.empty(), "the Ingest Session has the identifier of its Distribution Session (" + dist_id + ")");
        const std::string notify = peers.apiRoot() + "/notify/";

        const std::string activated = "{\"statusEvent\":\"DIST_SESS_ACTIVATED\",\"mbsDistSessionId\":\"" + dist_id + "\"}";
        const std::string terminated = "{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}";
        const std::string announced = "{\"statusEvent\":\"USER_SER_AD\"}";
        auto subscription = [&](const std::string &events, const std::string &uri) {
            return "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[" + events + "],\"notifUri\":\"" + uri + "\"}";
        };

        /* The resources and the methods of the API: the collection serves GET and POST, the individual subscription GET, PUT, PATCH and DELETE. */
        const Reply sub = request(port, "POST", collection, subscription(activated + "," + announced + "," + terminated, notify + "1"));
        std::printf("INFO: subscription: %ld %s %s\n", sub.status, sub.header("location").c_str(), sub.body.c_str());
        check(sub.answered && sub.status == 201,
              "002a1f35e06e 40f8d6d39329 e146170e202e 4359f7310a50 ec95eae55c16 the POST of an MBSUserDataIngStatSubsc to the collection creates a subscription and is answered 201 (got " + std::to_string(sub.status) + ")");
        const std::string sub_id = createdId(sub);
        const std::string sub_path = pathOf(sub.header("location"));
        check(!sub_id.empty() && sub.header("location").rfind("http://", 0) == 0 && sub_path == collection + "/" + sub_id,
              "1d5f1dd53522 002a1f35e06e 40f8d6d39329 5e937931431b the Location of the 201 is {apiRoot}/nmbsf-mbs-ud-ingest/v1/status-subscriptions/{subscriptionId} (got " + sub.header("location") + ")");
        check(sub.member("mbsIngSessionId", "\"" + ingest_id + "\"") && sub.member("notifUri", "\"" + notify + "1\"") && elementsOf(arrayMember(sub.body, "eventSubscs")).size() == 3 &&
                  matches(sub.header("content-type"), "^application/json"),
              "002a1f35e06e 40f8d6d39329 the body of the 201 is the created resource as an MBSUserDataIngStatSubsc, with its Ingest Session, its three events and its notification URI");

        /* The attributes that table 6.2.6.2.7-1 and table 6.2.6.2.8-1 make mandatory. */
        auto refused = [&](const std::string &what, const std::string &body, const std::string &ids) {
            const Reply r = request(port, "POST", collection, body);
            check(r.answered && r.status == 400, ids + " " + what + " is refused with 400 (got " + std::to_string(r.status) + ")");
        };
        refused("a subscription without mbsIngSessionId", "{\"eventSubscs\":[" + terminated + "],\"notifUri\":\"" + notify + "9\"}", "13b713ff535e");
        refused("a subscription without notifUri", "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[" + terminated + "]}", "6c9dec69b308");
        refused("a subscription without eventSubscs", "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"notifUri\":\"" + notify + "9\"}", "ee3e64ee895f");
        refused("a subscription with an empty eventSubscs (1..N)", subscription("", notify + "9"), "ee3e64ee895f");
        refused("a subscribed event without statusEvent", subscription("{\"mbsDistSessionId\":\"" + dist_id + "\"}", notify + "9"), "5fc755d37174");
        refused("a statusEvent that is not a string", subscription("{\"statusEvent\":5}", notify + "9"), "5fc755d37174");
        refused("a body that is not an MBSUserDataIngStatSubsc", "[]", "ec95eae55c16 4359f7310a50");
        check(request(port, "GET", collection).body.find(notify + "9") == std::string::npos, "13b713ff535e 6c9dec69b308 ee3e64ee895f 5fc755d37174 none of the refused subscriptions was created");

        /* The retrieval. */
        const Reply got = request(port, "GET", sub_path);
        check(got.answered && got.status == 200 && got.member("notifUri", "\"" + notify + "1\"") && got.member("mbsIngSessionId", "\"" + ingest_id + "\""),
              "d9c556d7216d 9ca9e8ab8f80 80410bfbb7e2 the GET of the subscription named by the subscriptionId answers 200 with it (got " + std::to_string(got.status) + ")");
        const Reply listed = request(port, "GET", collection);
        check(listed.answered && listed.status == 200 && listed.body.rfind("[", 0) == 0 && listed.body.find(notify + "1") != std::string::npos,
              "b76e54628d0b 10d0bd92ed38 the GET of the collection answers 200 with an array that has the active subscription (got " + std::to_string(listed.status) + ")");
        for (const char *method : {"GET", "PUT", "PATCH", "DELETE"}) {
            const Reply gone = request(port, method, collection + "/no-such-subscription", std::string(method) == "GET" || std::string(method) == "DELETE" ? std::string() : std::string("{}"),
                                       std::string(method) == "PATCH" ? "application/merge-patch+json" : "application/json");
            check(gone.answered && gone.status == 404, std::string("80410bfbb7e2 the ") + method + " of a subscriptionId that is not one of the MBSF is answered 404 (got " + std::to_string(gone.status) + ")");
        }
        const Reply no_delete = request(port, "DELETE", collection);
        check(no_delete.answered && no_delete.status == 405 && matches(no_delete.header("allow"), "GET") && matches(no_delete.header("allow"), "POST"),
              "10d0bd92ed38 e146170e202e b76e54628d0b the collection serves GET and POST and answers a method that it does not serve with 405 and the Allow header (got " + std::to_string(no_delete.status) +
                  " Allow: " + no_delete.header("allow") + ")");

        /* The update with PUT: an MBSUserDataIngStatSubsc in the request, the whole subscription replaced, 200 with the updated resource (or 204 with none). */
        const Reply third = request(port, "POST", collection, subscription(terminated, notify + "3"));
        check(third.status == 201, "a subscription to replace is created (got " + std::to_string(third.status) + ")");
        const std::string third_path = pathOf(third.header("location"));
        const Reply replaced = request(port, "PUT", third_path, subscription(activated + "," + terminated, notify + "3b"));
        check(replaced.answered && ((replaced.status == 200 && replaced.member("notifUri", "\"" + notify + "3b\"") && elementsOf(arrayMember(replaced.body, "eventSubscs")).size() == 2) ||
                                    (replaced.status == 204 && replaced.body.empty())),
              "a250d4022faa 0dca16c91ead 2fca55a9a9a7 41e4528eebbf eb3d8923b233 f5bca0509c52 the PUT of an MBSUserDataIngStatSubsc succeeds with 200 and the updated resource (or 204 and no content), got " +
                  std::to_string(replaced.status) + " (implementation choice: the specification allows either, the MBSF answers 200)");
        check(replaced.status == 200 && replaced.member("notifUri", "\"" + notify + "3b\""),
              "0dca16c91ead f5bca0509c52 the 200 of the PUT carries the updated MBSUserDataIngStatSubsc, with the notification URI and the two events that the PUT gave");
        const Reply after_put = request(port, "GET", third_path);
        check(after_put.member("notifUri", "\"" + notify + "3b\"") && elementsOf(arrayMember(after_put.body, "eventSubscs")).size() == 2,
              "41e4528eebbf a250d4022faa the subscription has the events and the notification URI that the PUT gave it");
        const Reply other_session = request(port, "PUT", third_path, "{\"mbsIngSessionId\":\"another\",\"eventSubscs\":[" + terminated + "],\"notifUri\":\"" + notify + "3b\"}");
        check(other_session.answered && other_session.status >= 400 && other_session.status < 500 && request(port, "GET", third_path).member("mbsIngSessionId", "\"" + ingest_id + "\""),
              "af19e4cf0816 the Ingest Session of a subscription cannot be modified, by a PUT that names another one (got " + std::to_string(other_session.status) + ")");
        const Reply put_without = request(port, "PUT", third_path, "{\"mbsIngSessionId\":\"" + ingest_id + "\",\"eventSubscs\":[" + terminated + "]}");
        check(put_without.answered && put_without.status == 400, "a250d4022faa 6c9dec69b308 a PUT of a body without the mandatory notifUri is refused with 400 (got " + std::to_string(put_without.status) + ")");

        /* The modification with PATCH: an MBSUserDataIngStatSubscPatch, merge patch, whose eventSubscs and notifUri are the only attributes that are modified. */
        const Reply second = request(port, "POST", collection, subscription(terminated, notify + "2"));
        check(second.status == 201, "a subscription to modify is created (got " + std::to_string(second.status) + ")");
        const std::string second_path = pathOf(second.header("location"));
        const Reply patched = request(port, "PATCH", second_path, "{\"notifUri\":\"" + notify + "2b\",\"eventSubscs\":[" + activated + "," + terminated + "]}", "application/merge-patch+json");
        check(patched.answered && ((patched.status == 200 && patched.member("notifUri", "\"" + notify + "2b\"")) || (patched.status == 204 && patched.body.empty())),
              "9e36115452ef eae6a413f3fa 2bef8b481c21 f5f355169833 e58d7b9faeaf eb3d8923b233 the PATCH of an MBSUserDataIngStatSubscPatch in application/merge-patch+json succeeds with 200 and the "
              "updated resource (or 204 and no content), got " + std::to_string(patched.status) + " (implementation choice: the MBSF answers 200)");
        check(patched.status == 200 && patched.member("notifUri", "\"" + notify + "2b\"") && elementsOf(arrayMember(patched.body, "eventSubscs")).size() == 2,
              "eae6a413f3fa the 200 of the PATCH carries the modified MBSUserDataIngStatSubsc, with the new notification URI and the new list of events");
        const Reply after_patch = request(port, "GET", second_path);
        check(after_patch.member("notifUri", "\"" + notify + "2b\"") && elementsOf(arrayMember(after_patch.body, "eventSubscs")).size() == 2 && after_patch.body.find("DIST_SESS_ACTIVATED") != std::string::npos,
              "10ccdcce2f24 828edd92d26c f5f355169833 the subscription has the list of events and the notification URI that the PATCH gave it");
        const Reply patch_session = request(port, "PATCH", second_path, "{\"mbsIngSessionId\":\"another\"}", "application/merge-patch+json");
        check(request(port, "GET", second_path).member("mbsIngSessionId", "\"" + ingest_id + "\"") && !(patch_session.status == 200 && patch_session.member("mbsIngSessionId", "\"another\"")),
              "af19e4cf0816 only the events and the notification URI are modified by a PATCH: the Ingest Session of the subscription is not changed by one that names another (got " +
                  std::to_string(patch_session.status) + ")");
        const Reply patch_array = request(port, "PATCH", second_path, "[]", "application/merge-patch+json");
        check(patch_array.answered && patch_array.status >= 400 && patch_array.status < 500, "9e36115452ef a body that is not an MBSUserDataIngStatSubscPatch is refused (got " + std::to_string(patch_array.status) + ")");

        /* The deletion: 204, the resource is gone, and the events are no longer registered, so that no notification goes to it. */
        const Reply doomed = request(port, "POST", collection, subscription(activated, notify + "4"));
        check(doomed.status == 201, "a subscription to delete is created (got " + std::to_string(doomed.status) + ")");
        const std::string doomed_path = pathOf(doomed.header("location"));
        const Reply deleted = request(port, "DELETE", doomed_path);
        check(deleted.answered && deleted.status == 204 && deleted.body.empty(),
              "5aafcb63c4c2 fd2304204fdf 4f5a5c5deeaf the DELETE of the subscription is answered 204 with no content (got " + std::to_string(deleted.status) + ")");
        check(request(port, "GET", doomed_path).status == 404 && request(port, "GET", collection).body.find(notify + "4") == std::string::npos,
              "5aafcb63c4c2 fd2304204fdf the deleted subscription is not served any more and is not in the collection");

        /* e9ba01c7b73f: the individual subscription is served with the four methods that the table names, and the answer to OPTIONS lists them. */
        const Reply options = request(port, "OPTIONS", sub_path);
        check(options.answered && options.status == 204 && matches(options.header("allow"), "GET") && matches(options.header("allow"), "PUT") && matches(options.header("allow"), "PATCH") &&
                  matches(options.header("allow"), "DELETE"),
              "e9ba01c7b73f the Individual MBS User Data Ingest Session Status Subscription resource lists GET, PUT, PATCH and DELETE (got " + std::to_string(options.status) + " Allow: " + options.header("allow") + ")");

        /* The notifications. The activation comes at the start of the active period. */
        check(waitFor([&] { return !notificationsOf(peers, "/notify/1", "DIST_SESS_ACTIVATED").empty(); }, 60), "31dd56f82005 e441fd4fbdc4 the MBSF notifies the receiver of the subscription of the event, at its notifUri");
        const auto notes = notificationsOf(peers, "/notify/1", "DIST_SESS_ACTIVATED");
        if (!notes.empty()) {
            std::printf("INFO: notification: %s %s\n", notes[0].header("content-type").c_str(), notes[0].body.c_str());
            check(matches(notes[0].header("content-type"), "^application/json"), "31dd56f82005 5a606d2bf41e the notification is a POST of JSON");
            const std::string &body = notes[0].body;
            check(matches(body, "\"mbsIngSessionId\"\\s*:\\s*\"" + ingest_id + "\""), "2f48b9aea7c5 9d733c214257 the notification names the Ingest Session that it is related to");
            const std::vector<std::string> events = elementsOf(arrayMember(body, "eventNotifs"));
            check(!events.empty(), "8bbbc6097179 9d733c214257 the notification has eventNotifs, with at least one reported event");
            std::string activation;
            for (const std::string &e : events) if (matches(e, "\"statusEvent\"\\s*:\\s*\"DIST_SESS_ACTIVATED\"")) activation = e;
            check(!activation.empty(), "059d42fa66bc every reported event has its statusEvent, here DIST_SESS_ACTIVATED");
            bool every_status_event = !events.empty(), every_time_stamp = !events.empty();
            for (const std::string &e : events) {
                every_status_event = every_status_event && matches(e, "\"statusEvent\"\\s*:\\s*\"[A-Z_]+\"");
                every_time_stamp = every_time_stamp && matches(e, "\"timeStamp\"\\s*:\\s*\"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}(\\.[0-9]+)?(Z|[+-][0-9]{2}:[0-9]{2})\"");
            }
            check(every_status_event, "059d42fa66bc every EventNotification has a statusEvent of the Event enumeration");
            check(every_time_stamp, "e0199bf81390 every EventNotification has a timeStamp, a date and time");
            check(matches(activation, "\"mbsDisSessionId\"\\s*:\\s*\"" + dist_id + "\""),
                  "a121ba2ecdab the event that relates to a particular MBS Distribution Session within the Ingest Session says which one, with mbsDisSessionId");
        }
        /* The receiver answers 204 (the stand-in does), which is a delivery: the notification is not sent again. */
        std::this_thread::sleep_for(std::chrono::seconds(6));
        check(notificationsOf(peers, "/notify/1", "DIST_SESS_ACTIVATED").size() == 1,
              "036974423ae2 5a606d2bf41e a receiver that answers 204 No Content has the notification once (got " + std::to_string(notificationsOf(peers, "/notify/1", "DIST_SESS_ACTIVATED").size()) + ")");
        check(waitFor([&] { return !notificationsOf(peers, "/notify/2b", "DIST_SESS_ACTIVATED").empty(); }, 20) && notificationsOf(peers, "/notify/2", "DIST_SESS_ACTIVATED").empty(),
              "10ccdcce2f24 828edd92d26c eb9880f04d69 the events and the notification URI that a PATCH gave are the ones that count: the activation goes to the new URI, and not to the old one");
        check(waitFor([&] { return !notificationsOf(peers, "/notify/3b", "DIST_SESS_ACTIVATED").empty(); }, 20) && notificationsOf(peers, "/notify/3", "DIST_SESS_ACTIVATED").empty(),
              "41e4528eebbf eb9880f04d69 the events and the notification URI that a PUT gave are the ones that count");
        check(notificationsOf(peers, "/notify/4", "DIST_SESS_ACTIVATED").empty(), "5aafcb63c4c2 fd2304204fdf the events of a subscription that was deleted are no longer reported");

        /* The event of the announcement and its additional information. */
        const auto ads = notificationsOf(peers, "/notify/1", "USER_SER_AD");
        check(!ads.empty() && matches(ads[0].body, "\"statusAddInfo\"\\s*:\\s*\"http[^\"]*\""),
              "f977730b4e76 cbf685af7732 the USER_SER_AD event carries statusAddInfo, the additional information of the event: the URL of the announcement (got " + std::to_string(ads.size()) + " notifications)");

        /* What the MBSTF tells the MBSF about a Distribution Session of the Ingest Session \p ingest: the report of an event, sent to the notification URI that the MBSF gave when it created the
         * Distribution Session. The answer is that of the MBSF as the receiver. */
        auto reportFromMbstf = [&](const std::string &ingest, const std::string &event) {
            std::string notify_uri, correlation;
            for (const auto &r : peers.requestsTo("POST", MBSTF)) {
                const std::string session = objectMember(r.body, "distSession");
                if (stringMember(session, "notifyCorrelationId").rfind(ingest, 0) == 0) { notify_uri = stringMember(session, "notifyUri"); correlation = stringMember(session, "notifyCorrelationId"); break; }
            }
            const size_t scheme = notify_uri.find("://");
            const size_t slash = scheme == std::string::npos ? std::string::npos : notify_uri.find('/', scheme + 3);
            const size_t colon = slash == std::string::npos ? std::string::npos : notify_uri.rfind(':', slash);
            Reply answer;
            if (colon != std::string::npos && colon > scheme + 3) {
                const unsigned notify_port = static_cast<unsigned>(std::stoul(notify_uri.substr(colon + 1, slash - colon - 1)));
                const std::string body = "{\"reportList\":{\"eventReportList\":[{\"eventType\":\"" + event + "\",\"timeStamp\":\"" + timeIn(0) + "\"}],\"notifyCorrelationId\":\"" + correlation + "\"}}";
                answer = request(notify_port, "POST", notify_uri.substr(slash), body);
            }
            return answer;
        };

        /* 23a46b840767: the MBSF as the receiver of the notification of the MBSTF answers 204 No Content on success. */
        const Reply answer = reportFromMbstf(ingest_id, "SESSION_ACTIVATED");
        check(answer.answered && answer.status == 204 && answer.body.empty(),
              "23a46b840767 the MBSF, the NF service consumer of the notification of the MBSTF, returns 204 No Content on success (got " + std::to_string(answer.status) + ")");

        /* 559c45c508c7: an event that originates in the MBSF itself is reported directly. The MBSF derives the start and the termination of the Ingest Session from what the MBSTF reports
         * of its Distribution Sessions, and the receiver of the subscription is told by the MBSF, not by the MBSTF. A second Ingest Session, whose active period is far away, has the subscription. */
        const std::string far_schedule = "\"actPeriods\":[{\"startTime\":\"" + timeIn(1200) + "\",\"stopTime\":\"" + timeIn(1800) + "\"}],\"suppFeat\":\"2\"";
        const Reply created_two = request(port, "POST", api + "/sessions", ingestBody(service, "\"K2\":" + packetSession("1 Mbps", tmgiSessionId("000002")), far_schedule));
        check(created_two.answered && created_two.status == 201, "the second Ingest Session is created (got " + std::to_string(created_two.status) + ")");
        const std::string ingest_two = createdId(created_two);
        const Reply sub_two = request(port, "POST", collection,
            "{\"mbsIngSessionId\":\"" + ingest_two + "\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_STARTED\"},{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + notify + "5\"}");
        check(sub_two.status == 201, "the subscription to the events of the second Ingest Session is created (got " + std::to_string(sub_two.status) + ")");
        check(waitFor([&] { for (const auto &r : peers.requestsTo("POST", MBSTF)) if (stringMember(objectMember(r.body, "distSession"), "notifyCorrelationId").rfind(ingest_two, 0) == 0) return true; return false; }, 30),
              "the Distribution Session of the second Ingest Session is created at the MBSTF");
        check(notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_STARTED").empty(), "559c45c508c7 no event is reported before the MBSTF has reported one");
        check(reportFromMbstf(ingest_two, "DATA_INGEST_SESSION_ESTABLISHED").status == 204, "the report of the establishment of the Distribution Session is received");
        check(waitFor([&] { return !notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_STARTED").empty(); }, 30),
              "559c45c508c7 an event that originates in the MBSF itself, the start of the Ingest Session, is propagated directly to the receiver of the subscription");
        check(reportFromMbstf(ingest_two, "SESSION_DEACTIVATED").status == 204, "the report of the deactivation of the Distribution Session is received");
        check(reportFromMbstf(ingest_two, "DATA_INGEST_SESSION_TERMINATED").status == 204, "the report of the termination of the Distribution Session is received");
        check(waitFor([&] { return !notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_TERMINATED").empty(); }, 30),
              "559c45c508c7 an event that originates in the MBSF itself, the termination of the Ingest Session, is propagated directly to the receiver of the subscription");
        check(notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_STARTED").size() == 1 && notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_TERMINATED").size() == 1,
              "559c45c508c7 each of the two events is reported once, as the report of the MBSTF that is processed again changes nothing");
        for (const auto &r : notificationsOf(peers, "/notify/5", "USER_DATA_ING_SESS_TERMINATED")) {
            check(matches(r.body, "\"mbsIngSessionId\"\\s*:\\s*\"" + ingest_two + "\""), "2f48b9aea7c5 559c45c508c7 the notification of the termination names the second Ingest Session");
        }
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
