/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Nmb2 Handler
 ******************************************************************************
 * Copyright: (C)2024-2026 British Broadcasting Corporation
 * Author(s): David Waring <david.waring2@bbc.co.uk>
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

#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <sstream>
#include <stdexcept>
#include <string>

#include "common.hh"
#include "App.hh"
#include "BindingIndicationRules.hh"
#include "MBSMFMBSSession.hh"
#include "MBSProblemCause.hh"
#include "NfServer.hh"
#include "Open5GSEvent.hh"
#include "Open5GSFSM.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIStream.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "StatusNotifyContent.hh"
#include "UserService.hh"
#include "UserDataIngSession.hh"
#include "RedirectRules.hh"
#include "openapi/model/CreateRspData.h"
#include "openapi/model/DistSession.h"
#include "openapi/model/DistSessionState.h"
#include "openapi/model/IpAddr.h"
#include "openapi/model/TunnelAddress.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/Ssm.h"
#include "openapi/model/UpTrafficFlowInfo.h"
#include "openapi/model/MbsSessionId.h"
#include "openapi/model/MbsServiceType.h"
#include "openapi/model/ObjDistributionData.h"
#include "openapi/model/ProblemCause.hh"

#include "openapi/api/IndividualMBSUserDataIngestSessionDocumentApi-info.h"

#include "Nmb2Handler.hh"
#include "BindingIndicationRules.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ProblemCause;
using reftools::mbsf::CreateRspData;
using reftools::mbsf::DistSession;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::TunnelAddress;
using reftools::mbsf::Ssm;
using reftools::mbsf::MbsSessionId;
using reftools::mbsf::MbsServiceType;
using reftools::mbsf::IpAddr;
using reftools::mbsf::ObjDistributionOperatingMode;
using reftools::mbsf::ObjAcquisitionMethod;
using reftools::mbsf::UpTrafficFlowInfo;

MBSF_NAMESPACE_START

static bool handle_mbstf_dist_session_response(ogs_sbi_xact_t *xact, Open5GSSBIResponse &response, bool update);
static void handle_mbstf_dist_session_delete(std::string &dist_session_id);
static void send_error(ogs_sbi_xact_t *xact);
static void remove_xact(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id);
static bool valid_content_type(Open5GSSBIMessage &message);
static bool follow_mbstf_redirect(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id, Open5GSSBIResponse &response, Open5GSSBIMessage &message);

static const NfServer::InterfaceMetadata g_nmbsf_userdataingstatsubsc_api_metadata(
    NMBSF_MBS_UD_INGEST_API_NAME,
    NMBSF_MBS_UD_INGEST_API_VERSION
);

