/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Open5GS SBI Server interface
 ******************************************************************************
 * Copyright: (C)2024-2025 British Broadcasting Corporation
 * Author(s): David Waring <david.waring2@bbc.co.uk>
 *            Dev Audsin <dev.audsin@bbc.co.uk>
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

#include "ogs-app.h"
#include "ogs-sbi.h"

#include <cstring>
#include <memory>
#include <stdexcept>

#include "common.hh"
#include "App.hh"
#include "TimerFunc.hh"
#include "Open5GSEvent.hh"
#include "Open5GSTimer.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSSBIStream.hh"
#include "NfServerHeader.hh"
#include "Open5GSSBIHeader.hh"
#include "openapi/model/ProblemCause.hh"

#include "Open5GSSBIServer.hh"

using fiveg_mag_reftools::ProblemCause;

MBSF_NAMESPACE_START

Open5GSSBIServer::Open5GSSBIServer()
{
}

Open5GSSBIServer::Open5GSSBIServer(ogs_sbi_server_t *server)
    :m_ogsServer(server)
{
}

Open5GSSBIServer::Open5GSSBIServer(ogs_socknode_t *node,  ogs_sockopt_t *option)
{
    m_ogsServer = ogs_sbi_server_add(nullptr /*ifc*/, ogs_sbi_self()->tls.server.scheme==OpenAPI_uri_scheme_NULL?OpenAPI_uri_scheme_http:ogs_sbi_self()->tls.server.scheme, node->addr, option);
    ogs_assert(m_ogsServer);
}

Open5GSSBIServer::~Open5GSSBIServer()
{
}

void Open5GSSBIServer::ogsSBIServerAdvertise(ogs_sockaddr_t *addr) {
    if (addr &&
        ((addr->ogs_sa_family == AF_INET && ogs_global_conf()->parameter.no_ipv4 == 0) ||
         (addr->ogs_sa_family == AF_INET6 && ogs_global_conf()->parameter.no_ipv6 == 0))) {
        ogs_sbi_server_set_advertise(this->ogsSBIServer(), addr->ogs_sa_family, addr);
    }
}

bool Open5GSSBIServer::sendError(Open5GSSBIStream &stream, std::optional<Open5GSSBIMessage> message, const ProblemCause &cause, const char *reason)
{
    return sendError(stream, cause.statusCode(), message, cause.reason().c_str(), reason, cause.cause().c_str());
}

ogs_sbi_response_t *Open5GSSBIServer::problemResponse(int status_code, std::optional<Open5GSSBIMessage> message, const char *title, const char *reason, const char *cause)
{
    const ogs_sbi_message_t *request = message.has_value() ? message->ogsSBIMessage() : nullptr;
    OpenAPI_problem_details_t problem;
    memset(&problem, 0, sizeof(problem));

    /* The type and the instance are made from the request as ogs_sbi_server_send_error() makes them. */
    if (request) {
        problem.type = ogs_msprintf("/%s/%s", request->h.service.name, request->h.api.version);
        ogs_expect(problem.type);
        if (request->h.resource.component[1]) {
            problem.instance = ogs_msprintf("/%s/%s", request->h.resource.component[0], request->h.resource.component[1]);
        } else {
            problem.instance = ogs_msprintf("/%s", request->h.resource.component[0]);
        }
        ogs_expect(problem.instance);
    }
    if (status_code) {
        problem.is_status = true;
        problem.status = status_code;
    }
    problem.title = const_cast<char *>(title);
    problem.detail = const_cast<char *>(reason);
    problem.cause = const_cast<char *>(cause);

    ogs_sbi_message_t problem_message;
    memset(&problem_message, 0, sizeof(problem_message));
    problem_message.http.content_type = const_cast<char *>(OGS_SBI_CONTENT_PROBLEM_TYPE);
    problem_message.ProblemDetails = &problem;
    ogs_sbi_response_t *response = ogs_sbi_build_response(&problem_message, status_code);
    ogs_assert(response);

    if (problem.type) ogs_free(problem.type);
    if (problem.instance) ogs_free(problem.instance);

    /* The answer is made here, so it is the MBSF that identifies itself in it and not the Open5GS server layer that sends it.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2.2. */
    nfserverheader::setOn(response);
    return response;
}

bool Open5GSSBIServer::sendError(Open5GSSBIStream &stream, int status_code, std::optional<Open5GSSBIMessage> message,
                                 const char *title, const char *reason, const char *cause)
{
    ogs_assert(stream.ogsSBIStream());
    /* True whatever the server layer says, as ogs_sbi_server_send_error() does: the callers assert on it. */
    ogs_sbi_server_send_response(stream.ogsSBIStream(), problemResponse(status_code, message, title, reason, cause));
    return true;
}

bool Open5GSSBIServer::sendResponse(Open5GSSBIStream &stream, Open5GSSBIResponse &response)
{
    /* Whatever made the response, the Open5GS server layer does not give it its own Server header.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2.2. */
    nfserverheader::setOn(response.ogsSBIResponse());
    response.setOwner(false); // ogs_sbi_response is being passed to ogs_sbi_server now
    return ogs_sbi_server_send_response(stream.ogsSBIStream(), response.ogsSBIResponse());
}

std::string Open5GSSBIServer::makeUrl(Open5GSSBIHeader &header) const
{
    std::string ret;

    char *url = ogs_sbi_server_uri(m_ogsServer, header.ogsSBIHeader());
    if (url) {
        ret = url;
        ogs_free(url);
    }

    return ret;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
