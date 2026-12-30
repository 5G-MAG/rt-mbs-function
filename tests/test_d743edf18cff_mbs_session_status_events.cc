/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the events that the MB-SMF gives rise to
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
 * Case c40a1c73e8a0:
 * TS 26.502 V19.6.0 clause 4.6.2: "- If the event originates in the MB-SMF at reference point Nmb1 or in the PCF at reference point Nmb12, it is propagated to the MBS Application Provider (AF/AS) at reference point Nmb10 (or via the NEF at reference point Nmb5). The MBSF conditions the event payload for external usage."
 * Case cd3f2e11e776:
 * TS 26.502 V19.6.0 clause 4.6.2: "During the lifecycle of a MBS User Service Session, a number of notification messages may be sent by different Network Functions. The MBSF may modify event information when passing on notifications from other Network Functions to the MBS Application Provider (AF/AS) at reference point Nmb10 or (via the NEF) at reference point Nmb5."
 */

/* Case d743edf18cff, the events of TS 29.580 table 6.2.6.3.4-1 that the MBSF never raised.
 *
 * TS 26.502 V19.6.0 Table 4.6.2-1: “The MBS Session is started.”
 *
 * TS 26.502 V19.6.0 Table 4.6.2-1: “The MBS Session is released.”
 *
 * TS 26.502 V19.6.0 Table 4.6.2-1: “The MBS System has started to deliver User Data for a Broadcast MBS Session.”
 *
 * These are Session started, Session released and, for a Broadcast MBS Session, User Data delivery started, which the MB-SMF at Nmb1 stimulates. The
 * MB-SMF's notifications were only logged. The MBSF now subscribes, with the Create of a Broadcast MBS Session, to the delivery status of the session,
 * and raises SESSION_STARTED and DELIVERY_STARTED when the MB-SMF reports it started and SESSION_RELEASED when it reports it terminated
 * (MbsSessionStatusRules.hh). A Multicast MBS Session has no such status and is not subscribed.
 *
 * TS 26.502 V19.6.0 Table 4.6.2-1: “The MBS Distribution Session could not be started, for example because the necessary resources could not be allocated by the MBS System.”
 *
 * A refusal of the MB-SMF to create the MBS Session is that failure, Distribution Session service management failure, which Nmb1 stimulates. The MBSF
 * raised it for no refusal of the MB-SMF; it is DIST_SESS_SERV_MNGT_FAILURE, with the cause of the MB-SMF in its additional information.
 *
 * What is left. Distribution Session policy control failure is stimulated by Nmb12, the reference point to the PCF, for which the MBSF has no procedure or client:
 * TS 26.502 gives none, so DIST_SESS_POL_CRTL_FAILURE is not raised. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <cstdio>
#include <optional>
#include <vector>

#include "mb-smf-service-consumer.h"
#include "priv_mbs-session.h"
#include "priv_mbs-status-subscription.h"

#include "MBSMFMBSSession.hh"
#include "MbsSessionStatusRules.hh"
#include "Open5GSEvent.hh"

namespace mss = com::fiveg_mag::ref_tools::mbsf::mbssessionstatus;
using com::fiveg_mag::ref_tools::mbsf::SubscribedEvents;
using com::fiveg_mag::ref_tools::mbsf::MBSMFMBSSession;
using com::fiveg_mag::ref_tools::mbsf::UserDataIngSession;

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these five stand in for UserDataIngSession.cc here. */
MBSF_NAMESPACE_START
bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *, const UserDataIngDistSessId &) { return true; }
void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
MBSF_NAMESPACE_STOP

/* What the handler of the delivery status was told. */
static std::vector<std::pair<MBSF_NAMESPACE::UserDataIngSession::UserDataIngDistSessId, bool>> g_told;
static void handler(const MBSF_NAMESPACE::UserDataIngSession::UserDataIngDistSessId &ids, bool started)
{
    g_told.emplace_back(ids, started);
}

