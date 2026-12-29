/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Nmb2 Build class
 ******************************************************************************
 * Copyright: (C)2025-2026 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
 *            David Waring <david.waring2@bbc.co.uk>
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

// Open5GS includes
#include "ogs-app.h"
#include "ogs-sbi.h"

// standard template library includes
#include <chrono>
#include <memory>
#include <optional>
#include <list>
#include <stdexcept>
#include <stdio.h>
#include <string>
#include <stdlib.h>
#include <cstdint>
#include <arpa/inet.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <iostream>
#include <random>
#include <uuid/uuid.h>
#include <vector>

// App header includes
#include "common.hh"
#include "App.hh"
#include "Context.hh"
#include "hash.hh"
#include "MBSFNetworkFunction.hh"
#include "ProvisionedBitRateRules.hh"
#include "MBSMFMBSSession.hh"
#include "BindingIndicationRules.hh"
#include "MbStfIngestAddrRules.hh"
#include "UpTrafficFlowInfoRules.hh"
#include "NfServer.hh"
#include "ObjManifest.hh"
#include "Open5GSEvent.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIObject.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIClient.hh"
#include "Open5GSSBIStream.hh"
#include "Open5GSTimer.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSNetworkFunction.hh"
#include "UserService.hh"
#include "MbstfStatusSubscriptionRules.hh"
#include "InBandMetadataRules.hh"
#include "openapi/model/CreateReqData.h"
#include "openapi/model/DistSession.h"
#include "openapi/model/DistSessionState.h"
#include "openapi/model/DistSessionSubscription.h"
#include "DistSessionSubscriptionRules.hh"
#include "openapi/model/IpAddr.h"
#include "openapi/model/Ipv6Addr.h"
#include "openapi/model/TunnelAddress.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/ObjDistributionData.h"
#include "openapi/model/Ssm.h"
#include "openapi/model/UpTrafficFlowInfo.h"
#include "openapi/model/MbsSessionId.h"
#include "openapi/model/MbsServiceType.h"
#include "openapi/model/ObjDistributionData.h"
#include "openapi/model/PktDistributionData.h"

#include "openapi/api/IndividualMBSUserDataIngestSessionDocumentApi-info.h"
#include "mb-smf-service-consumer.h"
#include "TimerFunc.hh"

#include "UserDataIngSession.hh"

// Header include for this class

#include "Nmb2Build.hh"
#include "ObjRepairIngestRules.hh"

using fiveg_mag_reftools::CJson;
using reftools::mbsf::CreateReqData;
using reftools::mbsf::DistributionMethod;
using reftools::mbsf::DistSession;
using reftools::mbsf::DistSessionEventType;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::DistSessionSubscription;
using reftools::mbsf::IpAddr;
using reftools::mbsf::Ipv6Addr;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsServiceType;
using reftools::mbsf::MbsSessionId;
using reftools::mbsf::MbStfIngestAddr;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::ObjAcquisitionMethod;
using reftools::mbsf::ObjDistributionData;
using reftools::mbsf::ObjDistributionOperatingMode;
using reftools::mbsf::PacketDistrMethInfo;
using reftools::mbsf::PktDistributionData;
using reftools::mbsf::PktDistributionOperatingMode;
using reftools::mbsf::PktIngestMethod;
using reftools::mbsf::Ssm;
using reftools::mbsf::TunnelAddress;
using reftools::mbsf::UpTrafficFlowInfo;

MBSF_NAMESPACE_START

static std::shared_ptr<ObjDistributionData> populate_mbstf_obj_distribution_data(std::shared_ptr<MBSDistributionSessionInfo> mbs_dist_session_info);
static std::shared_ptr<TunnelAddress> populate_mbstf_mb_upf_tunnel_addr(ogs_sockaddr_t *tunnel_addr);
static std::shared_ptr<UpTrafficFlowInfo> populate_mbstf_up_traffic_flow_info(const std::shared_ptr<UserDataIngSession::ContextData> &ds_context);
static std::shared_ptr<DistSessionState> populate_mbstf_dist_session_state(const std::shared_ptr<UserDataIngSession> &ing_session,
                                                        const std::shared_ptr<UserDataIngSession::ContextData> &context_data_ptr);
static std::optional<std::shared_ptr<PktDistributionData> >  populate_mbstf_pkt_distribution_data(std::shared_ptr<MBSDistributionSessionInfo> mbs_dist_session_info, bool create_request);
static std::shared_ptr<DistSessionSubscription> make_mbstf_dist_session_subscription(const std::string &user_data_ing_session_id, std::shared_ptr<UserDataIngSession::ContextData> context_data_ptr);
static std::shared_ptr<DistSession> build_nmb2_create_dist_session(const std::shared_ptr<UserDataIngSession> &ing_session, const std::shared_ptr<UserDataIngSession::ContextData> &context_data_ptr,
                                                                   bool create_request);
static std::string make_dist_session_subscription_notif_url(const std::string &user_data_ing_session_id,
                                                            const std::string &dist_session_info_key);
