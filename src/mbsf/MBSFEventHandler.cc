/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBSF Open5GS Event Handler
 ******************************************************************************
 * Copyright: (C)2024 British Broadcasting Corporation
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

#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "common.hh"
#include "App.hh"
#include "MBSMFMBSSession.hh"
#include "PcfClient.hh"
#include "Nmb2Handler.hh"
#include "Open5GSEvent.hh"
#include "Open5GSFSM.hh"
#include "NfServer.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIStream.hh"
#include "AdmissionRules.hh"
#include "RedirectRules.hh"
#include "UserService.hh"
#include "UserServiceAnnChannel.hh"
#include "UserDataIngSession.hh"
#include "UserDataIngStatSubsc.hh"
#include "openapi/model/ProblemCause.hh"

#include "MBSFEventHandler.hh"

using fiveg_mag_reftools::ProblemCause;

MBSF_NAMESPACE_START

static bool mbsf_nnrf_handle_nf_discover(ogs_sbi_xact_t *xact, ogs_sbi_message_t *recvmsg);

/** Answer a request to a service of the MBSF, or a notification that the MBSF receives from the MBSTF, that the configuration redirects (mbsf.redirects)
 * with a 307 or 308 to the same resource at another instance, in place of serving it. An entry redirects the notifications when its key notification is true
 * and the services otherwise. The notification endpoint is that of the notification listener, and the NRF notifications are not services of the MBSF that a
 * consumer discovers, so they are not redirected.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1.
 * \return true when the request has been answered. */
static bool redirect_request(Open5GSEvent &event)
{
    if (event.id() != OGS_EVENT_SBI_SERVER) return false;
    const std::vector<redirect::Entry> &entries(App::self().context()->redirects());
    if (entries.empty()) return false;

    Open5GSSBIRequest request(event.sbiRequest());
    if (!request.uri() || !request.method()) return false;
    /* Taken before the header is parsed, which does not keep the request target. */
    const std::string request_target(request.uri());
    const std::string method(request.method());

    Open5GSSBIMessage message;
    try {
        message.parseHeader(request);
    } catch (std::exception &ex) {
        return false;
    }
    const std::string service_name(message.serviceName());

    /* A notification of the MBSTF is a POST to the notification listener, whose first path component is notify (Nmb2Handler). */
    bool for_notification = false;
    if (service_name == "notify" && method == OGS_SBI_HTTP_METHOD_POST) {
        try {
            Open5GSSBIStream listener_stream(OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData())));
            Open5GSSBIServer server(listener_stream.server());
            for_notification = App::self().context()->serverIsType(server, Context::MBS_NOTIFICATION_LISTENER);
        } catch (const std::exception &) {
            return false;
        }
    }
    if (!for_notification && service_name != "nmbsf-mbs-us" && service_name != "nmbsf-mbs-ud-ingest") return false;

    const std::optional<redirect::Decision> decision(redirect::decide(entries, method, request_target, for_notification));
    if (!decision) return false;

    Open5GSSBIStream stream(OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData())));
    ogs_info("Redirecting %s %s with %d to %s", method.c_str(), request_target.c_str(), decision->status, decision->location.c_str());
    ogs_assert(true == NfServer::sendRedirect(stream, decision->status, decision->location, decision->targetNfIdHeader, std::nullopt,
                                              App::self().mbsfAppMetadata()));
    return true;
}

/** Turn away a request to the Nmbsf_MBSUserService or the Nmbsf_MBSUserDataIngestSession API that is over a limit of mbsf.overloadControl (429 or 503 with the
 * cause of the NF instance or the NF service instance), that has a Content-Length header field whose value is not the length of its content (411 INCORRECT_LENGTH)
 * or that has a query parameter, when mbsf.unsupportedQueryParameters is reject (400 INVALID_QUERY_PARAM). The Nmbsf APIs define no query parameter.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.7.2.
 * \return true when the request has been answered. */
