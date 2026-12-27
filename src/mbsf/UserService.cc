/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBS User Service class
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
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
#include <stdexcept>
#include <string>

// App header includes
#include "common.hh"
#include "App.hh"
#include "Context.hh"
#include "hash.hh"
#include "MBSFNetworkFunction.hh"
#include "ConditionalRequest.hh"
#include "NfServer.hh"
#include "Open5GSEvent.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIStream.hh"
#include "Open5GSTimer.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSNetworkFunction.hh"
#include "UserServiceDesc.hh"
#include "ServiceNameDescRules.hh"
#include "UserDataIngSession.hh"
#include "openapi/model/MBSUserService.h"
#include "openapi/model/MBSUserServicePatch.h"
#include "UserServicePatch.hh"
#include "openapi/model/CreateReqData.h"
#include "openapi/model/TunnelAddress.h"
#include "openapi/model/MbsServiceType.h"
#include "openapi/model/ServiceNameDescription.h"

#include "openapi/api/IndividualMBSUserServiceDocumentApi-info.h"
#include "TimerFunc.hh"

// Header include for this class
#include "UserService.hh"
#include "UpdateResponseRules.hh"
#include "UserServiceFeatures.hh"
#include "RequestLimitRules.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using reftools::mbsf::CreateReqData;
using reftools::mbsf::ExternalMbsServiceArea;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceType;
using reftools::mbsf::MBSUserService;
using reftools::mbsf::MBSUserServicePatch;
using reftools::mbsf::TunnelAddress;
using reftools::mbsf::ServiceNameDescription;

MBSF_NAMESPACE_START

namespace {
struct LocalRemoveEventData {
    std::string user_service_id;
    ogs_pool_id_t stream_id;
    bool requires_user_service_ann_channel;
};
}

static const NfServer::InterfaceMetadata g_nmbsf_userservice_api_metadata(
    NMBSF_MBS_US_API_NAME,
    NMBSF_MBS_US_API_VERSION
);


static void validate_serv_name_descs(const std::shared_ptr<MBSUserService> &service);

UserService::UserService(CJson &json, bool as_request)
    :m_MBSUserService(std::make_shared<MBSUserService>(json, as_request))
    ,m_userDataIngSessMutex(new std::recursive_mutex)
    ,m_userDataIngSessions()
    ,m_postDeleteEvent(nullptr)
{
    userservicefeat::negotiate(*m_MBSUserService);
    validate_serv_name_descs(m_MBSUserService);

    ogs_uuid_t uuid;

    char id[OGS_UUID_FORMATTED_LENGTH + 1];

    ogs_uuid_get(&uuid);
    ogs_uuid_format(id, &uuid);

    m_generated = std::chrono::system_clock::now();
    m_lastUsed = m_generated;

    std::string json_str(json.serialise());
    m_hash = calculate_hash(std::vector<std::string::value_type>(json_str.begin(), json_str.end()));

    m_UserServiceId = std::string(id);


    //App::self().context()->addUserService(std::string(m_UserServiceId), std::shared_ptr<UserService> UserService)
}

UserService::~UserService()
{
}

CJson UserService::json(bool as_request = false) const
{
    return m_MBSUserService->toJSON(as_request);
}

/* The methods each resource of this API serves, for the Allow header TS 29.500 clause 5.2.7.2
   requires alongside a 405, and for the answer to OPTIONS. TS 29.580 V18.8.0 defines GET and POST on
   the collection, and GET, PUT, PATCH and DELETE on an individual MBS User Service; all are served. */
static std::string user_service_allow_methods(const Open5GSSBIMessage &message)
{
    /* The collection serves GET as well as POST, TS 29.580 V18.8.0 clause 6.1.3.2.3.1 alongside
       6.1.3.2.3.2, and a GET of it answers 200. Leaving GET out told a consumer refused on the
       collection that it could only POST there. */
    return message.resourceComponent(1) ? "GET, PUT, PATCH, DELETE, OPTIONS" : "GET, POST, OPTIONS";
}

/* Refuse a ServiceNameDescription that names nothing.
 *
 * TS 29.580 V18.8.0 clause 6.1.6.2.3, type ServiceNameDescription, NOTE: “At least one of the "servName" attribute and the "servDescrip" attribute shall be included.”
 *
 * Both attributes are optional on their own, so the generated model admits an entry carrying
 * neither, which reaches the service announcement as a language with nothing to say in it.
 */