static std::string make_mbstf_dist_session_subscription_notify_correlation_id(const std::string &user_data_ing_session_id, const std::string &dist_session_info_key);
static std::string generate_uuid();

/* The request is built with the Binding Indication that the MBSTF gave for the resource it targets, so that the MBSTF that holds the resource context gets it.
   Basis: 3GPP TS 29.500 V19.7.1, clause 6.12.2. */
static ogs_sbi_request_t *build_mbstf_request(ogs_sbi_message_t *msg)
{
    std::vector<std::string> components;
    for (size_t idx = 0; idx < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT && msg->h.resource.component[idx]; idx++) components.push_back(msg->h.resource.component[idx]);
    const std::optional<std::string> routing_binding(bindingindication::mbstf().routingBindingFor(bindingindication::resourceKey(components)));
    if (routing_binding) msg->http.custom.routing_binding = const_cast<char*>(routing_binding->c_str());
    ogs_sbi_request_t *request = ogs_sbi_build_request(msg);
    msg->http.custom.routing_binding = nullptr;
    return request;
}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSession(void *context, void *data) {

    ogs_sbi_message_t msg;

    std::shared_ptr< ObjDistributionData > mbstf_obj_distribution_data = nullptr;
    std::optional<std::shared_ptr< PktDistributionData > > mbstf_pkt_distribution_data = std::nullopt;
    std::shared_ptr< UpTrafficFlowInfo > mbstf_up_traffic_flow_info = nullptr;
    std::shared_ptr< TunnelAddress > mbstf_mb_upf_tunnel_addr = nullptr;
    std::shared_ptr< DistSessionState > dist_session_state = nullptr;

    std::shared_ptr< DistSession > dist_session = nullptr;

    std::shared_ptr< CreateReqData > create_req_data = nullptr;
    memset(&msg, 0, sizeof(msg));
    msg.h.method = const_cast<char*>(OGS_SBI_HTTP_METHOD_POST);
    msg.h.service.name = const_cast<char*>("nmbstf-distsession");
    msg.h.api.version = const_cast<char*>("v1");
    msg.h.resource.component[0] = const_cast<char*>("dist-sessions");

    UserDataIngSession::UserDataIngDistSessId *ids = reinterpret_cast<UserDataIngSession::UserDataIngDistSessId*>(context);
    std::shared_ptr< UserDataIngSession::UserDataIngDistSessId> ids_ptr(ids);
    //std::shared_ptr< UserDataIngSession::UserDataIngDistSessId> ids_ptr = std::make_shared<UserDataIngSession::UserDataIngDistSessId>(*ids);

    try {
        //std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::find(ids_ptr->first);
        std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::locate(ids_ptr->first);
        std::shared_ptr<UserDataIngSession::ContextData> context_data_ptr(ing_session->getDistributionSessionInfoData(ids_ptr->second));

        create_req_data.reset(new CreateReqData());
        std::shared_ptr<DistSession> dist_session = build_nmb2_create_dist_session(ing_session, context_data_ptr, true);

        UserDataIngSession::setDistSessionId(context_data_ptr, generate_uuid());
        std::string sess_id(context_data_ptr->mbstfDistSessionId);

        dist_session->setDistSessionId(std::string(context_data_ptr->mbstfDistSessionId));

        const auto &state = dist_session->getDistSessionState();
        if (state) context_data_ptr->last_requested_state = *state;

        create_req_data->setDistSession(std::move(dist_session));

        UserDataIngSession::addToRegistry(sess_id, ids_ptr);

        CJson json = create_req_data->toJSON(true);
        std::string body = std::string(json.serialise());

        ogs_sbi_request_t *req = build_mbstf_request(&msg);
        ogs_sbi_header_set(req->http.headers, OGS_SBI_CONTENT_TYPE, OGS_SBI_CONTENT_JSON_TYPE);
        req->http.content = ogs_strdup(body.c_str());
        req->http.content_length = body.size();

        return req;
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids_ptr->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
    return nullptr;

}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionDelete(void *context, void *data) {

    ogs_sbi_message_t msg;

    memset(&msg, 0, sizeof(msg));
    msg.h.method = (char*)OGS_SBI_HTTP_METHOD_DELETE;
    msg.h.service.name = (char*)OGS_SBI_SERVICE_NAME_NMBSTF_DISTSESSION;
    msg.h.api.version = (char *)OGS_SBI_API_V1;
    msg.h.resource.component[0] = (char *)"dist-sessions";

    auto *session_ids = reinterpret_cast<UserDataIngSession::SessionIdContainer*>(data);

    const std::string &dist_session_id = std::string(session_ids->first);

    msg.h.resource.component[1] = const_cast<char*>(dist_session_id.c_str());

    ogs_sbi_request_t *req = build_mbstf_request(&msg);

    return req;
}


ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionPatch(void *context, void *data)
{
    ogs_sbi_message_t message;
    ogs_sbi_request_t *request = NULL;
    CJson patch_val(CJson::Null);

    OpenAPI_list_t *patch_item_list = NULL;
    OpenAPI_patch_item_t status_item;

    memset(&status_item, 0, sizeof(status_item));

    memset(&message, 0, sizeof(message));
    message.h.method = (char *)OGS_SBI_HTTP_METHOD_PATCH;
    message.h.service.name = (char *)OGS_SBI_SERVICE_NAME_NMBSTF_DISTSESSION;
    message.h.api.version = (char *)OGS_SBI_API_V1;
    message.h.resource.component[0] = (char *)"dist-sessions";

    auto *session_ids = reinterpret_cast<UserDataIngSession::SessionIdContainer*>(data);
    std::string dist_session_id(session_ids->first);

    message.h.resource.component[1] = const_cast<char*>(dist_session_id.c_str());

    message.http.content_type = (char *)OGS_SBI_CONTENT_PATCH_TYPE;

    //std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::find(session_ids->second->first);
    std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::locate(session_ids->second->first);
    std::shared_ptr<UserDataIngSession::ContextData> context_data_ptr(ing_session->getDistributionSessionInfoData(session_ids->second->second));
    DistSessionState req_state;
    if (context_data_ptr->needsUpdate) {
        // RFC 6901: the whole document is addressed by the empty JSON Pointer "".
        status_item.path = (char *)"";
        std::shared_ptr<DistSession> dist_session = build_nmb2_create_dist_session(ing_session, context_data_ptr, false);

        std::string sess_id(context_data_ptr->mbstfDistSessionId);

        dist_session->setDistSessionId(sess_id);
        UserDataIngSession::addToRegistry(sess_id, session_ids->second);

        /* The resource representation is DistSession, so the whole-document replace value is a
           DistSession. TS 29.581 V18.6.0 table 6.1.3.3.3.1-3 gives the 200 response body as
           DistSession, "Upon success, a response body containing the updated representation of
           Distribution Session shall be returned"; CreateReqData is the collection POST body only
           (table 6.1.3.2.3.1-2). */
        patch_val = dist_session->toJSON(true);
        const auto &state = dist_session->getDistSessionState();
        if (state) req_state = *state;
    } else if (context_data_ptr->stateUpdate) {
        auto &current_state = context_data_ptr->last_reported_state;
        /* The state that goes on the wire is the schedule's, except that a Distribution Session stopped by a severe error is sent INACTIVE for the rest of
           the active period, the deactivation that makes the MBSTF cease sending.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        const DistSessionState want_state = ing_session->wantedDistSessionState(context_data_ptr, context_data_ptr->info->getMbsDistSessState());
        if (want_state != current_state) {
            if (want_state.getValue() == DistSessionState::VAL_ESTABLISHED &&
                current_state.getValue() == DistSessionState::VAL_ACTIVE) {
                req_state = DistSessionState::VAL_INACTIVE;
            } else {
                req_state = want_state;
            }
            patch_val = req_state.toJSON();
            /* JSON Pointer into the DistSession representation, per RFC 6902 as required by
               TS 29.581 V18.6.0 table 6.1.3.3.3.1-2: "List of changes to be made to the MBS
               session resource, according to the JSON PATCH format specified in IETF RFC 6902".
               The pointer addresses distSessionState on the DistSession itself; there is no
               enclosing wrapper on this resource. */
            status_item.path = (char *)"/distSessionState";
        }
    }

    patch_item_list = OpenAPI_list_create();
    if (!patch_item_list) {
        ogs_error("No patch_item_list");
    }

    status_item.op = OpenAPI_patch_operation_replace;
    cJSON *value = patch_val.exportCJSON();

    if (value) status_item.value = OpenAPI_any_type_create(value);
    if (!status_item.value) {
        ogs_error("No status item.value");
    }

    if (value) cJSON_Delete(value);

    if (status_item.op && status_item.path && status_item.value) {
        OpenAPI_list_add(patch_item_list, &status_item);
    }

    message.PatchItemList = patch_item_list;

    request = build_mbstf_request(&message);
    ogs_expect(request);

    if (status_item.value)
        OpenAPI_any_type_free(status_item.value);
    if (patch_item_list)
        OpenAPI_list_free(patch_item_list);

    if (req_state != DistSessionState::NO_VAL) context_data_ptr->last_requested_state = req_state;

    return request;
}

