#ifndef _MBS_F_REDIRECT_RULES_HH_
#define _MBS_F_REDIRECT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: HTTP redirection of a service request, as the producer that redirects and as the consumer that follows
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

#include <cctype>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/CJson.hh"

MBSF_NAMESPACE_START

/** The redirection of a service request to another NF service instance (307 Temporary Redirect, 308 Permanent Redirect), pure functions on the values given.
 *
 * Producer: the specifications say that a request may be redirected, and none says when, so the MBSF redirects the requests that its configuration
 * (mbsf.redirects) names, to the apiRoot that the entry gives; an entry that names no path or method redirects every request, which is how a service instance is
 * drained. Consumer: the MBSF follows a redirect of its own requests once, to the URI of the Location header.
 */
namespace redirect {

/** The NF (service) instance that a request is redirected to, as the 3gpp-Sbi-Target-Nf-Id header gives it. */
struct TargetNf {
    /** The NF instance ID (nfinst). */
    std::string nfInstanceId;
    /** The NF service instance ID (nfservinst), when the header gives one. */
    std::optional<std::string> nfServiceInstanceId;
};

/** One entry of the redirect map of the configuration. */
struct Entry {
    /** The apiRoot of the alternative service instance, scheme://authority with an optional path and no trailing slash. */
    std::string apiRoot;
    /** 307 for a temporary redirection, 308 for a permanent one. */
    int status = 307;
    /** The alternative instance, for the 3gpp-Sbi-Target-Nf-Id header. */
    std::optional<TargetNf> target;
    /** The HTTP method of the requests redirected, any method when absent. */
    std::optional<std::string> method;
    /** The requests redirected are those whose path is or lies below this one, every path when empty. */
    std::string pathPrefix;
    /** The entry applies to the notifications that the MBSF receives (the StatusNotify of the MBSTF at Nmb2) and not to the requests to its services. */
    bool notification = false;
};

/** The answer that redirects a request. */
struct Decision {
    int status = 307;
    /** The URI of the same resource at the alternative service instance. */
    std::string location;
    /** The value of the 3gpp-Sbi-Target-Nf-Id header, when the entry names the alternative instance. */
    std::optional<std::string> targetNfIdHeader;
};

inline bool validStatus(int status) { return status == 307 || status == 308; }

/** Whether @p api_root is an apiRoot: an http or https URI with an authority and no query, fragment or trailing slash. */
inline bool validApiRoot(const std::string &api_root)
{
    size_t start;
    if (api_root.rfind("http://", 0) == 0) start = 7;
    else if (api_root.rfind("https://", 0) == 0) start = 8;
    else return false;
    if (api_root.size() == start) return false;
    if (api_root.find_first_of("?# \t\r\n", start) != std::string::npos) return false;
    if (api_root.back() == '/') return false;
    return api_root[start] != '/';
}

/** The apiRoot that opens a URI: its scheme and authority, empty when the URI is not an absolute http or https URI. */
inline std::string authorityOf(const std::string &uri)
{
    size_t start;
    if (uri.rfind("http://", 0) == 0) start = 7;
    else if (uri.rfind("https://", 0) == 0) start = 8;
    else return std::string();
    const size_t end = uri.find_first_of("/?#", start);
    return uri.substr(0, end);
}

/** The path and query of a URI that is absolute, or the URI itself when it is a path already. */
inline std::string targetOf(const std::string &uri)
{
    if (!uri.empty() && uri[0] == '/') return uri;
    const std::string authority(authorityOf(uri));
    if (authority.empty()) return std::string();
    const std::string rest(uri.substr(authority.size()));
    const size_t cut = rest.find('#');
    return cut == std::string::npos ? rest : rest.substr(0, cut);
}

/** Whether @p path (the request target without its query) is @p prefix or lies below it, on a segment boundary. */
inline bool underPath(const std::string &path, const std::string &prefix)
{
    if (prefix.empty()) return true;
    if (path.rfind(prefix, 0) != 0) return false;
    if (path.size() == prefix.size()) return true;
    return prefix.back() == '/' || path[prefix.size()] == '/';
}

inline bool sameMethod(const std::string &left, const std::string &right)
{
    if (left.size() != right.size()) return false;
    for (size_t idx = 0; idx < left.size(); idx++) {
        if (std::toupper(static_cast<unsigned char>(left[idx])) != std::toupper(static_cast<unsigned char>(right[idx]))) return false;
    }
    return true;
}

/** Whether @p value is an NF instance ID or NF service instance ID: a UUID in its textual form, which is how TS 29.510 gives it. */
inline bool validNfId(const std::string &value)
{
    if (value.size() != 36) return false;
    for (size_t idx = 0; idx < value.size(); idx++) {
        if (idx == 8 || idx == 13 || idx == 18 || idx == 23) {
            if (value[idx] != '-') return false;
        } else if (!std::isxdigit(static_cast<unsigned char>(value[idx]))) {
            return false;
        }
    }
    return true;
}

/** The target of an entry of mbsf.redirects, which has to name the instance that the request goes to: the redirection carries it in the 3gpp-Sbi-Target-Nf-Id header, so an
 * entry without an nfInstanceId, or with an identifier that is not a UUID, is a configuration that stops the MBSF. The nfServiceInstanceId is the optional second part of it.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
inline TargetNf requiredTarget(const std::optional<std::string> &nf_instance_id, const std::optional<std::string> &nf_service_instance_id)
{
    if (!nf_instance_id) throw std::out_of_range("mbsf.redirects entries need an nfInstanceId, for the 3gpp-Sbi-Target-Nf-Id header of the redirection");
    if (!validNfId(*nf_instance_id)) throw std::out_of_range("Bad configuration value at mbsf.redirects.nfInstanceId, it is an NF instance ID (a UUID)");
    if (nf_service_instance_id && !validNfId(*nf_service_instance_id)) {
        throw std::out_of_range("Bad configuration value at mbsf.redirects.nfServiceInstanceId, it is an NF service instance ID (a UUID)");
    }
    return TargetNf{*nf_instance_id, nf_service_instance_id};
}

/** The value of the 3gpp-Sbi-Target-Nf-Id header for @p target: nfinst=<NF instance ID> and, when there is one, nfservinst=<NF service instance ID>.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.13. */
inline std::string formatTargetNfId(const TargetNf &target)
{
    std::string value("nfinst=" + target.nfInstanceId);
    if (target.nfServiceInstanceId) value += "; nfservinst=" + *target.nfServiceInstanceId;
    return value;
}

/** The NF (service) instance that the value of a 3gpp-Sbi-Target-Nf-Id header names, nothing when it names no NF instance.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.13. */
inline std::optional<TargetNf> parseTargetNfId(const char *header)
{
    if (!header) return std::nullopt;
    const std::string value(header);
    TargetNf target;
    bool have_instance = false;
    size_t pos = 0;
    while (pos <= value.size()) {
        size_t end = value.find(';', pos);
        if (end == std::string::npos) end = value.size();
        size_t first = pos, last = end;
        while (first < last && std::isspace(static_cast<unsigned char>(value[first]))) first++;
        while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1]))) last--;
        const std::string item(value.substr(first, last - first));
        const size_t eq = item.find('=');
        if (eq != std::string::npos && eq + 1 < item.size()) {
            const std::string key(item.substr(0, eq)), val(item.substr(eq + 1));
            if (key == "nfinst") {
                target.nfInstanceId = val;
                have_instance = true;
            } else if (key == "nfservinst") {
                target.nfServiceInstanceId = val;
            }
        }
        pos = end + 1;
    }
    if (!have_instance) return std::nullopt;
    return target;
}