static bool admit_request(Open5GSEvent &event)
{
    if (event.id() != OGS_EVENT_SBI_SERVER) return false;

    Open5GSSBIRequest request(event.sbiRequest());
    if (!request.uri() || !request.method() || !request.ogsSBIRequest()) return false;
    const std::string method(request.method());

    Open5GSSBIMessage message;
    try {
        message.parseHeader(request);
    } catch (std::exception &ex) {
        return false;
    }
    if (!message.serviceName()) return false;
    const std::optional<admission::Service> service(admission::serviceOf(message.serviceName()));
    if (!service) return false;

    admission::Controller &controller(admission::controller());
    const NfServer::AppMetadata &app(App::self().mbsfAppMetadata());
    size_t components = 0;
    while (message.resourceComponent(components)) components++;
    Open5GSSBIStream stream(OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData())));

    std::optional<admission::Rejection> rejection(controller.admitRequest(*service, admission::Controller::clock::now()));
    std::string detail("The request rate is over the limit of the NF");
    if (rejection && rejection->cause == admission::Cause::NF_SERVICE_CONGESTION_RISK) detail = "The request rate is over the limit of the NF service";
    if (!rejection && controller.limits().hasCountLimit()) {
        const admission::Creation creation(admission::creationOf(message.serviceName(), method,
                                                                 message.resourceComponent(0) ? message.resourceComponent(0) : "",
                                                                 message.resourceComponent(1) != nullptr));
        if (creation != admission::Creation::NONE) {
            admission::Counts held;
            held.userServices = App::self().context()->UserServices.size();
            held.ingestSessions = App::self().context()->allUserDataIngSessions().size();
            held.statusSubscriptions = App::self().context()->userDataIngStatSubscs().size();
            rejection = controller.admitCreation(creation, held);
            detail = (rejection && rejection->cause == admission::Cause::NF_CONGESTION) ? "The NF holds as many resources as its limit"
                                                                                       : "The NF service holds as many resources of this kind as its limit";
        }
    }
    if (rejection) {
        const fiveg_mag_reftools::ProblemCause &cause(admission::problemCause(rejection->cause));
        ogs_info("Turning away %s %s with %d %s", method.c_str(), request.uri(), cause.statusCode(), cause.cause().c_str());
        ogs_assert(true == NfServer::sendOverloadError(stream, cause, components, message, app, std::nullopt, detail, rejection->retryAfter));
        return true;
    }

    static const std::string absent("\x01" "absent");
    const std::string declared(request.headerValue("Content-Length", absent));
    if (admission::contentLengthIncorrect(declared == absent ? std::optional<std::string>() : std::optional<std::string>(declared), request.contentLength())) {
        ogs_error("Content-Length [%s] is not the length of the content [%zu]", declared.c_str(), request.contentLength());
        ogs_assert(true == NfServer::sendError(stream, ProblemCause::INCORRECT_LENGTH, components, message, app, std::nullopt, std::nullopt,
                                               "The Content-Length header field does not give the length of the content"));
        return true;
    }

    /* An unsupported query parameter is rejected for a method that is not safe, and for a safe one as the configuration says.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.9. */
    if (admission::rejectsQueryParameters(method, controller.rejectUnsupportedQueryParameters()) && request.ogsSBIRequest()->http.params) {
        std::vector<std::string> names;
        for (auto hi = ogs_hash_first(request.ogsSBIRequest()->http.params); hi; hi = ogs_hash_next(hi)) {
            names.emplace_back(reinterpret_cast<const char*>(ogs_hash_this_key(hi)));
        }
        std::sort(names.begin(), names.end());
        const std::vector<std::string> unsupported(admission::unsupportedQueryParameters(names));
        if (!unsupported.empty()) {
            std::map<std::string, std::string> invalid_params;
            for (const std::string &name : unsupported) invalid_params.emplace(name, "Unsupported query parameter");
            ogs_error("Unsupported query parameter [%s]", unsupported.front().c_str());
            /* the features that the service supports, as it announced them to the NRF, are listed with the rejection */
            std::optional<fiveg_mag_reftools::CJson> problem_json;
            const ogs_sbi_nf_service_t *nf_service = (ogs_sbi_self() && ogs_sbi_self()->nf_instance)
                    ? ogs_sbi_nf_service_find_by_name(ogs_sbi_self()->nf_instance, OpenAPI_service_name_FromString(const_cast<char*>(message.serviceName()))) : nullptr;
            const std::optional<std::string> features(admission::listedFeatures(nf_service ? nf_service->supported_features : nullptr));
            if (features) {
                problem_json = fiveg_mag_reftools::CJson::newObject();
                problem_json->set("supportedFeatures", fiveg_mag_reftools::CJson::newString(*features));
            }
            ogs_assert(true == NfServer::sendError(stream, ProblemCause::INVALID_QUERY_PARAM, components, message, app, std::nullopt, std::nullopt,
                                                   "The request has a query parameter, and this API has none", problem_json, invalid_params));
            return true;
        }
    }

    return false;
}