/* The request line of a request to the MBSTF about the Distribution Session: the method and the path components, which are as long as @p components lives. */
static void set_mbstf_request_line(ogs_sbi_message_t &msg, const char *method, const std::vector<std::string> &components)
{
    memset(&msg, 0, sizeof(msg));
    msg.h.method = const_cast<char*>(method);
    msg.h.service.name = const_cast<char*>(OGS_SBI_SERVICE_NAME_NMBSTF_DISTSESSION);
    msg.h.api.version = const_cast<char*>(OGS_SBI_API_V1);
    for (size_t idx = 0; idx < components.size() && idx < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT; idx++) {
        msg.h.resource.component[idx] = const_cast<char*>(components[idx].c_str());
    }
}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionStatusSubscribe(void *context, void *data)
{
    const AsideArgs *args = reinterpret_cast<const AsideArgs*>(data);
    if (!args || args->distSessionId.empty()) return nullptr;

    std::shared_ptr<DistSessionSubscription> subscription;
    try {
        std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::locate(args->ids.first);
        std::shared_ptr<UserDataIngSession::ContextData> context_data(ing_session->getDistributionSessionInfoData(args->ids.second));
        if (context_data) subscription = make_mbstf_dist_session_subscription(args->ids.first, context_data);
    } catch (const std::out_of_range &e) {
        ogs_error("MBS User Data Ingest Session [%s] does not exist.", args->ids.first.c_str());
    }
    if (!subscription) {
        ogs_error("No subscription to the events of MBS Distribution Session [%s] can be made without a notification URI", args->distSessionId.c_str());
        return nullptr;
    }

    /* The StatusSubscribe is a POST to the subscriptions of the Distribution Session, whose content names the events and the notification URI.
       Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
    const std::vector<std::string> components(mbstfstatussubscription::collectionResource(args->distSessionId));
    ogs_sbi_message_t msg;
    set_mbstf_request_line(msg, OGS_SBI_HTTP_METHOD_POST, components);

    const std::string body(mbstfstatussubscription::requestContent(subscription));
    ogs_sbi_request_t *req = build_mbstf_request(&msg);
    ogs_expect(req);
    if (!req) return nullptr;
    ogs_sbi_header_set(req->http.headers, OGS_SBI_CONTENT_TYPE, OGS_SBI_CONTENT_JSON_TYPE);
    req->http.content = ogs_strdup(body.c_str());
    req->http.content_length = body.size();
    return req;
}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionStatusUpdate(void *context, void *data)
{
    const AsideArgs *args = reinterpret_cast<const AsideArgs*>(data);
    if (!args || args->distSessionId.empty() || args->subscriptionId.empty() || args->expiryTime.empty()) return nullptr;

    /* The update of a subscription is a PATCH of the individual subscription, whose content is the array of PatchItem that replaces the expiry time.
       Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.3. */
    const std::vector<std::string> components(mbstfstatussubscription::subscriptionResource(args->distSessionId, args->subscriptionId));
    ogs_sbi_message_t msg;
    set_mbstf_request_line(msg, OGS_SBI_HTTP_METHOD_PATCH, components);

    const std::string body(mbstfstatussubscription::updateContent(std::nullopt, args->expiryTime));
    ogs_sbi_request_t *req = build_mbstf_request(&msg);
    ogs_expect(req);
    if (!req) return nullptr;
    ogs_sbi_header_set(req->http.headers, OGS_SBI_CONTENT_TYPE, OGS_SBI_CONTENT_PATCH_TYPE);
    req->http.content = ogs_strdup(body.c_str());
    req->http.content_length = body.size();
    return req;
}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionStatusUnsubscribe(void *context, void *data)
{
    const AsideArgs *args = reinterpret_cast<const AsideArgs*>(data);
    if (!args || args->distSessionId.empty() || args->subscriptionId.empty()) return nullptr;

    /* The StatusUnsubscribe is a DELETE of the individual subscription.
       Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.7.1. */
    const std::vector<std::string> components(mbstfstatussubscription::subscriptionResource(args->distSessionId, args->subscriptionId));
    ogs_sbi_message_t msg;
    set_mbstf_request_line(msg, OGS_SBI_HTTP_METHOD_DELETE, components);
    return build_mbstf_request(&msg);
}

