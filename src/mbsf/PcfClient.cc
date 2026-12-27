/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the MBSF as the NF service consumer of the PCF and the BSF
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

#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstring>
#include <string>

#include "common.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"

#include "PcfClient.hh"

MBSF_NAMESPACE_START

std::recursive_mutex PcfClient::s_mutex;
std::map<ogs_sbi_xact_t*, PcfClient::Pending> PcfClient::s_pending;

PcfClient::PcfClient()
    :m_flow(*this)
    ,m_sbiObject(new Open5GSSBIObject)
    ,m_pcfNfInstanceId()
{
}

PcfClient::~PcfClient()
{
}

void PcfClient::tmgiAllocate()
{
    /* The MBSF allocates the TMGI with the MB-SMF before it starts the context, so the context is never asked to allocate one; if it is, nothing is allocated. */
    ogs_error("The MBS Application Session Context was asked to allocate a TMGI, which the MBSF does before it starts the context");
    m_flow.tmgiAllocated(std::nullopt);
}

void PcfClient::bsfBinding(const std::string &mbs_session_id)
{
    send(Step::BSF, pcfrules::bsfDiscovery(mbs_session_id));
}

void PcfClient::pcfCreate(const std::optional<std::string> &pcf_nf_instance_id, const std::string &body)
{
    send(Step::CREATE, pcfrules::createContext(body, m_flow.routingBinding().value_or(std::string()), pcf_nf_instance_id));
}

void PcfClient::pcfPatch(const std::string &context_id, const std::string &body)
{
    send(Step::PATCH, pcfrules::patchContext(context_id, body, m_flow.routingBinding().value_or(std::string())));
}

void PcfClient::pcfDelete(const std::string &context_id)
{
    send(Step::DELETE, pcfrules::deleteContext(context_id, m_flow.routingBinding().value_or(std::string())));
}

void PcfClient::send(Step step, const pcfrules::Request &request)
{
    const OpenAPI_service_name_e service = (request.target == pcfrules::Target::BSF) ? OpenAPI_service_name_nbsf_management
                                                                                       : OpenAPI_service_name_npcf_mbspolicyauth;

    ogs_sbi_discovery_option_t *discovery_option = nullptr;
    if (request.targetNfInstanceId) {
        /* The PCF that the BSF named serves the MBS session, so it is the one that the context is created at. */
        discovery_option = ogs_sbi_discovery_option_new();
        ogs_assert(discovery_option);
        ogs_sbi_discovery_option_set_target_nf_instance_id(discovery_option, const_cast<char*>(request.targetNfInstanceId->c_str()));
    }

    /* The build function reads the request during the call below and keeps nothing of it. */
    std::shared_ptr<PcfClient> self(shared_from_this());
    ogs_sbi_xact_t *xact = m_sbiObject->discoverAndSend(OGS_INVALID_POOL_ID, service, discovery_option, buildRequest, nullptr,
                                                        const_cast<pcfrules::Request*>(&request));
    if (!xact) {
        ogs_error("The request to the %s for the MBS Application Session Context could not be made", pcfrules::serviceName(request.target));
        answered(step, 0, std::nullopt, std::string());
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    s_pending[xact] = Pending{self, step};
}

ogs_sbi_request_t *PcfClient::buildRequest(void *context, void *data)
{
    const pcfrules::Request *request = reinterpret_cast<const pcfrules::Request*>(data);
    if (!request) return nullptr;

    ogs_sbi_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.h.method = const_cast<char*>(request->method.c_str());
    msg.h.service.name = const_cast<char*>(pcfrules::serviceName(request->target));
    msg.h.api.version = const_cast<char*>(OGS_SBI_API_V1);
    for (size_t idx = 0; idx < request->components.size() && idx < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT; idx++) {
        msg.h.resource.component[idx] = const_cast<char*>(request->components[idx].c_str());
    }
    if (!request->mbsSessionIdParam.empty()) msg.param.mbs_session_id = const_cast<char*>(request->mbsSessionIdParam.c_str());

    ogs_sbi_request_t *built = ogs_sbi_build_request(&msg);
    ogs_expect(built);
    if (!built) return nullptr;
    if (!request->body.empty()) {
        ogs_sbi_header_set(built->http.headers, OGS_SBI_CONTENT_TYPE, request->contentType.c_str());
        built->http.content = ogs_strdup(request->body.c_str());
        built->http.content_length = request->body.size();
    }
    if (!request->routingBinding.empty()) {
        /* Basis: 3GPP TS 29.513 V19.7.0, clause 8.6.2.2. */
        ogs_sbi_header_set(built->http.headers, OGS_SBI_CUSTOM_ROUTING_BINDING, request->routingBinding.c_str());
    }
    return built;
}

std::optional<PcfClient::Pending> PcfClient::take(ogs_sbi_xact_t *xact)
{
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    auto it = s_pending.find(xact);
    if (it == s_pending.end()) return std::nullopt;
    Pending pending(std::move(it->second));
    s_pending.erase(it);
    return pending;
}

void PcfClient::answered(Step step, int status, const std::optional<std::string> &location, const std::string &content)
{
    switch (step) {
    case Step::BSF:
        m_flow.bindingAnswered(status, content);
        break;
    case Step::CREATE:
        m_flow.createAnswered(status, location, content);
        break;
    case Step::PATCH:
        m_flow.patchAnswered(status, content);
        break;
    case Step::DELETE:
        m_flow.deleteAnswered(status);
        break;
    }
}

bool PcfClient::processEvent(Open5GSEvent &event)
{
    if (event.id() != OGS_EVENT_SBI_CLIENT) return false;

    Open5GSSBIResponse response(event.sbiResponse());
    Open5GSSBIMessage message;
    try {
        message.parseHeader(response);
    } catch (const std::exception &) {
        return false;
    }
    message.resStatus(response.status());

    const std::string service_name(message.serviceName() ? message.serviceName() : "");
    if (service_name != pcfrules::serviceName(pcfrules::Target::BSF) && service_name != pcfrules::serviceName(pcfrules::Target::PCF)) return false;

    /* The answer is this client's from here: it is freed with the response when this returns. */
    response.setOwner(true);

    const ogs_pool_id_t xact_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_xact_t*>(event.sbiData()));
    ogs_sbi_xact_t *xact = (xact_id >= OGS_MIN_POOL_ID && xact_id <= OGS_MAX_POOL_ID) ? ogs_sbi_xact_find_by_id(xact_id) : nullptr;
    if (!xact) {
        ogs_error("SBI transaction has already been removed [%d]", xact_id);
        return true;
    }
    std::optional<Pending> pending(take(xact));
    if (!pending) {
        ogs_error("The answer of the %s is to no request of a context", service_name.c_str());
        return true;
    }

    const int status = message.resStatus();
    std::optional<std::string> location;
    if (message.location()) location = std::string(message.location());
    const std::string content((response.content() && response.contentLength()) ? std::string(response.content(), response.contentLength()) : std::string());
    ogs_sbi_xact_remove(xact);

    /* A 307 or a 308 is not the answer that a step goes on from: no step of the context follows a redirection, so it is a failure of the request. */
    pending->client->answered(pending->step, status, location, content);
    return true;
}