bool Nmb2Handler::processEvent(Open5GSEvent &event)
{
    switch (event.id()) {

    case OGS_EVENT_SBI_SERVER:
    {
        ogs_pool_id_t stream_id = OGS_POINTER_TO_UINT(event.sbiData());
        Open5GSSBIStream stream;
        try {
            stream = Open5GSSBIStream(stream_id);
        } catch (std::runtime_error &ex) {
            ogs_error("%s", ex.what());
            return false;
        }

        Open5GSSBIRequest request(event.sbiRequest());

        Open5GSSBIMessage message;

        Open5GSSBIServer server(stream.server());

        if (!App::self().context()->serverIsType(server, Context::MBS_NOTIFICATION_LISTENER)) return false;

        std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> user_data_ing_sess_dist_sess_id = nullptr;

        try {
            message.parseHeader(request);
        } catch (std::exception &ex) {
            ogs_error("Failed to parse request headers");
            return false;
        }

        std::string method(message.method());
        if (method == OGS_SBI_HTTP_METHOD_POST) {

            std::string service_name(message.serviceName());
            if (service_name != "notify") return false;

            std::string resource0(message.resourceComponent(0));
            std::string resource1(message.resourceComponent(1));
            ogs_info("OGS_EVENT_SBI_SERVER: component[0]=%s, component[1]=%s", resource0.c_str(), resource1.c_str());
            if (resource0.empty() || resource1.empty()) {
                return false;
            }
            std::shared_ptr<UserDataIngSession> ing_sess = nullptr;
            CJson notification_from_mbstf(CJson::Null);
            const NfServer::AppMetadata &app_meta = App::self().mbsfAppMetadata();
            /* A notification that cannot be read is answered with a 4xx status code and a ProblemDetails with a cause, see StatusNotifyContent.hh.
               Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.8.1. */
            if (const std::optional<statusnotify::Refusal> refusal = statusnotify::read(request.content(), notification_from_mbstf)) {
                ogs_error("Bad Notification received from MBSTF: %s", refusal->detail.c_str());
                ogs_assert(true == NfServer::sendError(stream, refusal->cause, 1, message, app_meta, g_nmbsf_userdataingstatsubsc_api_metadata,
                                                       refusal->cause.reason(), refusal->detail, std::nullopt,
                                                       refusal->invalidParams.empty() ? std::nullopt :
                                                           std::optional<std::map<std::string,std::string> >(refusal->invalidParams)));
                return true;
            }
            {
                std::string txt(notification_from_mbstf.serialise());
                ogs_debug("Request Parsed JSON: %s", txt.c_str());
            }

            try {
                ing_sess = UserDataIngSession::locate(resource0);
            } catch (const std::out_of_range &e) {
                static const char *err = "Unable to retrieve the Distribution Session associated with the Notification from MBSTF.";
                ogs_error("%s", err);
                ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::INBOUND_SERVER_ERROR,
                                                                      "Unable to retrieve the associated Distribution Session"));
                return true;
            }

            user_data_ing_sess_dist_sess_id.reset(new UserDataIngSession::UserDataIngDistSessId(resource0, resource1));
            std::shared_ptr<UserDataIngSession::ContextData> context_data = UserDataIngSession::getContextData(user_data_ing_sess_dist_sess_id);
            if (!context_data || !context_data->distributionSessionInfo) {
                static const char *err = "Unable to retrieve the Distribution Session associated with the Notification from MBSTF.";
                ogs_error("%s", err);

                ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::INBOUND_SERVER_ERROR,
                                                                      "Unable to retrieve the associated Distribution Session"));
                return true;
            }
            try {
                context_data->distributionSessionInfo->processStatusNotifyReqData(ing_sess, notification_from_mbstf, true);
            } catch (const std::exception &ex) {
                /* The content has been read by statusnotify::read() above, so this is a failure of the MBSF and not of the request. */
                ogs_error("Unable to process the Notification from MBSTF: %s", ex.what());
                ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::SYSTEM_FAILURE, "Unable to process the notification"));
                return true;
            }
            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, g_nmbsf_userdataingstatsubsc_api_metadata, app_meta));
            NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
            return true;
        }
    }

    case OGS_EVENT_SBI_CLIENT:
    {
        ogs_assert(event.ogsEvent());

        Open5GSSBIResponse response(event.sbiResponse());
        Open5GSSBIMessage message;

        try {
            message.parseHeader(response);
        } catch (std::exception &ex) {
            ogs_error("ogs_sbi_parse_response() failed decoding client response");
            response.setOwner(true);
            return true;
        }

        message.resStatus(response.status());

        std::string service_name(message.serviceName());
        if (service_name == OGS_SBI_SERVICE_NAME_NMBSTF_DISTSESSION) {
            std::string resource(message.resourceComponent(0));
            if (resource == "dist-sessions") {
                response.setOwner(true);

                ogs_sbi_xact_t *sbi_xact = NULL;
                ogs_pool_id_t sbi_xact_id = 0;

                sbi_xact_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_xact_t*>(event.sbiData()));
                ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID && sbi_xact_id <= OGS_MAX_POOL_ID);

                sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                // Checked rather than asserted: a distribution session's downstream chain can fail after the
                // session has already been torn down elsewhere, which is the case the null check immediately
                // below is written to handle gracefully. An assertion here would abort the process before
                // reaching it.
                if (!sbi_xact) {
                    /* CLIENT_WAIT timer could remove SBI transaction
                     * before receiving SBI message */
                    ogs_error("SBI transaction has already been removed");
                    return true;
                }
                /* A 307 or 308 is not the answer to the request: the request goes on to the URI of the Location header, and its answer is the one that counts. */
                if (follow_mbstf_redirect(sbi_xact, sbi_xact_id, response, message)) return true;
                /* The Binding Indication that the answer carries is kept for the resource, and later requests about it send it back.
                   Basis: 3GPP TS 29.500 V19.7.1, clause 6.12.2. */
                {
                    std::vector<std::string> components;
                    for (size_t idx = 0; idx < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT; idx++) {
                        const char *name = message.resourceComponent(idx);
                        if (!name || !*name) break;
                        const std::string component(name);
                        components.push_back(component);
                    }
                    bindingindication::mbstf().noteAnswer(message.method() ? message.method() : "", components, message.location() ? message.location() : "", message.resStatus(), message.binding());
                }
                /* The answer to a request next to the Distribution Session (the subscription to its events, its retrieval) is not what the creation, the update
                   and the release of it wait for. */
                if (UserDataIngSession::asideRequest(sbi_xact)) {
                    const std::string content((response.content() && response.contentLength()) ? std::string(response.content(), response.contentLength())
                                                                                                : std::string());
                    UserDataIngSession::handleMbstfAsideResponse(sbi_xact, message.resStatus(), message.location(), content);
                    remove_xact(sbi_xact, sbi_xact_id);
                    return true;
                }
                std::string method(message.method());
                if (method == OGS_SBI_HTTP_METHOD_POST) {
                    if (message.resStatus() == OGS_SBI_HTTP_STATUS_OK || message.resStatus() == OGS_SBI_HTTP_STATUS_CREATED)
                    {
                        if ( response.contentLength() && valid_content_type(message))
                        {

                            handle_mbstf_dist_session_response(sbi_xact, response, false);
                        } else {
                            ogs_error("Received invalid content-type from MBSTF");
                            if (UserDataIngSession::handleMbstfCreateFailure(sbi_xact,
                                    "MBSTF returned no usable representation of the MBS Distribution Session")) {
                                send_error(sbi_xact);
                            }
                         }

                    } else {
                        ogs_error("HTTP response error [%d]", message.resStatus());
                        std::ostringstream reason;
                        reason << "MBSTF answered the MBS Distribution Session creation with status "
                               << message.resStatus();
                        if (UserDataIngSession::handleMbstfCreateFailure(sbi_xact, reason.str())) {
                            send_error(sbi_xact);
                        }

                    }

                } else if (method == OGS_SBI_HTTP_METHOD_DELETE) {
                    // A non-204 response still has to complete this side of the delete.
                    // handle_mbstf_dist_session_delete() is what eventually lets the whole User Service DELETE
                    // finish (see UserDataIngSession::setMBSTFDistSessionDeletedFlag()), so returning without calling
                    // it leaves the client's original DELETE with no response and the resource permanently
                    // un-deletable. DELETE is idempotent and MBSTF not holding the resource already achieves this
                    // step's goal state, so 404 calls through as success; any other status is logged as an error but
                    // still completes this side.
                    if (message.resStatus() != OGS_SBI_HTTP_STATUS_NO_CONTENT &&
                        message.resStatus() != OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_error("Unexpected HTTP response status [%d] from MBSTF for DELETE", message.resStatus());
                    }
                    {
                        std::string resource_id(message.resourceComponent(1));
                        if (!resource_id.empty()) {
                            if (sbi_xact) {
                                remove_xact(sbi_xact, sbi_xact_id);
                                sbi_xact = nullptr;
                            }
                            handle_mbstf_dist_session_delete(resource_id);
                        }

                    }


                } else if (method == OGS_SBI_HTTP_METHOD_PATCH) {
                    ogs_debug("PATCH MESSAGE STATUS: %d %lu CT:[%s]", message.resStatus(), response.contentLength(), message.contentType());
                    if (message.resStatus() == OGS_SBI_HTTP_STATUS_OK)
                    {
                        if ( response.contentLength() && valid_content_type(message))
                        {
                            CJson patch_response_from_mbstf(CJson::Null);
                            try {
                                patch_response_from_mbstf = CJson::parse(response.content());
                            } catch (std::exception &ex) {
                                ogs_debug("PROBLEM IN PARSING PATCH RESPONSE FROM MBSTF: [%s]", ex.what());
                            }

                            {
                                std::string txt(patch_response_from_mbstf.serialise());
                                ogs_debug("PATCH RESPONSE Parsed JSON: %s", txt.c_str());
                            }
                            handle_mbstf_dist_session_response(sbi_xact, response, true);
                            //UserDataIngSession::handlePatchUpdateResponse(sbi_xact);
                        } else {
                            /* TS 29.581 V18.6.0 table 6.1.3.3.3.1-3, row 200 OK: “Upon success, a response body containing the updated representation of Distribution Session shall be returned”
                               Without that body nothing was handled, so the update was never resolved either
                               way. */
                            ogs_error("MBSTF answered the Patch Update 200 without a DistSession");
                            UserDataIngSession::rollbackMBSTFDistSessionState(sbi_xact);
                        }
                    } else if (message.resStatus() == OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                        /* The same table lists 204 No Content as a “Successful response”, with no
                           representation, so the stored DistSession is kept. Treating it as a failure
                           rolled back an update the MBSTF had applied. */
                        UserDataIngSession::handlePatchUpdateResponse(sbi_xact, nullptr);
                     } else {
                         ogs_error("MBSTF Patch Update failed");
                         UserDataIngSession::rollbackMBSTFDistSessionState(sbi_xact, message.resStatus());
                     }
                } else {
                    ogs_error("Invalid HTTP method [%s]", method.c_str());
                }
                if (sbi_xact) {
                    remove_xact(sbi_xact, sbi_xact_id);
                    sbi_xact = nullptr;
                }
                return true;
            }
            return false;
        }

        if (!response.owner()) response.resetHeader();
    }
    return false;
    default:
        return false;
    }
}