ogs_sbi_request_t *Nmb2Build::buildNmb2InBandMetadata(void *context, void *data)
{
    const AsideArgs *args = reinterpret_cast<const AsideArgs*>(data);
    if (!args || args->distSessionId.empty() || args->contentType.empty() || args->contentLocation.empty() || args->content.empty()) return nullptr;

    /* The file is the body, its media type the Content-Type and the URL that identifies it in the FLUTE session the Content-Location of a POST to the in-band metadata of the
       Distribution Session. The MBSTF answers 204.
       Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    const std::vector<std::string> components(inbandmetadata::resource(args->distSessionId));
    ogs_sbi_message_t msg;
    set_mbstf_request_line(msg, OGS_SBI_HTTP_METHOD_POST, components);
    ogs_sbi_request_t *req = build_mbstf_request(&msg);
    ogs_expect(req);
    if (!req) return nullptr;
    ogs_sbi_header_set(req->http.headers, OGS_SBI_CONTENT_TYPE, args->contentType.c_str());
    ogs_sbi_header_set(req->http.headers, "Content-Location", args->contentLocation.c_str());
    /* The body may be binary (a MIKEY message), so it is copied by its length and not as a string. */
    req->http.content = static_cast<char*>(ogs_malloc(args->content.size() + 1));
    ogs_assert(req->http.content);
    memcpy(req->http.content, args->content.data(), args->content.size());
    req->http.content[args->content.size()] = '\0';
    req->http.content_length = args->content.size();
    return req;
}