/** The value of the key notification of an entry of mbsf.redirects, nothing when it is neither true nor false. */
inline std::optional<bool> parseNotificationFlag(const std::string &value)
{
    if (value == "true") return true;
    if (value == "false") return false;
    return std::nullopt;
}

/** How the request is redirected, nothing when no entry names it. The first entry that matches the method and the path of the request target decides.
 *
 * The Location is the request target at the apiRoot of the entry, the same resource at the alternative service instance. \p for_notification says whether the
 * request is a notification that the MBSF receives, which only the entries that are for the notifications decide, or a request to one of its services, which
 * only the others decide.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
inline std::optional<Decision> decide(const std::vector<Entry> &entries, const std::string &method, const std::string &request_target, bool for_notification = false)
{
    const std::string target(targetOf(request_target));
    if (target.empty()) return std::nullopt;
    const std::string path(target.substr(0, target.find('?')));
    for (const Entry &entry : entries) {
        if (entry.notification != for_notification) continue;
        if (entry.method && !sameMethod(*entry.method, method)) continue;
        if (!underPath(path, entry.pathPrefix)) continue;
        return Decision{entry.status, entry.apiRoot + target, entry.target ? std::optional<std::string>(formatTargetNfId(*entry.target)) : std::nullopt};
    }
    return std::nullopt;
}

/** The content of the redirection: a RedirectResponse, which for a redirection to another NF service instance holds no attribute (its cause is for the
 * redirection of an SCP or of a SEPP).
 *  Basis: 3GPP TS 29.571 V19.8.0, clause 5.2.4.21. */