void MBSFEventHandler::dispatch(Open5GSFSM &fsm, Open5GSEvent &event)
{
    // Handle Open5GS FSM events here
    /* What the MB-SMF's delivery status of a Broadcast MBS Session gives rise to is known to the Ingest Session, which MBSMFMBSSession does not link. */
    static const bool delivery_status_handled = (MBSMFMBSSession::setDeliveryStatusHandler(&UserDataIngSession::setMBSSessionDeliveryStatus), true);
    (void)delivery_status_handled;
    static const bool tmgi_first_handled = (MBSMFMBSSession::setTmgiAllocatedFirstHandler(&UserDataIngSession::tmgiAllocatedBeforeSession), true);
    static const bool policy_failure_handled = (MBSMFMBSSession::setPolicyFailureHandler(&UserDataIngSession::setMBSSessionPolicyFailure), true);
    (void)tmgi_first_handled;
    (void)policy_failure_handled;
    if (redirect_request(event)) return;
    if (admit_request(event)) return;

    if (UserService::processEvent(event)) return;
    if (UserDataIngStatSubsc::processEvent(event)) return;
    if (UserDataIngSession::processEvent(event)) return;
    if (Nmb2Handler::processEvent(event)) return;
    if (PcfClient::processEvent(event)) return;
    if (MBSMFMBSSession::processEvent(event)) return;
    if (UserServiceAnnChannel::processEvent(event)) return;
    if (mb_smf_sc_process_event(event.ogsEvent())) return;

    ogs_debug("MBSF Event: %s", ogs_event_get_name(event.ogsEvent()));

    switch (event.id()) {
    case OGS_FSM_ENTRY_SIG:
        ogs_info("[%s] MBSF Running", ogs_sbi_self()->nf_instance->id);
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    case OGS_EVENT_SBI_SERVER:
        {
            Open5GSSBIRequest request(event.sbiRequest());
            Open5GSSBIStream stream(OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData())));

            Open5GSSBIMessage message;

            try {
                message.parseHeader(request);
            } catch (std::exception &ex) {
                ogs_error("ogs_sbi_parse_header() failed");
                ogs_assert(true == Open5GSSBIServer::sendError(
                                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                message, "Bad Request", "Cannot parse HTTP message", nullptr));
                break;
            }

            std::string service_name(message.serviceName());
            if (service_name == OpenAPI_service_name_ToString(OpenAPI_service_name_nnrf_nfm)) {
                std::string api_version(message.apiVersion());
                if (api_version != OGS_SBI_API_V1) {
                    ogs_error("Not supported version [%s]", api_version.c_str());
                    ogs_assert(true == Open5GSSBIServer::sendError(stream, message, ProblemCause::INVALID_API,
                                                                   "Not supported version"));
                    break;
                }
                std::string resource(message.resourceComponent(0));
                if (resource == OGS_SBI_RESOURCE_NAME_NF_STATUS_NOTIFY) {
                    std::string method(message.method());
                    if (method == OGS_SBI_HTTP_METHOD_POST) {
                        /* Parsed here rather than before the resource and method are known, so a
                           request this callback does not serve is answered on its own terms instead
                           of on whatever its body happens to contain.

                           parseRequest() throws when the body does not satisfy the schema, and an
                           NRF is free to send one that does not. TS 29.500 V18.10.0 clause 5.2.7.2:
                           “If a received HTTP request contains IEs or query parameters not compliant
                           with the schema defined in the corresponding OpenAPI specification, the NF
                           should reject the request with the appropriate error code, e.g. "400 Bad
                           Request (INVALID_MSG_FORMAT)", even when the failed IEs are defined as
                           optional by the schema.” */
                        try {
                            message.parseRequest(request);
                        } catch (std::exception &ex) {
                            ogs_error("ogs_sbi_parse_request() failed on NRF status notification");
                            ogs_assert(true == Open5GSSBIServer::sendError(
                                            stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, message,
                                            "Bad Request", "Cannot parse NF status notification body",
                                            ProblemCause::INVALID_MSG_FORMAT.cause().c_str()));
                            break;
                        }
                        ogs_nnrf_nfm_handle_nf_status_notify(stream.ogsSBIStream(), message.ogsSBIMessage());
                    } else {
                        ogs_error("Invalid HTTP method [%s]", method.c_str());
                        /* Answered through NfServer so the response carries the Allow header, which
                           Open5GSSBIServer::sendError cannot add: it hands the response to
                           ogs_sbi_server_send_error(), which builds and sends it internally.

                           TS 29.500 V18.10.0 clause 5.2.7.2: “If the NF supports the HTTP method for
                           several resources in the API, but not for the target resource of a given HTTP
                           request, the NF shall reject the request with the HTTP status code "405 Method
                           Not Allowed" and shall include in the response an Allow header field
                           containing the supported method(s) for that resource.”

                           This resource is the NRF's status notification callback, which serves POST
                           and nothing else. */
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 0,
                                        message, App::self().mbsfAppMetadata(), std::nullopt,
                                        "Method Not Allowed", "Invalid HTTP method in NRF status notification",
                                        std::nullopt, std::nullopt, std::nullopt,
                                        std::string(OGS_SBI_HTTP_METHOD_POST)));
                    }
                } else {
                    ogs_error("Invalid resource name [%s]", resource.c_str());
                    ogs_assert(true == Open5GSSBIServer::sendError(stream, message, ProblemCause::RESOURCE_URI_STRUCTURE_NOT_FOUND,
                                                                    "Invalid resource name"));
                }
            } else {
                ogs_error("Invalid API name [%s]", service_name.c_str());
                ogs_assert(true == Open5GSSBIServer::sendError(stream, message, ProblemCause::INVALID_API, "Invalid API name"));
            }
        }
        break;

    case OGS_EVENT_SBI_CLIENT:
        {
            ogs_assert(event.ogsEvent());

            Open5GSSBIResponse response(event.sbiResponse(true));
            Open5GSSBIMessage message;

            try {
                message.parseHeader(response);

            } catch (std::exception &ex) {
                ogs_error("ogs_sbi_parse_response() failed decoding client response");
                break;
            }

            message.resStatus(response.status());

            std::string service_name(message.serviceName());
            if (service_name == OpenAPI_service_name_ToString(OpenAPI_service_name_nnrf_disc)) {
                std::string resource(message.resourceComponent(0));
                if (resource == OGS_SBI_RESOURCE_NAME_NF_INSTANCES) {
                    ogs_sbi_xact_t *sbi_xact = NULL;
                    ogs_pool_id_t sbi_xact_id = 0;

                    /* An NRF answer that cannot be read is handled with the other answers that give no
                       instance below, not by letting the exception leave the event handler. */
                    bool answer_readable = true;
                    try {
                        message.parseResponse(response);
                    } catch (const std::exception &ex) {
                        ogs_error("The NRF's discovery answer cannot be read: %s", ex.what());
                        answer_readable = false;
                    }

                    sbi_xact_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_xact_t*>(event.sbiData()));
                    ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID && sbi_xact_id <= OGS_MAX_POOL_ID);

                    sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                    if (!sbi_xact) {
                          /* CLIENT_WAIT timer could remove SBI transaction
                           * before receiving SBI message */
                          ogs_error("SBI transaction has already been removed [%d]", sbi_xact_id);
                          break;
                    }
                    std::string method(message.method());
                    bool request_in_flight = false;
                    if (method == OGS_SBI_HTTP_METHOD_GET) {
                        if (answer_readable && message.resStatus() == OGS_SBI_HTTP_STATUS_OK)
                        {

                            request_in_flight = mbsf_nnrf_handle_nf_discover(sbi_xact, message.ogsSBIMessage());
                        } else {
                            ogs_error("HTTP response error [%d]", message.resStatus());
                            /* The request waiting for this discovery is answered, not freed in silence. */
                            if (sbi_xact->service_name == OpenAPI_service_name_nmbstf_distsession) {
                                UserDataIngSession::failParkedMbstfRequest(sbi_xact,
                                        std::string("the NRF answered the MBSTF discovery with status ")
                                        + std::to_string(message.resStatus()));
                            } else {
                                /* A request for the MBS Application Session Context is told that there is no instance to send it to. */
                                PcfClient::discoveryFailed(sbi_xact);
                            }
                        }

                    } else {
                          ogs_error("Invalid HTTP method [%s]", method.c_str());
                          ogs_assert_if_reached();
                    }

                    /* A request sent to the instance just discovered keeps its transaction for the response. */
                    if (sbi_xact && !request_in_flight) UserDataIngSession::removeXact(sbi_xact, sbi_xact_id);
                    sbi_xact = NULL;
                }

            } else if (service_name == OpenAPI_service_name_ToString(OpenAPI_service_name_nnrf_nfm)) {
                std::string resource(message.resourceComponent(0));
                message.parseResponse(response);
                if (resource == OGS_SBI_RESOURCE_NAME_NF_INSTANCES) {
                    cJSON *nf_profile;
                    OpenAPI_nf_profile_t *nfprofile;
                    ogs_sbi_nf_instance_t *nf_instance = reinterpret_cast<ogs_sbi_nf_instance_t*>(event.sbiData());

                    ogs_assert(nf_instance);

                    /* a response without an instance id is the NF list (links), parsed by parseResponse() */
                    if (message.resourceComponent(1) && response.contentLength() && response.content()){
                        ogs_debug( "response: %s", response.content());
                        nf_profile = cJSON_Parse(response.content());
                        nfprofile = OpenAPI_nf_profile_parseFromJSON(nf_profile);
                        if (!nfprofile) {
                            ogs_error("No nf_profile");
                        }
                        message.nfProfile(nfprofile);
                        cJSON_Delete(nf_profile);
                    }

                    ogs_assert(OGS_FSM_STATE(&nf_instance->sm));

                    event.sbiMessage(message);
                    ogs_fsm_dispatch(&nf_instance->sm, event.ogsEvent());
                } else if (resource ==  OGS_SBI_RESOURCE_NAME_SUBSCRIPTIONS) {
                    ogs_sbi_subscription_data_t *subscription_data(reinterpret_cast<ogs_sbi_subscription_data_t*>(event.sbiData()));
                    ogs_assert(subscription_data);

                    std::string method(message.method());
                    if (method == OGS_SBI_HTTP_METHOD_POST) {
                        if (message.resStatus() == OGS_SBI_HTTP_STATUS_CREATED ||
                            message.resStatus() == OGS_SBI_HTTP_STATUS_OK) {
                            ogs_nnrf_nfm_handle_nf_status_subscribe(
                                    subscription_data, message.ogsSBIMessage());
                        } else {
                            ogs_error("HTTP response error : %d", message.resStatus());
                        }
                    } else if (method == OGS_SBI_HTTP_METHOD_DELETE) {
                        if (message.resStatus() == OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                            ogs_sbi_subscription_data_remove(subscription_data);
                        } else {
                            ogs_error("HTTP response error : %d", message.resStatus());
                        }
                    } else {
                            ogs_error("Invalid HTTP method [%s]", method.c_str());
                    }
                } else {
                    ogs_error("Invalid resource name [%s]", resource.c_str());
                }
            } else {
                // This generic SBI-client dispatch branch has cases only for OGS_SBI_SERVICE_NAME_NNRF_NFM and
                // NNRF_DISC (see the enclosing if/else chain), but MBSF legitimately calls other services and so
                // receives their responses here too: "nmbsmf-mbssession", MB-SMF's own session service, arrives
                // on Broadcast Context Create and Release. An unexpected service name is therefore logged and
                // ignored, matching the "Invalid resource name" and "Invalid HTTP method" cases just above,
                // rather than reaching ogs_assert_if_reached() and taking the process down.
                ogs_error("Invalid service name [%s]", service_name.c_str());
            }
        }
        break;

    case OGS_EVENT_SBI_TIMER:
        {
            ogs_assert(event.ogsEvent());

            switch(event.timerId()) {
            case OGS_TIMER_NF_INSTANCE_REGISTRATION_INTERVAL:
            case OGS_TIMER_NF_INSTANCE_HEARTBEAT_INTERVAL:
            case OGS_TIMER_NF_INSTANCE_NO_HEARTBEAT:
            case OGS_TIMER_NF_INSTANCE_VALIDITY:
                {
                    ogs_debug("OGS_EVENT_SBI_TIMER [%d]", event.timerId());
                    ogs_sbi_nf_instance_t *nf_instance(reinterpret_cast<ogs_sbi_nf_instance_t*>(event.sbiData()));
                    ogs_assert(nf_instance);
                    ogs_assert(OGS_FSM_STATE(&nf_instance->sm));

                    ogs_sbi_self()->nf_instance->load = App::self().context()->load();

                    ogs_fsm_dispatch(&nf_instance->sm, event.ogsEvent());
                    if (OGS_FSM_CHECK(&nf_instance->sm, ogs_sbi_nf_state_exception))
                        ogs_error("State machine exception [%d]", event.timerId());
                }
                break;

            case OGS_TIMER_SUBSCRIPTION_VALIDITY:
                {
                    ogs_sbi_subscription_data_t *subscription_data(reinterpret_cast<ogs_sbi_subscription_data_t*>(event.sbiData()));
                    ogs_assert(subscription_data);

                    ogs_assert(true ==
                            ogs_nnrf_nfm_send_nf_status_subscribe(
                            ogs_sbi_self()->nf_instance->nf_type,
                            subscription_data->req_nf_instance_id,
                            subscription_data->subscr_cond.nf_type,
                            subscription_data->subscr_cond.service_name));

                    ogs_debug("Subscription validity expired [%s]", subscription_data->id);
                    ogs_sbi_subscription_data_remove(subscription_data);
                }
                break;

            case OGS_TIMER_SBI_CLIENT_WAIT:
                {
                    ogs_sbi_xact_t *sbi_xact = NULL;
                    ogs_pool_id_t sbi_xact_id = 0;

                    sbi_xact_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_xact_t*>(event.sbiData()));
                    ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID && sbi_xact_id <= OGS_MAX_POOL_ID);

                    sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                    if (!sbi_xact) {
                          /* A response and this timer's expiry can be queued in the same poll, and
                             the response frees the transaction before the expiry is handled. The
                             lookup is what tells the two apart; see the AMF's own account of it at
                             subprojects/open5gs/src/amf/amf-sm.c:771. */
                          ogs_error("SBI transaction has already been removed [%d]", sbi_xact_id);
                          break;
                    }

                    /* A request for the MBS Application Session Context that the BSF or the PCF never answered is an answer of none to the context. */
                    if (PcfClient::requestTimedOut(sbi_xact, sbi_xact_id)) break;

                    /* An Nmb2 create that never gets an answer is the MBSF failing to establish the
                       Distribution Session at the MBSTF just as much as a rejected one is. The call
                       filters on the transaction's own request, so transactions for anything else
                       pass through it untouched. */
                    UserDataIngSession::registerDistSessionEstFailure(sbi_xact,
                            "MBSTF did not answer the MBS Distribution Session creation");
                    /* Likewise an Nmb2 update that an MBS User Data Ingest Session update is waiting on. */
                    UserDataIngSession::mbstfRequestTimedOut(sbi_xact);

                    /* A consumer DELETE waits on a stream this transaction does not name:
                       assoc_stream_id still carries the stream the Distribution Session was
                       created on, closed long before any delete, so the assoc_stream path below
                       finds nothing and, until this call, returned having answered nobody. The
                       consumer was then left holding a DELETE that no later event could complete,
                       because the transaction it depended on had just been destroyed. */
                    if (UserDataIngSession::failPendingDeleteRequests(sbi_xact, ProblemCause::UNSPECIFIED_NF_FAILURE,
                                                                      "No response from the downstream NF")) {
                        ogs_error("Cannot receive SBI message");
                        UserDataIngSession::removeXact(sbi_xact);
                        return;
                    }

                    ogs_sbi_stream_t *ogs_stream = reinterpret_cast<ogs_sbi_stream_t*>(ogs_sbi_stream_find_by_id(sbi_xact->assoc_stream_id));
                    if (!ogs_stream) {
                        if (sbi_xact) UserDataIngSession::removeXact(sbi_xact);
                        return;
                     }

                    Open5GSSBIStream stream(sbi_xact->assoc_stream_id);
                    if (sbi_xact) UserDataIngSession::removeXact(sbi_xact);
                    ogs_error("Cannot receive SBI message");
                    if (stream) {
                        /* This timer is the MBSF's own client wait timer, so what expired is the
                           request the MBSF sent downstream, not the request it is answering.
                           TIMED_OUT_REQUEST names the other situation: TS 29.500 V18.10.0
                           table 5.2.7.2-1 defines it as "The request is rejected due a request that
                           has timed out at the HTTP client (see clause 6.11.2)", clause 6.11.2 being
                           the 3gpp-Sbi-Max-Rsp-Time mechanism by which a server learns that its own
                           consumer has already given up. Nothing in that table covers a downstream
                           peer that never answered -- INBOUND_SERVER_ERROR is scoped by clause
                           6.4.2.1 to a 503 or 429 actually received -- which is the case its NOTE 3
                           reserves UNSPECIFIED_NF_FAILURE for. */
                        ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::UNSPECIFIED_NF_FAILURE,
                                                                      "No response from the downstream NF"));
                    }

                }
                break;

            default:
                ogs_error("Unknown timer[%s:%d]", ogs_timer_get_name(event.timerId()), event.timerId());
            }
        }
        break;

    default:
        ogs_error("No handler for event %s", ogs_event_get_name(event.ogsEvent()));
        break;
    }
}