ogs_sbi_request_t *Nmb2Build::buildNmb2DistSessionRetrieve(void *context, void *data)
{
    const AsideArgs *args = reinterpret_cast<const AsideArgs*>(data);
    if (!args || args->distSessionId.empty()) return nullptr;

    /* The Retrieve is a GET of the resource of the Distribution Session.
       Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
    const std::vector<std::string> components(mbstfstatussubscription::distSessionResource(args->distSessionId));
    ogs_sbi_message_t msg;
    set_mbstf_request_line(msg, OGS_SBI_HTTP_METHOD_GET, components);
    return build_mbstf_request(&msg);
}

std::shared_ptr<UpTrafficFlowInfo> populate_mbstf_up_traffic_flow_info(const std::shared_ptr<UserDataIngSession::ContextData> &ds_context)
{
    std::shared_ptr<UpTrafficFlowInfo> flow_info = nullptr;

    if (ds_context && ds_context->info) {
        auto pkt_distr_info = ds_context->info->getPckDistrInfo();
        if (pkt_distr_info) {
            auto pkt_oper_mode = pkt_distr_info.value()->getOperatingMode();
            if (pkt_oper_mode && pkt_oper_mode->getValue() == PktDistributionOperatingMode::VAL_PACKET_FORWARD_ONLY) {
                // always an empty upTrafficFlowInfo when using packet distribution PACKET_FORWARD_ONLY operating mode
                return flow_info;
            }
        }

        flow_info.reset(new UpTrafficFlowInfo() );
        // ds_context->ssm is optional here. A genuine Broadcast Distribution Session carries a TMGI-only
        // MBS Session ID and no AF-supplied SSM: TS29571_CommonData.yaml's MbsSessionId permits tmgi
        // alone, and TS 29.580 cl.5.3.2.2.2 does not require ssm. TS 26.502 cl.4.5.6 and Annex B.3.1:
        // "The MBSF nominates the MBS-4-MC multicast group destination IP address and UDP ports to be
        // used inside the Nmb9 unicast tunnel" -- so with no AF-supplied SSM to derive the label from,
        // MBSF nominates its own from mbsf.yaml's broadcastDistribution config rather than requiring the
        // AF to supply something Broadcast sessions do not carry.
        if (ds_context->ssm) {
            flow_info->setDestIpAddr(ds_context->ssm->getDestIpAddr());
            flow_info->setSrcIpAddr(ds_context->ssm->getSourceIpAddr());
        } else {
            // broadcastDistribution config carries plain address strings (mirrors
            // userServiceAnnouncement's own ssmSourceAddress/ssmDestinationAddress); IpAddr
            // construction here matches DistributionSessionInfo::populateSsm's own AF_INET branch
            // (DistributionSessionInfo.cc:759-761) -- IPv4 only, since that is all either config
            // option documents or offers an operator.
            std::shared_ptr<IpAddr> dest_ip_addr(new IpAddr());
            dest_ip_addr->setIpv4Addr(App::self().context()->broadcastDistributionDestinationAddress());
            flow_info->setDestIpAddr(dest_ip_addr);

            std::shared_ptr<IpAddr> src_ip_addr(new IpAddr());
            src_ip_addr->setIpv4Addr(App::self().context()->broadcastDistributionSourceAddress());
            flow_info->setSrcIpAddr(src_ip_addr);
        }
        flow_info->setPortNumber(ds_context->ssm_port);
        if (ds_context->tsi != 0) flow_info->setTransportSessionId(ds_context->tsi);
    }

    return flow_info;
}

std::shared_ptr<TunnelAddress> populate_mbstf_mb_upf_tunnel_addr(ogs_sockaddr_t *tunnel_addr)
{
    ogs_sockaddr_t *sa;
    char buf[OGS_ADDRSTRLEN + 1];

    std::shared_ptr< TunnelAddress > tun_addr(new TunnelAddress());

    for (sa = tunnel_addr; sa; sa = sa->next) {
        if (sa->ogs_sa_family == AF_INET) {
            OGS_ADDR(sa, buf);
            std::string ipv4_addr = std::string(buf, strnlen(buf, sizeof(buf)));
            tun_addr->setIpv4Addr(ipv4_addr);
            ogs_debug("  UDP Tunnel = %s:%u", buf, OGS_PORT(sa));
            ogs_debug("Received IPv4 tunnel address");
        } else if (sa->ogs_sa_family == AF_INET6) {
            OGS_ADDR(sa, buf);
            std::string ipv6_addr = std::string(buf, strnlen(buf, sizeof(buf)));
            tun_addr->setIpv6Addr(std::make_shared<Ipv6Addr>(ipv6_addr));
            ogs_debug("  UDP Tunnel = [%s]:%u", buf, OGS_PORT(sa));
            ogs_debug("Received IPv6 tunnel address");
        }
        tun_addr->setPortNumber(OGS_PORT(sa));
    }
    return tun_addr;
}

static std::shared_ptr< ObjDistributionData > populate_mbstf_obj_distribution_data(std::shared_ptr<MBSDistributionSessionInfo> mbs_dist_session_info)
{

    std::shared_ptr< ObjDistributionOperatingMode > operating_mode = UserDataIngSession::getOperatingMode(mbs_dist_session_info);

    std::shared_ptr< ObjAcquisitionMethod > acquisition_method = UserDataIngSession::getAcquisitionMethod(mbs_dist_session_info);

    std::optional<std::string> obj_ingest_url = UserDataIngSession::getObjectIngestUrl(mbs_dist_session_info);

    std::optional<std::string> obj_disribution_url = UserDataIngSession::getObjectDistributionUrl(mbs_dist_session_info);

    std::list<std::optional<std::string >, fiveg_mag_reftools::OgsAllocator<std::optional<std::string > > >
            obj_acquisition_ids = UserDataIngSession::getObjectAcquisitionIds(mbs_dist_session_info);


    std::shared_ptr< ObjDistributionData > mbstf_obj_dist_data = nullptr;
    mbstf_obj_dist_data.reset(new ObjDistributionData());

    mbstf_obj_dist_data->setObjDistributionOperatingMode(operating_mode);
    mbstf_obj_dist_data->setObjAcquisitionMethod(acquisition_method);
    mbstf_obj_dist_data->setObjIngestBaseUrl(obj_ingest_url);
    mbstf_obj_dist_data->setObjDistributionBaseUrl(obj_disribution_url);
    if (acquisition_method) {
        /* TS 29.581 V18.6.0 table 6.1.6.2.5-1 NOTE 6: "When the "objDistributionOperatingMode" is
           set to "SINGLE" and the "objAcquisitionMethod" is set to "PUSH", the
           "objAcquisitionIdsPull" attribute and the "objAcquisitionIdPush" attribute shall be
           omitted."

           TS 26.502 V18.6.0 table 6.1-1, OBJECT_SINGLE: "When the push-based object acquisition
           method is provisioned, the set of Object acquisition identifiers shall be empty."

           For SINGLE with PUSH the MBSTF supplies objIngestBaseUrl in its create response, and
           that conveys the push target, so no acquisition identifier is carried. The restriction is
           on SINGLE with PUSH only: SINGLE with PULL still carries objAcquisitionIdsPull. */
        const bool single_operating_mode =
            operating_mode && operating_mode->getString() == "SINGLE";

        if (acquisition_method->getString() == "PULL") {
            mbstf_obj_dist_data->setObjAcquisitionIdsPull(obj_acquisition_ids);
        } else if (acquisition_method->getString() == "PUSH") {
            if (!single_operating_mode && !obj_acquisition_ids.empty()) {
                mbstf_obj_dist_data->setObjAcquisitionIdPush(obj_acquisition_ids.front());
            }
        }
    }

    return mbstf_obj_dist_data;

}

