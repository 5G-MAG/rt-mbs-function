/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Session Identifier of an EventNotification, unit test
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* Cases whose rows these tests prove as well:
 * Case cd3f2e11e776:
 * TS 26.502 V19.6.0 clause 4.6.2: "During the lifecycle of a MBS User Service Session, a number of notification messages may be sent by different Network Functions. The MBSF may modify event information when passing on notifications from other Network Functions to the MBS Application Provider (AF/AS) at reference point Nmb10 or (via the NEF) at reference point Nmb5."
 */

/* Covers eventnotification::make(), which builds the EventNotification of a status event of an MBS User Data Ingest Session. The MBSF named the
 * Distribution Session an event relates to (mbsDisSessionId) and never gave the identifier of its MBS Session (mbsSessionId), which the type allows when the
 * Distribution Session is named. The handler needs a live Open5GS and is not run by the test: what the notification carries is a function of the values
 * of the event, and make() is that function.
 *
 * Case 14c5e7a794a0 (ProjectTrackers card 680), the notifications of the Nmbsf_MBSUserDataIngestSession API.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: “mbsSessionId | MbsSessionId | O | 0..1 | Represents the identifier of the MBS Session to which the MBS Distribution Session is related. This attribute may be provided only if the "mbsDisSessionId" attribute is also provided.”
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.10-1: “mbsDisSessionId | string | C | 0..1 | Represents the identifier for the MBS Distribution Session to which the reported event is related. This attribute shall be provided if the reported event relates to a particular MBS Distribution Session within the concerned MBS User Data Ingest Session instance.”
 */

#include "EventNotificationRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/Event.h"
#include "openapi/model/MbsSessionId.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

static std::shared_ptr<reftools::mbsf::MbsSessionId> tmgi()
{
    CJson json(CJson::parse("{\"tmgi\":{\"mbsServiceId\":\"000001\",\"plmnId\":{\"mcc\":\"262\",\"mnc\":\"01\"}}}"));
    return std::make_shared<reftools::mbsf::MbsSessionId>(json, true);
}

static CJson notification(const std::optional<std::string> &dist_session_id, const std::shared_ptr<reftools::mbsf::MbsSessionId> &mbs_session_id)
{
    std::shared_ptr<reftools::mbsf::Event> event(new reftools::mbsf::Event());
    *event = reftools::mbsf::Event::VAL_DIST_SESS_STARTED;
    return eventnotification::make(event, "2026-12-23T10:00:00Z", dist_session_id, std::nullopt, mbs_session_id)->toJSON(true);
}

int main()
{
    {
        CJson json(notification(std::string("AP_MBS_SESSION_1"), tmgi()));
        CJson id(json.getObjectItemCaseSensitive("mbsSessionId"));
        check(!id.isNull() && id.isObject(), "cd3f2e11e776 14c5e7a794a0 an event of a Distribution Session carries the MBS Session Identifier of that Distribution Session");
        CJson tmgi_json(id.getObjectItemCaseSensitive("tmgi"));
        check(!tmgi_json.isNull() && std::string(tmgi_json.getObjectItemCaseSensitive("mbsServiceId")) == "000001",
              "14c5e7a794a0 the MBS Session Identifier is the TMGI of the Distribution Session");
        check(std::string(json.getObjectItemCaseSensitive("mbsDisSessionId")) == "AP_MBS_SESSION_1",
              "14c5e7a794a0 the Distribution Session is named beside it");
    }
    {
        CJson json(notification(std::nullopt, tmgi()));
        check(json.getObjectItemCaseSensitive("mbsSessionId").isNull(),
              "14c5e7a794a0 an event of the Ingest Session as a whole names no MBS Session, as the attribute may be given only with mbsDisSessionId");
    }
    {
        CJson json(notification(std::string("AP_MBS_SESSION_1"), nullptr));
        check(json.getObjectItemCaseSensitive("mbsSessionId").isNull(),
              "14c5e7a794a0 a Distribution Session that has no MBS Session Identifier yet leaves the attribute out");
        check(std::string(json.getObjectItemCaseSensitive("mbsDisSessionId")) == "AP_MBS_SESSION_1",
              "14c5e7a794a0 and is still named");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