static bool handle_mbstf_dist_session_response(ogs_sbi_xact_t *xact, Open5GSSBIResponse &response, bool update)
{
    ogs_sbi_object_t *sbi_object = NULL;
    OpenAPI_service_name_e service_type = OpenAPI_service_name_NULL;

    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;

    ogs_assert(xact);
    sbi_object = xact->sbi_object;
    ogs_assert(sbi_object);
    service_type = xact->service_name;
    ogs_assert(service_type);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_type);
    ogs_assert(target_nf_type);
    requester_nf_type = xact->requester_nf_type;
    ogs_assert(requester_nf_type);

    std::shared_ptr< CreateRspData > create_rsp_data = nullptr;
    std::shared_ptr< DistSession > dist_session = nullptr;

    CJson create_rsp_data_from_mbstf(CJson::Null);
    try {
        create_rsp_data_from_mbstf = CJson::parse(response.content());
    } catch (std::exception &ex) {
        if (update) {
            /* An update answered with a body that cannot be read is an update that failed: the
               Distribution Session stays, as for any refused update. Deleting it here took down
               every MBSTF session of the ingest session over one unreadable answer. */
            ogs_error("MBSTF Patch Update response is not JSON: %s", ex.what());
            UserDataIngSession::rollbackMBSTFDistSessionState(xact, response.status());
            return true;
        }
        if (UserDataIngSession::handleMbstfCreateFailure(xact,
                std::string("MBSTF creation response is not JSON: ") + ex.what())) {
            send_error(xact);
        }
        return true;
    }
    /* The two responses have different shapes, and parsing one as the other fails.
       TS 29.581 V18.6.0 table 6.1.3.2.3.1-3 gives the collection POST a CreateRspData body, which
       wraps the session under "distSession". Table 6.1.3.3.3.1-3 gives the individual resource's
       PATCH a bare DistSession: "Upon success, a response body containing the updated
       representation of Distribution Session shall be returned". */
    try {
        if (update) {
            dist_session.reset(new DistSession(create_rsp_data_from_mbstf, false));
        } else {
            create_rsp_data.reset(new CreateRspData(create_rsp_data_from_mbstf, false));
            dist_session = create_rsp_data->getDistSession();
        }
    } catch (std::exception &err) {
        if (update) {
            // As above: a failed update, not a reason to delete the Distribution Session.
            ogs_error("MBSTF Patch Update response did not parse as DistSession: %s", err.what());
            UserDataIngSession::rollbackMBSTFDistSessionState(xact, response.status());
            return true;
        }
        char *error = ogs_msprintf("%s", err.what());
        ogs_error("%s", error);
        if (UserDataIngSession::handleMbstfCreateFailure(xact,
                std::string("MBSTF creation response did not parse as CreateRspData: ") + err.what())) {
            send_error(xact);
        }
        ogs_free(error);
        return true;
    }
    if(!update) {
        ogs_expect(true == UserDataIngSession::processDistSession(dist_session));
    } else {
        ogs_expect(true == UserDataIngSession::handlePatchUpdateResponse(xact, dist_session));
    }

    return true;
}