static std::shared_ptr<DistSessionState> populate_mbstf_dist_session_state(const std::shared_ptr<UserDataIngSession> &ing_session,
                                                        const std::shared_ptr<UserDataIngSession::ContextData> &context_data_ptr)
{
    /* A whole-document update or a create sent while the Distribution Session is held back by a severe error carries the deactivation as well.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    const DistSessionState current_state = ing_session->wantedDistSessionState(context_data_ptr, context_data_ptr->info->getMbsDistSessState());
    return std::shared_ptr<DistSessionState>(new DistSessionState(current_state));
}

static std::optional<std::shared_ptr<PktDistributionData>> populate_mbstf_pkt_distribution_data(std::shared_ptr<MBSDistributionSessionInfo> mbs_dist_session_info, bool create_request)
{

    std::optional<std::shared_ptr<PktDistributionData>> mbstf_pkt_dist_data;
    if (mbs_dist_session_info) {
        const auto &distr_method = mbs_dist_session_info->getDistrMethod();
        if (distr_method->getValue() == DistributionMethod::VAL_PACKET) {
            const auto &pkt_distr_meth_info_opt = mbs_dist_session_info->getPckDistrInfo();
            if (pkt_distr_meth_info_opt) {
                const auto &pkt_distr_meth_info = pkt_distr_meth_info_opt.value();
                const auto &operating_mode = pkt_distr_meth_info->getOperatingMode();
                const auto &pkt_ingest_method = pkt_distr_meth_info->getPckIngMethod();
                const auto ingest_addr = ingestaddr::forRequest(pkt_distr_meth_info->getIngEndpointAddrs(), create_request);

                auto pkt_dist_data = std::make_shared<PktDistributionData>();
                pkt_dist_data->setPktDistributionOperatingMode(operating_mode);
                pkt_dist_data->setPktIngestMethod(pkt_ingest_method);
                pkt_dist_data->setMbStfIngestAddr(ingest_addr);
                mbstf_pkt_dist_data = std::move(pkt_dist_data);
            }
        }
    }
    return mbstf_pkt_dist_data;

}


static std::shared_ptr<DistSessionSubscription> make_mbstf_dist_session_subscription(const std::string &user_data_ing_session_id, std::shared_ptr< UserDataIngSession::ContextData > context_data_ptr)
{
    std::shared_ptr<DistSessionSubscription> subscription;

    if (context_data_ptr->mbstfNotificationUrl.empty()) {
        context_data_ptr->mbstfNotificationUrl = make_dist_session_subscription_notif_url(user_data_ing_session_id,
                                                                                          context_data_ptr->distSessionInfoKey);
    }
    if (!context_data_ptr->mbstfNotificationUrl.empty()) {
        const ogs_sbi_nf_instance_t *own_nf_instance = ogs_sbi_self()->nf_instance;
        /* The MBSTF is told the time up to which the subscription is wanted, the end of the schedule of the Ingest Session.
           Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
        std::optional<std::chrono::system_clock::time_point> end_of_schedule;
        try {
            end_of_schedule = UserDataIngSession::locate(user_data_ing_session_id)->activeTimeRange().second;
        } catch (const std::out_of_range &) {
            /* the Ingest Session is not registered (yet): its schedule is not known here */
        }
        subscription = distsessionsubscription::make(context_data_ptr->mbstfNotificationUrl,
                make_mbstf_dist_session_subscription_notify_correlation_id(user_data_ing_session_id, context_data_ptr->distSessionInfoKey),
                own_nf_instance ? own_nf_instance->id : nullptr,
                mbstfstatussubscription::suggestedExpiryTime(end_of_schedule, std::chrono::system_clock::now()));
    }

    //context_data_ptr->distributionSessionInfo->addSubscription(subscription);
    return subscription;
}