static void validate_serv_name_descs(const std::shared_ptr<MBSUserService> &service)
{
    if (!service) return;
    const auto &descs = service->getServNameDescs();
    size_t index = 0;
    for (const auto &entry : descs) {
        if (entry && (entry.value()->getServName().has_value() || entry.value()->getServDescrip().has_value())) {
            index++;
            continue;
        }
        throw ModelException("servNameDescs entry must carry at least one of servName and servDescrip",
                             "MBSUserService", std::string("servNameDescs[") + std::to_string(index) + "]",
                             fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
    }
}

static std::string serv_type_of(const std::shared_ptr<MBSUserService> &service)
{
    const std::shared_ptr<MbsServiceType> mbs_service_type = service ? service->getServType() : nullptr;
    return mbs_service_type ? mbs_service_type->getString() : std::string();
}

/* TS 29.500 V19.7.1 cl.5.2.7.2/table 5.2.7.1-1: 413 (Content Too Large) is mandatory for PATCH and POST, with the cause MAX_JSON_SIZE_EXCEEDED of its
 * table 5.2.7.2-1 for a JSON body over the limit of TS 29.501 V19.5.0 cl.6.2, 16 million octets. That is the limit when mbsf.maxRequestBodySize is not
 * configured (RequestLimitRules.hh). Returns true (and has already sent the 413 response) only when the request exceeds it. Does not close the
 * requirement for a body genuinely exceeding the shared open5gs SBI server's own OGS_MAX_SDU_LEN -- see
 * rt-mbs-transport-function.md's own M8 entry for that residual gap, which this repository shares. */
static bool request_too_large(Open5GSSBIRequest &request, Open5GSSBIStream &stream, int path_segments,
                              Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                              const std::optional<NfServer::InterfaceMetadata> &api)
{
    const std::size_t max_size = requestlimit::maximum(App::self().context()->maxRequestBodySize);
    if (request.contentLength() <= max_size) return false;

    std::ostringstream err;
    err << "Request body of " << request.contentLength() << " bytes exceeds the maximum of " << max_size << " bytes";
    ogs_error("%s", err.str().c_str());
    ogs_assert(true == NfServer::sendError(stream, requestlimit::maxJsonSizeExceeded(), path_segments, message,
                                            app_meta, api, std::nullopt, err.str()));
    return true;
}

void UserService::update(CJson &json, bool as_request)
{
    // servType must not change on a PUT (TS 29.580), so the incoming value is compared against the
    // stored one before the object is replaced.
    const std::string old_serv_type(serv_type_of(m_MBSUserService));
    std::shared_ptr<MBSUserService> new_service(new MBSUserService(json, as_request));
    if (!old_serv_type.empty() && serv_type_of(new_service) != old_serv_type) {
        throw ModelException("servType cannot be changed once provisioned", "MBSUserService", "servType",
                              fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
    }
    validate_serv_name_descs(new_service);
    userservicefeat::negotiate(*new_service);
    m_MBSUserService = std::move(new_service);
}


void UserService::modify(CJson &json, bool as_request)
{
    /* The patch names the attributes to change, and only those. TS 29.580 V18.8.0 clause 6.1.2.2:
       “JSON object used in the HTTP PATCH request shall be encoded according to "JSON Merge Patch"
       and shall be signalled by the content type "application/merge-patch+json", as defined in IETF
       RFC 7396 [22].”

       Applied through the generated MBSUserServicePatch type, which carries exactly the attributes
       table 6.1.6.2.4-1 defines as patchable, so an attribute that may not be modified cannot be
       reached from here. servType is deliberately absent from that table, which is the same rule
       update() enforces for a PUT.

       An attribute the patch does not mention is left alone, one it gives as null is removed (RFC 7396), see userservicepatch::removals().
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.1.2.2.2. */
    if (!m_MBSUserService) {
        throw ModelException("No MBS User Service to modify", "MBSUserService", std::string(),
                              fiveg_mag_reftools::ProblemCause::SYSTEM_FAILURE);
    }

    /* TS 29.580 V18.8.0 clause 5.2.2.4.2: “Only the "servType" attribute shall not be updated.”

       MBSUserServicePatch carries no servType, so a patch naming it would otherwise be discarded
       in silence and answered 200, telling the consumer an update it is forbidden to make had
       succeeded. The PUT path refuses the same attempt, and this makes the two agree. */
    if (json.isObject()) {
        for (std::size_t i = 0; i < json.arraySize(); i++) {
            CJson member(json.index(i));
            if (member.key() && std::string(member.key()) == "servType") {
                throw ModelException("servType cannot be changed once provisioned", "MBSUserService", "servType",
                                      fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
            }
        }
    }

    /* An attribute that the patch gives as null is removed, which the type of the patch below does not see, and a required one cannot be: that is refused
       here, before the patch changes anything. */
    const std::set<std::string> removed(userservicepatch::removals(json));

    MBSUserServicePatch patch(json, as_request);

    if (patch.getExtServiceIds().has_value()) m_MBSUserService->setExtServiceIds(patch.getExtServiceIds().value());
    if (patch.getServClass().has_value()) m_MBSUserService->setServClass(patch.getServClass().value());
    if (patch.getServAnnModes().has_value()) m_MBSUserService->setServAnnModes(patch.getServAnnModes().value());
    if (patch.getServNameDescs().has_value()) m_MBSUserService->setServNameDescs(patch.getServNameDescs().value());
    if (patch.getMainServLang().has_value()) m_MBSUserService->setMainServLang(patch.getMainServLang().value());

    validate_serv_name_descs(m_MBSUserService);

    userservicepatch::remove(*m_MBSUserService, removed);
}

const std::shared_ptr<UserService> &UserService::find(const std::string &id)
{
    const std::map<std::string, std::shared_ptr<UserService> > &UserServices = App::self().context()->UserServices;
    auto it = UserServices.find(id);
    if (it == UserServices.end() || it->second->m_postDeleteEvent) { // doesn't exist or is in the process of being deleted
        throw std::out_of_range(std::format("MBS User Service [{}] not found", id));
    }
    return it->second;
}

const std::string &UserService::getMBSUserServiceType() const
{
    const std::shared_ptr< MbsServiceType > mbs_service_type = m_MBSUserService ? m_MBSUserService->getServType():nullptr;
    if (!mbs_service_type)
    {
        static const std::string empty_string{};
        return empty_string;
    }
    return mbs_service_type->getString();

}

std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription>> UserService::UserServiceDescriptionDescs()
{
    std::list<std::shared_ptr< UserServiceDesc::serviceNameLanguageDescription > > user_service_description_descs = std::list<std::shared_ptr< UserServiceDesc::serviceNameLanguageDescription > >();
    const auto &service_name_descriptions = m_MBSUserService->getServNameDescs();
    for (const auto &service_name_description : service_name_descriptions) {
        if (service_name_description.has_value()) {
            std::shared_ptr< ServiceNameDescription > service_name_desc = service_name_description.value();
            // An entry may give servName only or servDescrip only, so the one that is given stands for both in the announcement.
            // Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.7.
            const servicenamedesc::Entry entry{service_name_desc->getServName(), service_name_desc->getServDescrip()};
            const auto announced = servicenamedesc::announcedDescription(entry);
            if (!announced.has_value()) continue;
            std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> desc(new UserServiceDesc::serviceNameLanguageDescription(announced.value(), service_name_desc->getLanguage()));
            user_service_description_descs.push_back(std::move(desc));
        }
    }
    return user_service_description_descs;
}

std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription>> UserService::UserServiceDescriptionNames()
{
    std::list<std::shared_ptr< UserServiceDesc::serviceNameLanguageDescription > > user_service_description_names = std::list<std::shared_ptr< UserServiceDesc::serviceNameLanguageDescription > >();
    const auto &service_name_descriptions = m_MBSUserService->getServNameDescs();
    for (const auto &service_name_description : service_name_descriptions) {
        if (service_name_description.has_value()) {
            std::shared_ptr< ServiceNameDescription > service_name_desc = service_name_description.value();
            const servicenamedesc::Entry entry{service_name_desc->getServName(), service_name_desc->getServDescrip()};
            const auto announced = servicenamedesc::announcedName(entry);
            if (!announced.has_value()) continue;
            std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> name(new UserServiceDesc::serviceNameLanguageDescription(announced.value(), service_name_desc->getLanguage()));
            user_service_description_names.push_back(std::move(name));
        }
    }
    return user_service_description_names;
}


bool UserService::processEvent(Open5GSEvent &event)
{

    const NfServer::InterfaceMetadata &nmbsf_mbs_userservice_api = g_nmbsf_userservice_api_metadata;
    const NfServer::AppMetadata &app_meta = App::self().mbsfAppMetadata();

    switch (event.id()) {
    case OGS_EVENT_SBI_SERVER:
        {
            Open5GSSBIRequest request(event.sbiRequest());
            ogs_assert(request);
            Open5GSSBIMessage message;

            ogs_pool_id_t stream_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData()));
            Open5GSSBIStream stream(stream_id);

            Open5GSSBIServer server(stream.server());

            std::optional<NfServer::InterfaceMetadata> api(std::nullopt);

            try {
                message.parseHeader(request);
            } catch (std::exception &ex) {
                /* Passed on, not consumed. This handler cannot answer a request whose URI it
                   could not parse, and claiming the event would leave the stream with no response
                   at all. MBSFEventHandler answers it, as it does for the sibling handlers, which
                   all return false here. */
                ogs_error("Failed to parse request headers");
                return false;
            }

            std::string service_name(message.serviceName());
            std::string resource0(message.resourceComponent(0));
            ogs_debug("OGS_EVENT_SBI_SERVER: service=%s, component[0]=%s", service_name.c_str(), resource0.c_str());
            if (service_name == "nmbsf-mbs-us") {
                api.emplace(nmbsf_mbs_userservice_api);
            } else {
                return false;
            }

            if (api.value() == nmbsf_mbs_userservice_api) {
                /******** nmbsf-mbs-us ********/

                std::string api_version(message.apiVersion());
                if (api_version != OGS_SBI_API_V1) {
                    ogs_error("Unsupported API version [%s]", api_version.c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta,
                                                           api, "Unsupported API version"));

                    return true;
                }

                if (resource0 == "mbs-user-services") {
                    std::string method(message.method());
                    const char *ptr_resource1 = message.resourceComponent(1);

                    /* A method no resource of this API serves is not a wrong method for this resource,
                       it is one the NF does not recognise at all, and has its own answer.

                       TS 29.500 V18.10.0 clause 5.2.7.2: “A request using an HTTP method which is not supported by any resource of a given 5GC SBI API shall be rejected with the HTTP status code "501 Not Implemented".”

                       The same clause's NOTE 1 says no cause attribute is needed, the status carrying
                       enough on its own. Checked before the dispatch below so a HEAD or a TRACE does
                       not fall through it to a 405, which would claim the method is merely wrong here. */
                    if (method != OGS_SBI_HTTP_METHOD_POST && method != OGS_SBI_HTTP_METHOD_GET &&
                        method != OGS_SBI_HTTP_METHOD_PUT && method != OGS_SBI_HTTP_METHOD_PATCH &&
                        method != OGS_SBI_HTTP_METHOD_DELETE && method != OGS_SBI_HTTP_METHOD_OPTIONS) {
                        ogs_error("Method [%s] is not supported by any resource of this API", method.c_str());
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_IMPLEMENTED, 0, message,
                                                               app_meta, api, "Not Implemented",
                                                               "Method not supported by any resource of this API"));
                        return true;
                    }

                    /* The resource is decided once, here, before any method branch runs. Previously each
                       branch tested the path components itself, so a path with a component after the
                       identifier was answered by whichever branch it happened to land in rather than
                       centrally. TS 29.580 defines only the collection and an individual MBS User
                       Service, so anything deeper names no resource, which clause 5.2.7.2 of
                       TS 29.500 answers 404 (quoted at the DELETE fallback below). */
                    if (UserService::route(ptr_resource1, message.resourceComponent(2)) ==
                            UserService::Route::NoSuchResource) {
                        std::ostringstream err;
                        err << "No such resource [" << message.uri() << "]";
                        ogs_error("%s", err.str().c_str());
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 1, message,
                                                               app_meta, api, "Not Found", err.str()));
                        return true;
                    }

                    /* OPTIONS is answered at whichever level was addressed, so a consumer can discover
                       what a resource serves instead of probing it. 204 with an Allow header and no
                       body, the shape the transport function already uses for the same purpose. */
                    if (method == OGS_SBI_HTTP_METHOD_OPTIONS) {
                        /* An identifier that names no MBS User Service is no resource, so 404, as the
                           other methods answer it; only an existing one has methods to list. */
                        if (ptr_resource1) {
                            try {
                                UserService::find(ptr_resource1);
                            } catch (const std::out_of_range &) {
                                std::ostringstream err;
                                err << "No such MBS User Service [" << ptr_resource1 << "]";
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 1, message,
                                                                       app_meta, api, "Not Found", err.str()));
                                return true;
                            }
                        }
                        std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(
                                        std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0,
                                        user_service_allow_methods(message), api, app_meta));
                        ogs_assert(response);
                        NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                        ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        return true;
                    }
                    // Matches only a POST with no resource1, mbs-user-services being a collection endpoint. Matching
                    // the prefix regardless of what follows would parse a request meant for a sub-resource, a
                    // misrouted "/mbs-user-services/{id}/ingest-sessions" say, as a new MBSUserService creation body.
                    // That body lacks fields MBSUserService requires, such as extServiceIds, and
                    // checkAndSetUserServiceAnnouncementChannel() below constructs a raw MBSUserService from it with
                    // no try/catch, so the ModelException would end the process.
                    if (method == OGS_SBI_HTTP_METHOD_POST && !ptr_resource1) {
                        ogs_debug("POST response: status = %i", message.resStatus());
                        std::shared_ptr<UserService> user_service;
                        ogs_debug("Request body: %s", request.content());
                        //ogs_debug("Request " OGS_SBI_CONTENT_TYPE ": %s", request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()).c_str());
                        /* A body in a coding this NF cannot decode is refused before it is read, so the
                           encoded octets never reach the JSON parser and get blamed on the document. */
                        if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return true;
                        if (request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()) != "application/json") {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE,
                                                                   3, message, app_meta, api, "Unsupported Media Type",
                                                                   "Expected content type: application/json"));
                            return true;
                        }
                        if (request_too_large(request, stream, 3, message, app_meta, api)) return true;

                        CJson mbs_user_service(CJson::Null);
                        try {
                            mbs_user_service = CJson::parse(request.content());
                        } catch (std::exception &ex) {
                            static const char *err = "Unable to parse MBSF User Service as JSON.";
                            ogs_error("%s", err);
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Service", err));
                            return true;
                        }

                        // checkAndSetUserServiceAnnouncementChannel() constructs a raw MBSUserService straight from the
                        // request body, throwing fiveg_mag_reftools::ModelException on any missing required field such as
                        // extServiceIds, and catches nothing itself. Caught here so a malformed client body is answered
                        // 400 Bad Request; uncaught it would reach std::terminate() and end the process.
                        try {
                            if(!checkAndSetUserServiceAnnouncementChannel(mbs_user_service, true)) {
                                static const char *err = "MBSF cannot handle User Service Announcement channel without local configuration.";
                                ogs_error("%s", err);
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                        app_meta, api, "Bad MBSF User Service", err));
                                return true;
                            }
                        } catch (ModelException &ex) {
                            if (ex.cause) {
                                ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 1, message, app_meta,
                                                api, "Mandatory information element missing", ex.what()));
                            } else {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                              app_meta, api, "Mandatory information element missing", ex.what()));
                            }
                            return true;
                        } catch (const std::exception &ex) {
                            // An exception of unknown type does not establish that the client was at fault, so it must
                            // not be answered 400. ModelException, which does mean a malformed body, is caught above.
                            ogs_error("Failed to create MBS User Service: %s", ex.what());
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR, 1,
                                                                    message, app_meta, api,
                                                                    "Problem creating MBS User Service", ex.what()));
                            return true;
                        }

                        {
                            std::string txt(mbs_user_service.serialise());
                            ogs_debug("Request Parsed JSON: %s", txt.c_str());
                        }

                        try {
                            user_service.reset(new UserService(mbs_user_service, true));
                        } catch (ModelException &ex) {
                            /* A body that fails validation: the client's fault, as for the parse above. */
                            ogs_error("Invalid MBS User Service: %s", ex.what());
                            if (ex.cause) {
                                ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 1, message, app_meta,
                                                                        api, "Bad Request", ex.what()));
                            } else {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                        app_meta, api, "Bad Request", ex.what()));
                            }
                            return true;
                        } catch (std::exception &err) {
                            /* Not established to be the client's fault, so not a 400; see the catch above. */
                            ogs_error("Failed to create MBS User Service: %s", err.what());
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR, 1,
                                                                    message, app_meta, api,
                                                                    "Problem creating MBS User Service", err.what()));
                            return true;
                        }

                        App::self().context()->addUserService(user_service);

                        CJson mbs_user_service_json(user_service->json(false));
                        std::string body(mbs_user_service_json.serialise());
                        ogs_debug("Response Parsed JSON: %s", body.c_str());
                        /* The absolute URI of the created resource, not a path. TS 29.580 V18.8.0
                           requires the response to include “an HTTP Location header field containing
                           the URI of the created resource”, and TS 29.500 V18.10.0 has a consumer
                           take the apiRoot from that header for subsequent requests sent through an
                           SCP, which a path alone cannot supply.

                           Falls back to the path if the server cannot be identified, which is worse
                           but is what was sent before, rather than sending no Location at all. */
                        std::string location(NfServer::resourceUri(stream, message,
                                                {std::string(message.resourceComponent(0)),
                                                 user_service->userServiceId()}));
                        if (location.empty()) {
                            std::ostringstream fallback;
                            fallback << request.uri() << "/" << user_service->userServiceId();
                            location = fallback.str();
                            ogs_warn("Could not determine this server's own URI; the Location header "
                                     "carries a path with no apiRoot");
                        }
                        std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(location,
                                                                                    body.empty()?nullptr:"application/json",
                                                                                    user_service->generated(),
                                                                                    user_service->hash().c_str(),
                                                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                                                    std::nullopt/*nullptr*/, api, app_meta));
                        ogs_assert(response);
                        NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_CREATED);
                        ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        return true;
                    } else if (method == OGS_SBI_HTTP_METHOD_GET) {
                        /* TS 29.500 V18.10.0 table 5.2.7.1-1 marks 406 mandatory for GET. This response is always
                           application/json, so a client whose Accept header cannot take that is answered 406 rather
                           than sent a body it did not ask for. */
                        std::optional<std::string> accept_hdr;
                        if (message.accept()) accept_hdr = message.accept();
                        if (!NfServer::acceptsMediaType(accept_hdr, "application/json")) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_ACCEPTABLE, 1, message,
                                                                    app_meta, api, "Not Acceptable",
                                                                    "This resource is only available as application/json"));
                            return true;
                        }
                        if (!ptr_resource1) {
                            /* TS 29.580 V18.8.0 clause 6.1.3.2.3.1: “The GET method allows an NF service consumer (e.g. AF, NEF) to retrieve all the active MBS User Service(s) managed by the MBSF.”

                               Table 6.1.3.2.3.1-3 gives the 200 response body as array(MBSUserService)
                               with cardinality 0..N, so an empty array is the answer when none is
                               active, not a 404.

                               Review on 5G-MAG/rt-mbs-function#49 asked for 405 on a GET, PUT, PATCH
                               or DELETE to this collection. The clause above defines GET on it, so GET
                               is served here; PUT, PATCH and DELETE are defined only on the individual
                               resource and keep their 405.

                               A service being torn down is no longer active, so it is left out, which
                               is the test find() already applies when resolving one by identifier. */
                            CJson user_services(CJson::newArray());
                            for (const auto &entry : App::self().context()->UserServices) {
                                const std::shared_ptr<UserService> &user_serv = entry.second;
                                if (!user_serv || user_serv->m_postDeleteEvent) continue;
                                user_services.append(user_serv->json(false));
                            }
                            std::string body(user_services.serialise());
                            ogs_debug("MBS User Services collection: %s", body.c_str());
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt,
                                                    "application/json", std::nullopt, std::nullopt,
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_OK);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;
                        }
                        std::string user_service_id(ptr_resource1);
                        try {
                            int response_code = 200;

                            std::shared_ptr<UserService> user_serv = UserService::find(user_service_id);

                            /* RFC 9110 section 13.1.2 requires a matching If-None-Match on a safe
                               method to be answered 304 rather than with the representation, and
                               section 13.1.1 requires a failing If-Match not to perform the method
                               at all. Both were ignored here. */
                            switch (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                          request.headerValue("If-None-Match", std::string()),
                                                          user_serv->hash(), true)) {
                            case Precondition::NotModified: {
                                std::shared_ptr<Open5GSSBIResponse> nm(NfServer::newResponse(std::nullopt,
                                                        std::nullopt, user_serv->generated(),
                                                        user_serv->hash().c_str(),
                                                        App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                        std::nullopt, api, app_meta));
                                ogs_assert(nm);
                                NfServer::populateResponse(nm, "", 304); // open5gs defines no constant for 304
                                ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *nm));
                                return true;
                            }
                            case Precondition::PreconditionFailed:
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 1, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The If-Match entity-tag does not match this resource"));
                                return true;
                            case Precondition::Proceed:
                                break;
                            }

                            CJson user_service_json(user_serv->json(false));
                            std::string body(user_service_json.serialise());
                            ogs_debug("Parsed JSON: %s", body.c_str());
                            std::ostringstream location;
                            location << request.uri() << "/" << user_serv->userServiceId();
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri())/*location.str()*/,
                                                    body.empty()?nullptr:"application/json",
                                                    user_serv->generated(),
                                                    user_serv->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt/*nullptr*/, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateResponse(response, body, response_code);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {
                            std::ostringstream err;
                            err << "User Service [" << user_service_id << "] does not exist.";
                            ogs_error("%s", err.str().c_str());

                            static const std::string param("{UserServiceId}");
                            std::ostringstream reason;
                            reason << "Invalid MBS UserService identifier [" << user_service_id << "]";
                            std::map<std::string, std::string> invalid_params(
                                                                        NfServer::makeInvalidParams(param, reason.str()));

                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                                    app_meta, api, "MBSF User Service not found",
                                                                    err.str(), std::nullopt, invalid_params));
                        }
                        return true;

                    } else if (method == OGS_SBI_HTTP_METHOD_PUT) {
                        const char *ptr_resource2 = message.resourceComponent(2);
                        if (!ptr_resource1 && !ptr_resource2) {
                            /* PUT names the collection, which does not serve it. The resource exists,
                               so this is 405 with the methods it does serve, not 400. Review on
                               5G-MAG/rt-mbs-function#49: “A GET, PUT, PATCH or DELETE to
                               "/mbs-user-services" should also result in a 405 Method Not Allowed
                               response.” */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "PUT is not served on the MBS User Services collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    user_service_allow_methods(message)));
                            return true;
                        }
                        std::string user_service_id(ptr_resource1);
                        std::shared_ptr<UserService> user_service;
                        /* The target resource is resolved before anything looks at the body. Where it
                           does not exist the answer is 404 whatever the body contains, and PUT on this
                           resource cannot create one, so nothing a body could say would change it.
                           TS 29.500 V18.10.0 clause 5.2.7.2: “If the specified target resource does
                           not exist, the NF shall reject the HTTP method with the HTTP status code
                           "404 Not Found".” */
                        try {
                            user_service = UserService::find(user_service_id);
                        } catch (const std::out_of_range &e) {
                            std::ostringstream err;
                            err << "User Service [" << user_service_id << "] does not exist.";
                            ogs_error("%s", err.str().c_str());
                            std::ostringstream reason;
                            reason << "Invalid MBS User Service identifier [" << user_service_id << "]";
                            std::map<std::string, std::string> invalid_params(
                                            NfServer::makeInvalidParams(std::string("{mbsUserServId}"), reason.str()));
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                                    app_meta, api, "MBS User Service not found",
                                                                    err.str(), std::nullopt, invalid_params));
                            return true;
                        }

                         /* A body in a coding this NF cannot decode is refused before it is read, so the
                            encoded octets never reach the JSON parser and get blamed on the document. */
                         if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return true;
                         if (request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()) != "application/json") {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE,
                                                                   3, message, app_meta, api, "Unsupported Media Type",
                                                                   "Expected content type: application/json"));
                            return true;
                        }
                        if (request_too_large(request, stream, 3, message, app_meta, api)) return true;

                        CJson mbs_user_service(CJson::Null);
                        try {
                            mbs_user_service = CJson::parse(request.content());
                        } catch (std::exception &ex) {
                            static const char *err = "Unable to parse MBSF User Service as JSON.";
                            ogs_error("%s", err);
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Service", err));
                            return true;
                        }

                        {
                            std::string txt(mbs_user_service.serialise());
                            ogs_debug("Request Parsed JSON: %s", txt.c_str());
                        }

                        try {
                            int response_code = 200;

                            /* A failing If-Match must stop the update before it happens. This is the
                               case that matters most: without it a consumer using the entity-tag for
                               optimistic concurrency has its precondition ignored and overwrites a
                               change it never saw, with a 200 saying the update succeeded.

                               RFC 9110 section 13.1.1: “An origin server that evaluates an If-Match
                               condition MUST NOT perform the requested method if the condition
                               evaluates to false.” */
                            if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                      request.headerValue("If-None-Match", std::string()),
                                                      user_service->hash(), false)
                                    != Precondition::Proceed) {
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 1, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The entity-tag condition on this request does not hold"));
                                return true;
                            }

                            bool current_user_services_requires_ann = user_service->requiresUserServiceAnnouncement();
                            user_service->update(mbs_user_service, true);
                            bool new_user_service_requires_ann = user_service->requiresUserServiceAnnouncement();
                            App::self().context()->updateAnnChannelCounter(new_user_service_requires_ann, current_user_services_requires_ann);
                            CJson user_service_json(user_service->json(false));
                            std::string body(user_service_json.serialise());
                            ogs_debug("Parsed JSON: %s", body.c_str());
                            std::ostringstream location;
                            location << request.uri() << "/" << user_service->userServiceId();
                            /* The update succeeded, and is answered with the representation or with no content, as configured or asked for. */
                            const updateresponse::Answer answer(updateresponse::answer(App::self().context()->updateResponseStyle, request.headerValue("Prefer", std::string()),
                                                                                       response_code, false));
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri())/*location.str()*/,
                                                    (body.empty() || !answer.withContent) ? std::optional<std::string>() : std::optional<std::string>("application/json"),
                                                    user_service->generated(),
                                                    user_service->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt/*nullptr*/, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateUpdateResponse(response, body, answer);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {
                            std::ostringstream err;
                            err << "User Service [" << user_service_id << "] does not exist.";
                            ogs_error("%s", err.str().c_str());

                            static const std::string param("{mbsUserServId}");
                            std::ostringstream reason;
                            reason << "Invalid MBS User Service identifier [" << user_service_id << "]";
                            std::map<std::string, std::string> invalid_params(
                                                                        NfServer::makeInvalidParams(param, reason.str()));

                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                                    app_meta, api, "MBS User Service not found",
                                                                    err.str(), std::nullopt, invalid_params));
                        } catch (ModelException &ex) {
                            if (ex.cause) {
                                ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 2, message, app_meta,
                                                api, "Mandatory information element missing", ex.what()));
                            } else {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 2, message,
                                              app_meta, api, "Mandatory information element missing", ex.what()));
                            }
                        }

                        return true;

                    } else if (method == OGS_SBI_HTTP_METHOD_PATCH) {
                        /* TS 29.580 V18.8.0 table 6.1.3.1-1 gives the Individual MBS User Service a
                           PATCH, "Request the modification of an existing MBS User Service managed by
                           the MBSF.", and table 6.1.3.3.3.3-3 gives the response as MBSUserService
                           with 200 OK. Review on 5G-MAG/rt-mbs-function#49 lists it among the methods
                           that resource serves. */
                        if (!ptr_resource1) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "PATCH is not served on the MBS User Services collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    user_service_allow_methods(message)));
                            return true;
                        }

                        /* TS 29.580 V18.8.0 clause 6.1.2.2 requires the merge patch media type, and
                           TS 29.500 V18.10.0 answers a content format it does not support with 415. */
                        /* A body in a coding this NF cannot decode is refused before it is read, so the
                           encoded octets never reach the JSON parser and get blamed on the document. */
                        if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return true;
                        /* Answers 415 naming the patch document this NF applies, which clause
                           5.2.7.2 requires on this refusal. */
                        if (NfServer::refuseUnsupportedPatchDocument(request, stream, 3, message, app_meta, api)) return true;

                        std::string user_service_id(ptr_resource1);
                        try {
                            std::shared_ptr<UserService> user_service = UserService::find(user_service_id);

                            if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                      request.headerValue("If-None-Match", std::string()),
                                                      user_service->hash(), false) != Precondition::Proceed) {
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 1, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The entity-tag condition on this request does not hold"));
                                return true;
                            }

                            bool was_requiring_ann = user_service->requiresUserServiceAnnouncement();
                            CJson patch_json(CJson::parse(request.content()));
                            user_service->modify(patch_json, true);
                            bool now_requiring_ann = user_service->requiresUserServiceAnnouncement();
                            App::self().context()->updateAnnChannelCounter(now_requiring_ann, was_requiring_ann);

                            CJson user_service_json(user_service->json(false));
                            std::string body(user_service_json.serialise());
                            const updateresponse::Answer answer(updateresponse::answer(App::self().context()->updateResponseStyle, request.headerValue("Prefer", std::string()),
                                                                                       OGS_SBI_HTTP_STATUS_OK, false));
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri()),
                                                    (body.empty() || !answer.withContent) ? std::optional<std::string>() : std::optional<std::string>("application/json"),
                                                    user_service->generated(), user_service->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateUpdateResponse(response, body, answer);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {
                            std::ostringstream err;
                            err << "MBS User Service [" << user_service_id << "] does not exist.";
                            ogs_error("%s", err.str().c_str());
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                                    app_meta, api, "MBSF User Service not found", err.str()));
                        } catch (ModelException &ex) {
                            if (ex.cause) {
                                ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 2, message, app_meta,
                                                api, "Unable to apply the MBS User Service patch", ex.what()));
                            } else {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 2,
                                                message, app_meta, api,
                                                "Unable to apply the MBS User Service patch", ex.what()));
                            }
                        }
                        return true;

                    } else if (method == OGS_SBI_HTTP_METHOD_DELETE) {
                        if (!message.resourceComponent(1)) {
                            /* DELETE names the collection, which does not serve it. Answered 404
                               before, which says the resource does not exist; it does, and only the
                               method is wrong. Review on 5G-MAG/rt-mbs-function#49: “A GET, PUT, PATCH
                               or DELETE to "/mbs-user-services" should also result in a 405 Method Not
                               Allowed response.” */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "DELETE is not served on the MBS User Services collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    user_service_allow_methods(message)));
                            return true;
                        }
                        if (message.resourceComponent(1) && !message.resourceComponent(2)) {
                            std::string user_service_id(message.resourceComponent(1));

                            auto &mbs_user_service = App::self().context()->findUserService(user_service_id);
                            if (mbs_user_service && !mbs_user_service->m_postDeleteEvent) {
                                // New delete request, trigger clean up of UserService and UserDataIngestSessions
                                ogs_event_t *post_delete_event = reinterpret_cast<ogs_event_t*>(ogs_calloc(1, sizeof(*post_delete_event)));
                                post_delete_event->id = LOCAL_REMOVE_EVENT;
                                bool requires_user_service_ann_channel = mbs_user_service->requiresUserServiceAnnouncement();
                                post_delete_event->sbi.data = new LocalRemoveEventData{user_service_id, stream_id, requires_user_service_ann_channel};
                                mbs_user_service->remove(std::make_shared<Open5GSEvent>(post_delete_event));
                            } else {
                                // No such MBS User Service or already in the process of deleting, return 404
                                std::ostringstream err;
                                err << "MBS Session [" << user_service_id << "] does not exist.";
                                ogs_error("%s", err.str().c_str());

                                static const std::string param("{userServiceId}");
                                std::ostringstream reason;
                                reason << "Invalid MBS User Service identifier [" << user_service_id << "]";
                                std::map<std::string, std::string> invalid_params(
                                                                        NfServer::makeInvalidParams(param, reason.str()));

                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                        app_meta, api, "MBS User Service not found", err.str(),
                                                        std::nullopt, invalid_params));
                            }
                            return true;
                        }
                        // A malformed DELETE path, missing {mbsUserServId} or carrying an extra segment, names no
                        // resource. TS 29.500 V18.10.0 clause 5.2.7.2: “If the specified target resource does not exist, the NF shall reject the HTTP method with the HTTP status code "404 Not Found".”
                        // Without this fallback such a request falls through the whole if/else chain with no response
                        // sent at all.
                        {
                            std::ostringstream err;
                            err << "Invalid resource [" << message.uri() << "]";
                            ogs_error("%s", err.str().c_str());
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 1, message,
                                                                    app_meta, api, "Not Found", err.str()));
                        }
                        return true;
                    } else {
                        std::ostringstream err;

                        err << "Invalid method [" << message.method() << "] for " << message.serviceName() << "/"
                                << message.apiVersion() << "/" << message.resourceComponent(0);
                        ogs_error("%s", err.str().c_str());
                        // The resource exists, this method is not one it serves. TS 29.500 V18.10.0 clause 5.2.7.2:
                        // “If the NF supports the HTTP method for several resources in the API, but not for the target resource of a given HTTP request, the NF shall reject the request with the HTTP status code "405 Method Not Allowed" and shall include in the response an Allow header field containing the supported method(s) for that resource.”
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1, message,
                                                                app_meta, api, "Method Not Allowed", err.str(),
                                                                std::nullopt, std::nullopt, std::nullopt,
                                                                user_service_allow_methods(message)));
                        return true;
                    }
                } else {
                    // An unrecognised first path component names no resource in this API, which clause 5.2.7.2 of
                    // TS 29.500 answers 404 rather than 400; see the quotation at the DELETE fallback below.
                    std::ostringstream err;
                    err << "Unknown object type \"" << message.resourceComponent(0) << "\" in MBSF Distribution Session";
                    ogs_error("%s", err.str().c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 1, message, app_meta,
                                                            api, "Not Found", err.str()));
                    return true;
                }
            } else {
                static const char *err = "Missing service name from URL path";
                ogs_error("%s", err);
                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta, std::nullopt,
                                                "Missing service name", err));
            }
            return true;
        }
        case UserService::LOCAL_REMOVE_EVENT:
        {
            LocalRemoveEventData *local_remove_data = reinterpret_cast<LocalRemoveEventData*>(event.sbiData());
            if(local_remove_data->requires_user_service_ann_channel) App::self().context()->decAnnChannelCounter();

            App::self().context()->deleteUserService(local_remove_data->user_service_id);
            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, nmbsf_mbs_userservice_api, app_meta));
            NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
            Open5GSSBIStream stream(local_remove_data->stream_id);
            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
            delete local_remove_data;
            return true;
        }
        default:
            break;
    }
    return false;
}

