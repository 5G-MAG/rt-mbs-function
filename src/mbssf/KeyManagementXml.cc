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

#include "KeyManagementXml.hh"

#include "Crypto.hh"
#include "Xml.hh"

MBSSF_NAMESPACE_START

namespace keyxml {

namespace {

constexpr const char *kNsRegister = "urn:3GPP:metadata:2005:MBMS:securityRegistration";
constexpr const char *kNsDeregister = "urn:3GPP:metadata:2005:MBMS:securityDeregistration";
constexpr const char *kNsMskRequest = "urn:3GPP:metadata:2005:MBMS:mskRequest";
constexpr const char *kNsRegisterResponse = "urn:3GPP:metadata:2005:MBMS:securityRegistrationResponse";
constexpr const char *kNsMskResponse = "urn:3GPP:metadata:2005:MBMS:mskResponse";

bool fail(std::string *why, const char *what)
{
    if (why) *why = what;
    return false;
}

std::string trim(const std::string &s)
{
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return std::string();
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

/** The MSK element of a request or a response: a Key Domain ID and an MSK ID, base64 of three and of four octets. */
std::optional<MskReference> readMsk(const XmlElement &msk, const char *ns)
{
    const auto domains = msk.childrenNamed(ns, "keyDomainID");
    const auto ids = msk.childrenNamed(ns, "MSKID");
    if (domains.size() != 1 || ids.size() != 1) return std::nullopt;
    const auto domain_bytes = crypto::base64Decode(trim(domains[0]->text));
    const auto id_bytes = crypto::base64Decode(trim(ids[0]->text));
    if (!domain_bytes || !id_bytes) return std::nullopt;
    const auto domain = KeyDomainId::fromBytes(*domain_bytes);
    const auto id = MskId::fromBytes(*id_bytes);
    if (!domain || !id) return std::nullopt;
    return MskReference{*domain, *id};
}

std::string mskElement(const MskReference &ref)
{
    return "<MSK><keyDomainID>" + crypto::base64Encode(ref.domain.bytes()) + "</keyDomainID><MSKID>" + crypto::base64Encode(ref.id.bytes()) + "</MSKID></MSK>";
}

}  // namespace

std::string Status::text() const
{
    const char *reason = "";
    switch (code) {
    case 200: reason = "OK"; break;
    case 400: reason = "Bad Request"; break;
    case 401: reason = "Unauthorized"; break;
    case 403: reason = "Forbidden"; break;
    case 404: reason = "Not Found"; break;
    case 501: reason = "Not Implemented"; break;
    case 503: reason = "Service Unavailable"; break;
    case 504: reason = "Gateway Timeout"; break;
    default: reason = "Error"; break;
    }
    return std::to_string(code) + " " + reason;
}

std::optional<std::vector<std::string>> parseServiceIds(const std::string &xml, bool deregistration, std::string *why)
{
    const auto root = parseXml(xml, why);
    if (!root) return std::nullopt;
    const char *ns = deregistration ? kNsDeregister : kNsRegister;
    const char *name = deregistration ? "mbmsSecurityDeregister" : "mbmsSecurityRegister";
    if (root->ns != ns || root->name != name) { fail(why, "a root element that is not the one of the request"); return std::nullopt; }
    std::vector<std::string> ids;
    for (const XmlElement *service : root->childrenNamed(ns, "serviceID")) {
        const std::string id = trim(service->text);
        if (id.empty()) { fail(why, "a serviceID without a value"); return std::nullopt; }
        ids.push_back(id);
    }
    if (ids.empty()) { fail(why, "no serviceID"); return std::nullopt; }
    return ids;
}

std::optional<std::vector<MskReference>> parseMskRequest(const std::string &xml, std::string *why)
{
    const auto root = parseXml(xml, why);
    if (!root) return std::nullopt;
    if (root->ns != kNsMskRequest || root->name != "mbmsMSKRequest") { fail(why, "a root element that is not an MSK request"); return std::nullopt; }
    std::vector<MskReference> refs;
    for (const XmlElement *msk : root->childrenNamed(kNsMskRequest, "MSK")) {
        const auto ref = readMsk(*msk, kNsMskRequest);
        if (!ref) { fail(why, "an MSK element that is not a Key Domain ID of three octets and an MSK ID of four"); return std::nullopt; }
        refs.push_back(*ref);
    }
    if (refs.empty()) { fail(why, "no MSK element"); return std::nullopt; }
    return refs;
}

std::string buildRegistrationResponse(const std::vector<std::pair<std::string, Status>> &items)
{
    std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<mbmsSecurityRegisterResponse xmlns=\"";
    out += kNsRegisterResponse;
    out += "\">";
    for (const auto &[service_id, status] : items) {
        out += "<Response><serviceID>" + xmlEscape(service_id) + "</serviceID><ResponseCode>" + status.text() + "</ResponseCode></Response>";
    }
    out += "</mbmsSecurityRegisterResponse>\n";
    return out;
}

std::string buildMskResponse(const std::vector<std::pair<MskReference, Status>> &items)
{
    std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<mbmsMSKResponse xmlns=\"";
    out += kNsMskResponse;
    out += "\">";
    for (const auto &[ref, status] : items) {
        out += "<Response>" + mskElement(ref) + "<ResponseCode>" + status.text() + "</ResponseCode></Response>";
    }
    out += "</mbmsMSKResponse>\n";
    return out;
}

std::optional<std::vector<std::pair<std::string, std::string>>> parseRegistrationResponse(const std::string &xml)
{
    const auto root = parseXml(xml);
    if (!root || root->ns != kNsRegisterResponse || root->name != "mbmsSecurityRegisterResponse") return std::nullopt;
    std::vector<std::pair<std::string, std::string>> out;
    for (const XmlElement *response : root->childrenNamed(kNsRegisterResponse, "Response")) {
        const auto ids = response->childrenNamed(kNsRegisterResponse, "serviceID");
        const auto codes = response->childrenNamed(kNsRegisterResponse, "ResponseCode");
        if (ids.size() != 1 || codes.size() != 1) return std::nullopt;
        out.push_back({trim(ids[0]->text), trim(codes[0]->text)});
    }
    return out;
}

std::optional<std::vector<std::pair<MskReference, std::string>>> parseMskResponse(const std::string &xml)
{
    const auto root = parseXml(xml);
    if (!root || root->ns != kNsMskResponse || root->name != "mbmsMSKResponse") return std::nullopt;
    std::vector<std::pair<MskReference, std::string>> out;
    for (const XmlElement *response : root->childrenNamed(kNsMskResponse, "Response")) {
        const auto msks = response->childrenNamed(kNsMskResponse, "MSK");
        const auto codes = response->childrenNamed(kNsMskResponse, "ResponseCode");
        if (msks.size() != 1 || codes.size() != 1) return std::nullopt;
        const auto ref = readMsk(*msks[0], kNsMskResponse);
        if (!ref) return std::nullopt;
        out.push_back({*ref, trim(codes[0]->text)});
    }
    return out;
}

} /* namespace keyxml */

MBSSF_NAMESPACE_STOP