static std::string make_mbstf_dist_session_subscription_notify_correlation_id(const std::string &user_data_ing_session_id, const std::string &dist_session_info_key)
{
    return std::format("{}/{}", user_data_ing_session_id, dist_session_info_key);
}

static std::string make_dist_session_subscription_notif_url(const std::string &user_data_ing_session_id,
                                                            const std::string &dist_session_info_key)
{
#if 0
    ogs_sbi_header_t header;
    memset(&header, 0, sizeof(header));
    std::string notif_url;
    char *notification_url = nullptr;
    header.service.name = (char*)"notify";
    header.api.version = (char*)"v1";
    //header.resource.component[0] = (char*)"notification";

    std::shared_ptr<Open5GSSBIServer> server = nullptr;

    if (!App::self().context()->MBSFNotificationServers().empty()) {
        server = App::self().context()->MBSFNotificationServers().front();
    }
    if (server) {

        header.resource.component[0] = (char*)user_data_ing_session_id.c_str();
        header.resource.component[1] = (char*)dist_session_info_key.c_str();
        notification_url =  ogs_sbi_server_uri(server->ogsSBIServer(), &header);
    }
    if (notification_url) {

        notif_url = std::string(notification_url);
        ogs_free(notification_url);
    }
    return notif_url;
#else
    return App::self().context()->assignNotificationServer(
                std::shared_ptr<UserDataIngSession::UserDataIngDistSessId>(
                        new UserDataIngSession::UserDataIngDistSessId{user_data_ing_session_id,dist_session_info_key}
                ));
#endif
}