void UserService::remove(const std::shared_ptr<Open5GSEvent> &post_action_event)
{
    if (m_postDeleteEvent) throw std::runtime_error(std::format("Attempt to remove UserService {} when already removing the UserService", m_UserServiceId));
    m_postDeleteEvent = post_action_event;
    removeAllUserDataIngSessions();
}

void UserService::addUserDataIngSession(const std::shared_ptr<UserDataIngSession> &session)
{
    if (!session) return;
    auto mbs_user_data_ing_session = session->getMBSUserIngSession();
    if (ogs_unlikely(mbs_user_data_ing_session->getMbsUserServId() != m_UserServiceId)) {
        throw std::runtime_error(std::format("Attempt to add UserDataIngSession for MBSUserService {} to MBSUserService {}",
                                             mbs_user_data_ing_session->getMbsUserServId(), m_UserServiceId));
    }
    std::shared_ptr<UserDataIngSession> map_session(session);
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    m_userDataIngSessions.insert(std::make_pair<std::string, std::shared_ptr<UserDataIngSession> >(std::string(map_session->userDataIngSessionId()), std::move(map_session)));
    /* The MBS Session IDs of the session's Distribution Sessions are not registered here. Each is registered
       by UserDataIngSession::addToDistributionSessionInfos() when its Distribution Session is built, and
       released with it. Registering them all on attachment held an ID for a Distribution Session that was
       never built, which nothing released, so correcting a refused request and sending it again was refused
       as "already used". */
}