/* Set on the request of a transaction that has been redirected, which is not redirected a second time. The field is on the copy that the transaction keeps and
   not on what was sent. */
static const char g_redirected_field[] = "x-mbsf-redirected";

/** The client for the apiRoot of @p uri, which stays in the registry of the clients: a request in flight is aborted by the removal of its client, so the client
 * of a request must outlive the request. */
static ogs_sbi_client_t *client_for_uri(const std::string &uri)
{
    OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
    ogs_sockaddr_t *addr = nullptr;
    ogs_sockaddr_t *addr6 = nullptr;
    char *fqdn = nullptr;
    uint16_t fqdn_port = 0;
    ogs_sbi_client_t *client = nullptr;

    if (!ogs_sbi_getaddr_from_uri(&scheme, &fqdn, &fqdn_port, &addr, &addr6, const_cast<char*>(uri.c_str())) || scheme == OpenAPI_uri_scheme_NULL) {
        ogs_error("Cannot take the address from the URI [%s]", uri.c_str());
    } else {
        client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
    }
    if (fqdn) ogs_free(fqdn);
    if (addr) ogs_freeaddrinfo(addr);
    if (addr6) ogs_freeaddrinfo(addr6);
    return client;
}

/** Send the request of @p xact again to the URI of the Location header of a 307 or 308 answer, as the same transaction, so that the answer to it is handled as
 * the answer to the request would have been.
 *
 * The request goes once: the answer to a request that has been redirected is the answer. The copy is made without the token (the library gets one for the new
 * target when it uses them) and without the apiRoot of the first target.
 * \return true when the request has been sent again, and the answer is not to be handled.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
static bool follow_mbstf_redirect(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id, Open5GSSBIResponse &response, Open5GSSBIMessage &message)
{
    const int status = message.resStatus();
    if (!redirect::validStatus(status)) return false;
    ogs_sbi_request_t *request = xact->request;
    if (!request || !request->h.method || !request->h.uri) return false;

    const bool redirected = ogs_sbi_header_get(request->http.headers, g_redirected_field) != nullptr;
    const std::string content((response.content() && response.contentLength()) ? std::string(response.content(), response.contentLength()) : std::string());
    const std::string target_nf_id(response.headerValue(OGS_SBI_CUSTOM_TARGET_NF_ID, std::string()));
    const std::optional<redirect::Follow> follow(redirect::follow(status, message.location(), target_nf_id.c_str(), content,
                                                                  response.uri() ? response.uri() : request->h.uri, redirected));
    if (!follow) {
        if (!redirected) ogs_error("The MBSTF redirected the request %s %s with %d and no usable Location", request->h.method, request->h.uri, status);
        return false;
    }

    ogs_sbi_client_t *client = client_for_uri(follow->uri);
    if (!client) return false;

    ogs_sbi_request_t *copy = ogs_sbi_request_new();
    ogs_assert(copy);
    copy->h.method = ogs_strdup(request->h.method);
    copy->h.uri = ogs_strdup(follow->uri.c_str());
    if (request->h.service.name) copy->h.service.name = ogs_strdup(request->h.service.name);
    if (request->h.api.version) copy->h.api.version = ogs_strdup(request->h.api.version);
    for (ogs_hash_index_t *hi = ogs_hash_first(request->http.headers); hi; hi = ogs_hash_next(hi)) {
        const char *key = static_cast<const char *>(ogs_hash_this_key(hi));
        if (!ogs_strcasecmp(key, "Authorization") || !ogs_strcasecmp(key, OGS_SBI_CUSTOM_TARGET_APIROOT) || !ogs_strcasecmp(key, g_redirected_field)) continue;
        ogs_sbi_header_set(copy->http.headers, key, static_cast<const char *>(ogs_hash_this_val(hi)));
    }
    if (request->http.content && request->http.content_length) {
        copy->http.content = static_cast<char *>(ogs_malloc(request->http.content_length + 1));
        ogs_assert(copy->http.content);
        memcpy(copy->http.content, request->http.content, request->http.content_length);
        copy->http.content[request->http.content_length] = '\0';
        copy->http.content_length = request->http.content_length;
    }

    ogs_info("The MBSTF redirected %s %s with %d, sending it to %s", request->h.method, request->h.uri, status, follow->uri.c_str());
    ogs_sbi_header_set(request->http.headers, g_redirected_field, "1");
    if (follow->permanent && follow->target) UserDataIngSession::mbstfMovedPermanently(xact, follow->target->nfInstanceId);

    const bool sent = ogs_sbi_send_request_to_client(client, ogs_sbi_client_handler, copy, OGS_UINT_TO_POINTER(xact_id));
    ogs_sbi_request_free(copy);
    if (!sent) {
        ogs_error("The request redirected by the MBSTF could not be sent to %s", follow->uri.c_str());
        return false;
    }
    return true;
}

static bool valid_content_type(Open5GSSBIMessage &message) {
    if (std::string(message.contentType()) == "application/json") {
        return true;
    }
    return false;

}

static void send_error(ogs_sbi_xact_t *xact)
{
    Open5GSSBIStream stream;
    try {
        stream = Open5GSSBIStream(xact->assoc_stream_id);
    } catch (std::runtime_error &ex) {
        ogs_error("%s", ex.what());
        return;
    }
    ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::INBOUND_SERVER_ERROR,
                                                                      "Failed to create MBS Distribution Session in MBSTF"));
}

static void remove_xact(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id)
{
    if (xact) {
        UserDataIngSession::removeXact(xact, xact_id);
        xact = nullptr;
    }
}


static void handle_mbstf_dist_session_delete(std::string &dist_session_id) {

    UserDataIngSession::setMBSTFDistSessionDeletedFlag(dist_session_id);

}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
