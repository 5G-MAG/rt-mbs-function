#ifndef _MBSSF_KEY_MANAGEMENT_XML_HH_
#define _MBSSF_KEY_MANAGEMENT_XML_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the XML payloads of the MBS-10 key management procedures
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "KeyStore.hh"

MBSSF_NAMESPACE_START

/** The formats of TS 26.346 V19.3.0 clause 11 that the key management procedures of TS 33.246 Annex G carry, with their MIME types (clause C
 *  of the same specification and clause G.2 of TS 33.246). */
namespace keyxml {

constexpr const char *kRegisterType = "application/mbms-register+xml";
constexpr const char *kDeregisterType = "application/mbms-deregister+xml";
constexpr const char *kMskRequestType = "application/mbms-msk+xml";
constexpr const char *kRegisterResponseType = "application/mbms-register-response+xml";
constexpr const char *kMskResponseType = "application/mbms-msk-response+xml";

/** The status of one item of a response: the code and the text of its HTTP status line, as RFC 9110 gives them. */
struct Status {
    int code = 200;
    std::string text() const;    //!< "200 OK", "403 Forbidden", ...
};

/** The serviceID elements of a registration or a deregistration request (at least one), or nothing for a document that is not one. */
std::optional<std::vector<std::string>> parseServiceIds(const std::string &xml, bool deregistration, std::string *why = nullptr);

/** One Key Domain ID and MSK ID pair of an MSK request. */
struct MskReference {
    KeyDomainId domain;
    MskId id;
};

/** The MSK elements of an MSK request (at least one), or nothing for a document that is not one, or has a Key Domain ID that is not three
 *  octets, or an MSK ID that is not four octets. */
std::optional<std::vector<MskReference>> parseMskRequest(const std::string &xml, std::string *why = nullptr);

/** The response to a registration or a deregistration: one status for each serviceID, in the order of the request. */
std::string buildRegistrationResponse(const std::vector<std::pair<std::string, Status>> &items);

/** The response to an MSK request: one status for each pair, in the order of the request. */
std::string buildMskResponse(const std::vector<std::pair<MskReference, Status>> &items);

/** The reading of a registration response, for a client or for a test: the statuses in the order of the document. */
std::optional<std::vector<std::pair<std::string, std::string>>> parseRegistrationResponse(const std::string &xml);
std::optional<std::vector<std::pair<MskReference, std::string>>> parseMskResponse(const std::string &xml);

} /* namespace keyxml */

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_KEY_MANAGEMENT_XML_HH_ */
