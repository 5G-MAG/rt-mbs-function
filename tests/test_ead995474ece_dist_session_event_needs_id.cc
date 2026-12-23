/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: a status subscription to a Distribution Session event names the Distribution Session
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

/* Case ead995474ece, the attribute mbsDistSessionId of a SubscribedEvent of an MBS User Data Ingest Session Status Subscription.
 *
 * TS 29.580 V19.6.0 table 6.2.6.2.8-1: “mbsDistSessionId | string | C | 0..1 | Represents the identifier for the MBS Distribution Session to which the subscribed MBS User Data Ingest Session Status event is related. This attribute shall be provided if the subscribed event is related to a particular MBS Distribution Session within the concerned Individual MBS User Data Ingest Session. |”
 *
 * TS 29.580 V19.6.0 table 6.2.6.3.4-1: “DIST_SESS_STARTING | Indicates that the MBS Distribution Session is starting. This is an "MBS Distribution Session" level event. |”
 *
 * TS 29.500 V19.7.1 clause 5.2.7.2: “MANDATORY_IE_MISSING | 400 Bad Request | A mandatory IE (within the JSON body or within the variable part of an "apiSpecificResourceUriPart" or within an HTTP header), or conditional IE but mandatory required, for an HTTP method is not included in the request.”
 *
 * The MBSF took a subscription to an event of a Distribution Session with no mbsDistSessionId, answered 201, and never reported the event, as it looks for the
 * events of the Distribution Sessions that the subscription names. statsubscevents::requireDistSessionIds() refuses it with MANDATORY_IE_MISSING, the cause
 * of a conditional attribute that is required and not there, at the creation, the replacement and the modification of a subscription alike. The events of
 * the table that are of the level of the Ingest Session, or are not said to be of a Distribution Session, need no identifier. */

#include <cstdio>
#include <optional>
#include <string>

#include "StatSubscEventRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserDataIngStatSubsc.h"
#include "openapi/model/MBSUserDataIngStatSubscPatch.h"
#include "openapi/model/ProblemCause.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using fiveg_mag_reftools::ProblemCause;
using reftools::mbsf::MBSUserDataIngStatSubsc;
using reftools::mbsf::MBSUserDataIngStatSubscPatch;
namespace statsubscevents = com::fiveg_mag::ref_tools::mbsf::statsubscevents;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string subscription(const std::string &events)
{
    return std::string("{\"mbsIngSessionId\": \"ing-1\", \"notifUri\": \"http://127.0.0.1:9/notify\", \"eventSubscs\": [") + events + "]}";
}

/* "" when the event subscriptions are accepted, else what was said of the refusal */
static std::string refusal(const std::string &events)
{
    CJson json(CJson::parse(subscription(events)));
    MBSUserDataIngStatSubsc model(json, true);
    try {
        statsubscevents::requireDistSessionIds(model.getEventSubscs());
    } catch (const ModelException &ex) {
        if (!ex.cause || *ex.cause != ProblemCause::MANDATORY_IE_MISSING) return std::string("refused with another cause: ") + ex.what();
        return ex.parameter;
    }
    return std::string();
}

int main()
{
    static const char *const distribution_session_events[] = {"DIST_SESS_STARTING", "DIST_SESS_STARTED", "DIST_SESS_TERMINATED", "DIST_SESS_SERV_MNGT_FAILURE",
                                                              "DIST_SESS_POL_CRTL_FAILURE", "DATA_INGEST_FAILURE", "DIST_SESS_ACTIVATED",
                                                              "DIST_SESS_EST_FAILURE"};
    for (const char *event : distribution_session_events) {
        const std::string without_id = std::string("{\"statusEvent\": \"") + event + "\"}";
        const std::string with_id = std::string("{\"statusEvent\": \"") + event + "\", \"mbsDistSessionId\": \"K1\"}";
        CHECK(refusal(without_id) == "eventSubscs[0].mbsDistSessionId", (std::string("ead995474ece ") + event + " without mbsDistSessionId is refused as a mandatory IE missing").c_str());
        CHECK(refusal(with_id).empty(), (std::string(event) + " with mbsDistSessionId is accepted").c_str());
    }

    static const char *const other_events[] = {"USER_DATA_ING_SESS_STARTING", "USER_DATA_ING_SESS_STARTED", "USER_DATA_ING_SESS_TERMINATED", "DELIVERY_STARTED",
                                               "SESSION_TERMINATED", "SESSION_STARTED", "SESSION_RELEASED", "USER_SER_AD"};
    for (const char *event : other_events) {
        CHECK(refusal(std::string("{\"statusEvent\": \"") + event + "\"}").empty(), (std::string(event) + " needs no mbsDistSessionId").c_str());
    }
    CHECK(refusal("{\"statusEvent\": \"USER_DATA_ING_SESS_STARTED\", \"mbsDistSessionId\": \"K1\"}").empty(),
          "an event that is not of a Distribution Session is accepted with an mbsDistSessionId too");

    /* the entry that is wrong is the one named, whatever comes before it */
    CHECK(refusal("{\"statusEvent\": \"USER_DATA_ING_SESS_STARTED\"}, {\"statusEvent\": \"DIST_SESS_STARTED\", \"mbsDistSessionId\": \"K1\"}, {\"statusEvent\": \"DATA_INGEST_FAILURE\"}")
              == "eventSubscs[2].mbsDistSessionId", "the entry without the identifier is the one named");

    /* a modification names the events it replaces; one that does not change them is not looked at */
    {
        CJson json(CJson::parse("{\"eventSubscs\": [{\"statusEvent\": \"DIST_SESS_TERMINATED\"}]}"));
        MBSUserDataIngStatSubscPatch patch(json, true);
        bool refused = false;
        try {
            if (patch.getEventSubscs().has_value()) statsubscevents::requireDistSessionIds(patch.getEventSubscs().value());
        } catch (const ModelException &ex) {
            refused = ex.cause && *ex.cause == ProblemCause::MANDATORY_IE_MISSING;
        }
        CHECK(refused, "a modification that subscribes to a Distribution Session event without mbsDistSessionId is refused");
    }
    {
        CJson json(CJson::parse("{\"notifUri\": \"http://127.0.0.1:9/other\"}"));
        MBSUserDataIngStatSubscPatch patch(json, true);
        CHECK(!patch.getEventSubscs().has_value(), "a modification of the notification URI alone carries no events to look at");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}