static bool has(const std::vector<std::pair<SubscribedEvents::EventTypeBitMask, std::string>> &events, SubscribedEvents::EventTypeBitMask event)
{
    for (const auto &entry : events) if (entry.first == event) return true;
    return false;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");
    ogs_log_install_domain(&__mbsf_log_domain, "MBSF", ogs_core()->log.level);

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* The events of a delivery status. */
    {
        const auto started = mss::eventsForDeliveryStatus(true);
        CHECK(has(started, SubscribedEvents::SESSION_STARTED), "c40a1c73e8a0 d743edf18cff a delivery status of started raises SESSION_STARTED");
        CHECK(has(started, SubscribedEvents::DELIVERY_STARTED), "d743edf18cff and DELIVERY_STARTED");
        CHECK(!has(started, SubscribedEvents::SESSION_RELEASED), "d743edf18cff and not SESSION_RELEASED");
        const auto terminated = mss::eventsForDeliveryStatus(false);
        CHECK(terminated.size() == 1 && has(terminated, SubscribedEvents::SESSION_RELEASED), "c40a1c73e8a0 cd3f2e11e776 d743edf18cff a delivery status of terminated raises SESSION_RELEASED only");
        CHECK(!started.empty() && !started[0].second.empty(), "d743edf18cff each event carries additional information");
    }
    CHECK(mss::serviceManagementFailureInfo(std::nullopt) == "The MB-SMF refused the MBS Session", "d743edf18cff the failure of an MB-SMF that gave no cause says what happened");
    CHECK(mss::serviceManagementFailureInfo(fiveg_mag_reftools::ProblemCause::INSUFFICIENT_RESOURCES).find("INSUFFICIENT_RESOURCES") != std::string::npos,
          "d743edf18cff and the failure of one that gave a cause names it");

    /* The subscription made with the Create. */
    MBSMFMBSSession::setDeliveryStatusHandler(&handler);
    auto subscriptions = [](MBSMFMBSSession &session) {
        _priv_mbs_session_t *priv = _priv_mbs_session_from_public(session.mbsmfMBSSession());
        return ogs_list_count(&priv->new_subscriptions);
    };
    {
        auto *session = new MBSMFMBSSession(mb_smf_sc_mbs_session_new());
        session->setServiceType(MBS_SERVICE_TYPE_MULTICAST);
        session->subscribeToDeliveryStatus();
        CHECK(subscriptions(*session) == 0, "d743edf18cff a Multicast MBS Session is not subscribed to a delivery status");
    }
    {
        auto *session = new MBSMFMBSSession(mb_smf_sc_mbs_session_new());
        session->setServiceType(MBS_SERVICE_TYPE_BROADCAST);
        session->setCallback(MBSMFMBSSession::UserDataIngDistSessId("ingest-1", "dist-1"));
        session->subscribeToDeliveryStatus();
        CHECK(subscriptions(*session) == 1, "d743edf18cff a Broadcast MBS Session is subscribed to its delivery status with the Create");
        session->subscribeToDeliveryStatus();
        CHECK(subscriptions(*session) == 1, "d743edf18cff once");
        _priv_mbs_session_t *priv = _priv_mbs_session_from_public(session->mbsmfMBSSession());
        _priv_mbs_status_subscription_t *subscription = reinterpret_cast<_priv_mbs_status_subscription_t*>(ogs_list_first(&priv->new_subscriptions));
        CHECK(subscription && subscription->flags == MBS_SESSION_EVENT_BROADCAST_DELIVERY_STATUS, "d743edf18cff and to that status only");

        /* A report of the MB-SMF reaches the handler with the Distribution Session it is for, though the library's result is gone by then. */
        auto report = [&](mb_smf_sc_mbs_status_notification_broadcast_delivery_status_e status) {
            if (!subscription) return false;
            mb_smf_sc_mbs_status_notification_result_t result{};
            result.event_type = MBS_SESSION_EVENT_BROADCAST_DELIVERY_STATUS;
            result.broadcast_delivery_status = status;
            result.event_time = time(nullptr);
            subscription->callback(&result, subscription->callback_data);
            ogs_event_t *event = nullptr;
            if (ogs_queue_trypop(ogs_app()->queue, reinterpret_cast<void**>(&event)) != OGS_OK || !event) return false;
            MBSF_NAMESPACE::Open5GSEvent wrapped(event);
            return MBSMFMBSSession::processEvent(wrapped);
        };
        g_told.clear();
        CHECK(report(BROADCAST_DELIVERY_STARTED), "d743edf18cff the event loop takes a delivery status that the MB-SMF reported as started");
        CHECK(g_told.size() == 1 && g_told[0].first == MBSMFMBSSession::UserDataIngDistSessId("ingest-1", "dist-1") && g_told[0].second,
              "d743edf18cff and the Distribution Session is told it started");
        CHECK(report(BROADCAST_DELIVERY_TERMINATED), "d743edf18cff and one reported as terminated");
        CHECK(g_told.size() == 2 && !g_told[1].second, "d743edf18cff and told it terminated");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