static std::shared_ptr< DistSession > build_nmb2_create_dist_session(const std::shared_ptr<UserDataIngSession> &ing_session, const std::shared_ptr<UserDataIngSession::ContextData> &context_data_ptr,
                                                                     bool create_request)
{
    std::shared_ptr<ObjDistributionData> mbstf_obj_distribution_data = nullptr;
    std::optional<std::shared_ptr<PktDistributionData> > mbstf_pkt_distribution_data = std::nullopt;
    std::shared_ptr<UpTrafficFlowInfo> mbstf_up_traffic_flow_info = nullptr;
    std::shared_ptr<TunnelAddress> mbstf_mb_upf_tunnel_addr = nullptr;
    std::shared_ptr<DistSessionState> dist_session_state = nullptr;

    std::shared_ptr<DistSession> dist_session = nullptr;

    std::shared_ptr<CreateReqData> create_req_data = nullptr;

    std::shared_ptr<DistributionMethod> distribution_method = context_data_ptr->distributionSessionInfo->getDistributionMethod();
    if (distribution_method && distribution_method->getString() == "OBJECT") {
        mbstf_obj_distribution_data = populate_mbstf_obj_distribution_data(context_data_ptr->info);
        /* The MBS AS ingest endpoint is part of the configuration of the MBSTF, and the exposure endpoint that the MBSTF assigned is kept by a replace of the whole document.
           Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.5. */
        std::optional<std::string> mbstf_exposure_url;
        if (!create_request && context_data_ptr->distSession) {
            const auto &answered = context_data_ptr->distSession->getObjDistributionData();
            if (answered && *answered) mbstf_exposure_url = (*answered)->getObjRepairExpBaseUrl();
        }
        const bool repair_provisioned = context_data_ptr->distributionSessionInfo &&
            context_data_ptr->distributionSessionInfo->populateObjRepairParameters(ing_session->userDataIngSessionId(), context_data_ptr->distSessionInfoKey,
                                                                                    std::optional<std::string>(context_data_ptr->mbstfDistSessionId)).has_value();
        const objrepairingest::Urls repair_urls = objrepairingest::forRequest(App::self().context()->objectRepairParameters.mbsAsIngestBaseUrl, repair_provisioned, mbstf_exposure_url);
        if (repair_urls.ingest) mbstf_obj_distribution_data->setObjRepairIngestBaseUrl(repair_urls.ingest);
        if (repair_urls.exposure) mbstf_obj_distribution_data->setObjRepairExpBaseUrl(repair_urls.exposure);
    }
    if (distribution_method && distribution_method->getString() == "PACKET") {
        mbstf_pkt_distribution_data = populate_mbstf_pkt_distribution_data(context_data_ptr->info, create_request);
    }
    mbstf_up_traffic_flow_info = populate_mbstf_up_traffic_flow_info(context_data_ptr);

    ogs_sockaddr_t *tunnel_addr = context_data_ptr->MBSSession ? context_data_ptr->MBSSession->tunnelAddr() : nullptr;
    mbstf_mb_upf_tunnel_addr = populate_mbstf_mb_upf_tunnel_addr(tunnel_addr);

    dist_session_state = populate_mbstf_dist_session_state(ing_session, context_data_ptr);
    /* The create of the replica of a Distribution Session that an Application Provider provisioned is INACTIVE, and the MBSF moves it to the schedule once the MBSTF has answered.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    if (create_request) dist_session_state.reset(new DistSessionState(ing_session->stateAtMbstfCreate(context_data_ptr)));

    /* The mbr of an Object Distribution Session has to cover the AL-FEC repair data, the in-band metadata and the headers as well as the objects.
       Basis: 3GPP TS 26.517 V19.3.0, clause 6.1.1. */
    std::string mbr = context_data_ptr->info->getMaxContBitRate();
    if (distribution_method && distribution_method->getString() == "OBJECT") {
        provisionedbitrate::Overheads overheads;
        const auto &fec_config = context_data_ptr->info->getFecConfig();
        if (fec_config.has_value() && fec_config.value()) overheads.fecOverHeadPercent = fec_config.value()->getFecOverHead();
        overheads.metadataOverheadPercent = App::self().context()->inBandMetadataOverheadPercent;
        overheads.mtu = App::self().context()->sdpBandwidthMtu;
        overheads.ipv6 = context_data_ptr->ssm && context_data_ptr->ssm->getSourceIpAddr()->getIpv6Addr();
        if (!overheads.metadataOverheadPercent) {
            ogs_warn("mbsf.inBandMetadataOverheadPercent is not configured, so the maximum bit rate given to the MBSTF adds nothing for the in-band metadata "
                     "units that TS 26.517 clause 6.1.1 requires the Distribution Session to be provisioned for");
        }
        if (!overheads.mtu) {
            ogs_warn("mbsf.sdpBandwidthMtu is not configured, so the maximum bit rate given to the MBSTF adds nothing for the protocol headers that "
                     "TS 26.517 clause 6.1.1 requires the Distribution Session to be provisioned for");
        }
        const std::string provisioned = provisionedbitrate::provision("OBJECT", mbr, overheads);
        if (provisioned != mbr) ogs_info("Distribution Session provisioned for %s instead of the maxContBitRate %s", provisioned.c_str(), mbr.c_str());
        mbr = provisioned;
    }

    /* The subscription is part of the creation unless the MBSF subscribes with a request of its own once the Distribution Session exists.
       Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.10. */
    std::shared_ptr<DistSessionSubscription> subscription;
    if (!App::self().context()->mbstfStatusSubscriptionSeparate) {
        subscription = make_mbstf_dist_session_subscription(ing_session->userDataIngSessionId(), context_data_ptr);
    }

    dist_session.reset(new DistSession());
    if (mbstf_obj_distribution_data) dist_session->setObjDistributionData(mbstf_obj_distribution_data);
    if (mbstf_pkt_distribution_data) dist_session->setPktDistributionData(mbstf_pkt_distribution_data);
    uptrafficflowinfo::apply(*dist_session, mbstf_up_traffic_flow_info);
    dist_session->setMbUpfTunAddr(mbstf_mb_upf_tunnel_addr);
    dist_session->setDistSessionState(dist_session_state);
    dist_session->setMbr(mbr);
    dist_session->setMaxDelay(context_data_ptr->info->getMaxContDelay());
    dist_session->setFecInformation(context_data_ptr->info->getFecConfig());
    dist_session->setDscpMarking(context_data_ptr->info->getTrafficMarkingInfo());
    if (subscription) dist_session->setDistSessionSubscription(subscription);

    return dist_session;
}

static std::string generate_uuid() {
    uuid_t uuid;
    uuid_generate_random(uuid);
    char uuid_str[37];
    uuid_unparse(uuid, uuid_str);
    return std::string(uuid_str);
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