inline std::string responseContent() { return "{}"; }

/** Where the consumer sends a redirected request. */
struct Follow {
    /** The URI the request is sent to. */
    std::string uri;
    /** The redirection is permanent, so the resource is to be addressed there from now on. */
    bool permanent = false;
    /** The NF (service) instance that the request is redirected to, when the answer says. */
    std::optional<TargetNf> target;
};

/** The URI the consumer follows a redirect to, nothing when it does not.
 *
 * It follows an answer of 307 or 308 that carries a Location, and does so once for a request: an answer to a request that has been redirected already is not
 * followed (\p redirected), nor is a Location that leads where the request was sent. A Location that is a path is read against the authority of the URI the request was sent to.
 * When the content is a RedirectResponse of an SCP or a SEPP (cause SCP_REDIRECTION or SEPP_REDIRECTION with its target), the Location is ignored and the
 * request is sent to the same path at the apiRoot of the target.
 *
 * \param status       the status code of the answer.
 * \param location     the Location header of the answer, or nullptr.
 * \param target_nf_id the 3gpp-Sbi-Target-Nf-Id header of the answer, or nullptr.
 * \param content      the content of the answer.
 * \param sent_uri     the URI the request was sent to, which is where the answer comes from.
 * \param redirected   the request is one that has been redirected already.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
inline std::optional<Follow> follow(int status, const char *location, const char *target_nf_id, const std::string &content, const std::string &sent_uri,
                                    bool redirected)
{
    if (!validStatus(status)) return std::nullopt;
    if (redirected) return std::nullopt;

    Follow result;
    result.permanent = (status == 308);
    result.target = parseTargetNfId(target_nf_id);

    if (!content.empty()) {
        try {
            const fiveg_mag_reftools::CJson body(fiveg_mag_reftools::CJson::parse(content));
            if (body.isObject()) {
                const fiveg_mag_reftools::CJson cause(body.getObjectItemCaseSensitive("cause"));
                if (cause.isString()) {
                    const std::string cause_text(cause);
                    const char *target_key = cause_text == "SCP_REDIRECTION" ? "targetScp" : cause_text == "SEPP_REDIRECTION" ? "targetSepp" : nullptr;
                    if (target_key) {
                        const fiveg_mag_reftools::CJson target(body.getObjectItemCaseSensitive(target_key));
                        std::string api_root(target.isString() ? std::string(target) : std::string());
                        while (!api_root.empty() && api_root.back() == '/') api_root.pop_back();
                        const std::string path(targetOf(sent_uri));
                        if (validApiRoot(api_root) && !path.empty()) {
                            /* The redirection is to another SCP or SEPP: the service instance stays where it is. */
                            result.permanent = false;
                            result.target.reset();
                            result.uri = api_root + path;
                            if (result.uri == sent_uri) return std::nullopt;
                            return result;
                        }
                    }
                }
            }
        } catch (const std::exception &) {
            /* The content does not matter for an NF redirection. */
        }
    }

    if (!location || !*location) return std::nullopt;
    std::string uri(location);
    if (uri[0] == '/') {
        const std::string authority(authorityOf(sent_uri));
        if (authority.empty()) return std::nullopt;
        uri = authority + uri;
    }
    if (authorityOf(uri).empty()) return std::nullopt;
    if (uri == sent_uri) return std::nullopt;
    result.uri = uri;
    return result;
}

} /* namespace redirect */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_REDIRECT_RULES_HH_ */