bool PcfClient::handleDiscover(ogs_sbi_nf_instance_t *nf_instance, ogs_sbi_xact_t *xact, bool &consumed)
{
    consumed = false;
    {
        std::lock_guard<std::recursive_mutex> lock(s_mutex);
        if (s_pending.find(xact) == s_pending.end()) return false;
    }
    if (!nf_instance) {
        discoveryFailed(xact);
        return true;
    }

    std::shared_ptr<PcfClient> client;
    {
        std::lock_guard<std::recursive_mutex> lock(s_mutex);
        client = s_pending.find(xact)->second.client;
    }
    if (nf_instance->t_validity) ogs_timer_stop(nf_instance->t_validity);
    client->m_sbiObject->setNFInstance(xact->service_name, nf_instance);
    if (xact->service_name == OpenAPI_service_name_npcf_mbspolicyauth && nf_instance->id) client->m_pcfNfInstanceId = nf_instance->id;

    const ogs_sbi_request_t *request = xact->request;
    if (!request) {
        discoveryFailed(xact);
        return true;
    }
    if (!request->h.uri && !ogs_sbi_client_find_by_service_name(nf_instance, request->h.service.name, request->h.api.version)) {
        /* Checked before sending because a send that fails frees the transaction. */
        ogs_error("The %s offers no client for %s", OpenAPI_nf_type_ToString(nf_instance->nf_type), request->h.service.name);
        discoveryFailed(xact);
        return true;
    }
    if (!ogs_sbi_send_request_to_nf_instance(nf_instance, xact)) {
        /* The transaction is gone, and the answer is that there is none. */
        std::optional<Pending> pending(take(xact));
        consumed = true;
        if (pending) pending->client->answered(pending->step, 0, std::nullopt, std::string());
        return true;
    }
    consumed = true;
    return true;
}

bool PcfClient::discoveryFailed(ogs_sbi_xact_t *xact)
{
    std::optional<Pending> pending(take(xact));
    if (!pending) return false;
    ogs_error("No instance of the NF that the MBS Application Session Context needs could be discovered");
    pending->client->answered(pending->step, 0, std::nullopt, std::string());
    return true;
}

bool PcfClient::requestTimedOut(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id)
{
    std::optional<Pending> pending(take(xact));
    if (!pending) return false;
    ogs_error("The %s did not answer the request for the MBS Application Session Context",
              xact->service_name == OpenAPI_service_name_nbsf_management ? "BSF" : "PCF");
    ogs_sbi_xact_t *live = ogs_sbi_xact_find_by_id(xact_id);
    if (live) ogs_sbi_xact_remove(live);
    pending->client->answered(pending->step, 0, std::nullopt, std::string());
    return true;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