static bool mbsf_nnrf_handle_nf_discover(ogs_sbi_xact_t *xact, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_object_t *sbi_object = NULL;
    OpenAPI_service_name_e service_type = OpenAPI_service_name_NULL;
    ogs_sbi_discovery_option_t *discovery_option = NULL;

    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_search_result_t *SearchResult = NULL;

    ogs_assert(recvmsg);
    ogs_assert(xact);
    sbi_object = xact->sbi_object;
    ogs_assert(sbi_object);
    service_type = xact->service_name;
    ogs_assert(service_type);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_type);
    ogs_assert(target_nf_type);
    requester_nf_type = xact->requester_nf_type;
    ogs_assert(requester_nf_type);

    discovery_option = xact->discovery_option;


    SearchResult = recvmsg->SearchResult;
    if (!SearchResult) {
        ogs_error("No SearchResult");
        if (service_type == OpenAPI_service_name_nmbstf_distsession) {
            UserDataIngSession::failParkedMbstfRequest(xact, "the NRF's discovery answer carries no search result");
        } else {
            PcfClient::discoveryFailed(xact);
        }
        return false;
    }

    ogs_nnrf_disc_handle_nf_discover_search_result(SearchResult);

    nf_instance = ogs_sbi_nf_instance_find_by_discovery_param(
                    target_nf_type, requester_nf_type, discovery_option);
    if (!nf_instance) {
        ogs_error("(NF discover) No [%s:%s]",
                    OpenAPI_service_name_ToString(service_type),
                    OpenAPI_nf_type_ToString(requester_nf_type));
        //return;
    }
    bool xact_consumed = false;
    /* A request for the MBS Application Session Context is sent to the instance of the BSF or the PCF that was found. */
    if (PcfClient::handleDiscover(nf_instance, xact, xact_consumed)) return xact_consumed;
    ogs_expect(true == UserDataIngSession::handleMbstfDiscover(nf_instance, xact, xact_consumed));
    return xact_consumed;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