void UserService::deleteUserDataIngSession(const std::string &userIngSessionId)
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    auto it = m_userDataIngSessions.find(userIngSessionId);
    if (it != m_userDataIngSessions.end()) {
        m_userDataIngSessions.erase(it);
        if (m_postDeleteEvent && m_userDataIngSessions.empty()) {
            App::self().queuePush(m_postDeleteEvent);
            m_postDeleteEvent.reset();
        }
    } else {
        throw std::out_of_range("MBSF: User Ingest Session to be deleted is not found");
    }
}

void UserService::removeUserDataIngSession(const std::string &userIngSessionId)
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    auto it = m_userDataIngSessions.find(userIngSessionId);
    if (it != m_userDataIngSessions.end()) {
        it->second->requestRemoval();
        it->second->sendMbstfDelRequestsAfterDeactivation();
    } else {
        throw std::out_of_range("MBSF: User Ingest Session to be removed is not found");
    }
}

void UserService::removeAllUserDataIngSessions()
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    if (m_userDataIngSessions.empty()) {
        if (m_postDeleteEvent) {
            App::self().queuePush(m_postDeleteEvent);
            m_postDeleteEvent.reset();
        }
    } else {
        /* A session with nothing registered to tear down will never report a completion, so it is removed
           here, after the loop because removing it changes the map being walked. */
        std::vector<std::string> nothing_to_tear_down;
        for (auto &[user_data_ing_sess_id, user_data_ing_sess] : m_userDataIngSessions) {
            user_data_ing_sess->requestRemoval();
            /* The ACTIVE Distribution Sessions are deactivated before they are released.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            if (user_data_ing_sess->sendMbstfDelRequestsAfterDeactivation() == 0) nothing_to_tear_down.push_back(user_data_ing_sess_id);
        }
        for (const auto &id : nothing_to_tear_down) {
            App::self().context()->deleteUserDataIngSession(id);
        }
    }
}

const std::shared_ptr<UserDataIngSession> &UserService::findUserDataIngSession(const std::string &id) const
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    auto it = m_userDataIngSessions.find(id);
    if (it != m_userDataIngSessions.end()) {
        return it->second;
    }
    static const std::shared_ptr<UserDataIngSession> null_udis(nullptr);
    return null_udis;
}

std::vector<std::shared_ptr<UserDataIngSession>> UserService::userDataIngSessions() const
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    std::vector<std::shared_ptr<UserDataIngSession>> result;
    result.reserve(m_userDataIngSessions.size());
    for (const auto &[id, session] : m_userDataIngSessions) {
        result.push_back(session);
    }
    return result;
}

bool UserService::isServiceAnnModePassedBack()
{
    //std::list<std::optional<std::shared_ptr< ServiceAnnouncementMode > >
    const reftools::mbsf::MBSUserService::ServAnnModesType &service_ann_modes =  m_MBSUserService->getServAnnModes();
    for( const auto &service_ann_mode : service_ann_modes) {
        if (!service_ann_mode.has_value()) continue;
        if (service_ann_mode.value()->getValue() == reftools::mbsf::ServiceAnnouncementMode::VAL_PASSED_BACK) return true;
    }
    return false;
}


bool UserService::isServiceAnnModeViaMbs5()
{
    const reftools::mbsf::MBSUserService::ServAnnModesType &service_ann_modes =  m_MBSUserService->getServAnnModes();
    for( const auto &service_ann_mode : service_ann_modes) {
        if (!service_ann_mode.has_value()) continue;
        if (service_ann_mode.value()->getValue() == reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_5) return true;
    }
    return false;
}

bool UserService::canMbsfHandleServiceAnnouncementModes(const fiveg_mag_reftools::CJson &json, bool as_request)
{
    MBSUserService mbs_user_service(json, as_request);
    const reftools::mbsf::MBSUserService::ServAnnModesType &service_ann_modes =  mbs_user_service.getServAnnModes();
    for( const auto &service_ann_mode : service_ann_modes) {
        if (!service_ann_mode.has_value()) continue;
        if (service_ann_mode.value()->getValue() == reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_DISTRIBUTION_SESSION) {
            if(!App::self().context()->userServiceAnnouncementConfigured()) {
                return false;
            }
        }
    }
    return true;
}

bool UserService::checkAndSetUserServiceAnnouncementChannel(const fiveg_mag_reftools::CJson &json, bool as_request)
{
    if(!canMbsfHandleServiceAnnouncementModes(json, as_request)) return false;
    MBSUserService mbs_user_service(json, as_request);
    const reftools::mbsf::MBSUserService::ServAnnModesType &service_ann_modes =  mbs_user_service.getServAnnModes();
    for( const auto &service_ann_mode : service_ann_modes) {
        if (!service_ann_mode.has_value()) continue;
        if (service_ann_mode.value()->getValue() == reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_DISTRIBUTION_SESSION) {
            App::self().context()->incAnnChannelCounter();
            if(App::self().context()->userServiceAnnouncementChannel()) return true;
            App::self().context()->setUserServiceAnnouncementChannel();
            break;
        }
    }
    return true;
}

bool UserService::requiresUserServiceAnnouncement()
{
    if(!m_MBSUserService) return false;
    const reftools::mbsf::MBSUserService::ServAnnModesType &service_ann_modes =  m_MBSUserService->getServAnnModes();
    for( const auto &service_ann_mode : service_ann_modes) {
        if (!service_ann_mode.has_value()) continue;
        if (service_ann_mode.value()->getValue() == reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_DISTRIBUTION_SESSION) {
            return true;
        }
    }
    return false;
}

announcementmodes::Set UserService::announcementModes() const
{
    announcementmodes::Set set;
    if(!m_MBSUserService) return set;
    for( const auto &service_ann_mode : m_MBSUserService->getServAnnModes()) {
        if (!service_ann_mode.has_value()) continue;
        switch (service_ann_mode.value()->getValue()) {
        case reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_5: set.viaMbs5 = true; break;
        case reftools::mbsf::ServiceAnnouncementMode::VAL_VIA_MBS_DISTRIBUTION_SESSION: set.viaDistributionSession = true; break;
        case reftools::mbsf::ServiceAnnouncementMode::VAL_PASSED_BACK: set.passedBack = true; break;
        default: break;
        }
    }
    return set;
}

bool UserService::isServiceAnnModePassedBackOnly()
{
    return announcementmodes::passedBackOnly(announcementModes());
}

// TS 26.517 V19.2.0 clause 8A.2: the bundles of a PASSED_BACK service "are made available to the MBS Application Provider by the
// MBSF at reference point MBS-1", so the bundle is written for that mode as for the other two. The in-memory USD that
// UserDataIngSession::sendNmbsfMbsUserDataIngestResponse() returns for PASSED_BACK has no SDP part, which a client needs to activate.
bool UserService::requiresUserServiceAnnouncementBundle()
{
    return announcementmodes::needsBundle(announcementModes());
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
