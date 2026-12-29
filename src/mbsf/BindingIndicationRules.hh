#ifndef _MBS_F_BINDING_INDICATION_RULES_HH_
#define _MBS_F_BINDING_INDICATION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the Binding Indication of an NF Service Producer, kept and sent back by the MBSF as NF Service Consumer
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

#include <algorithm>
#include <cctype>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** The Binding Indication that the MBSTF gives in the 3gpp-Sbi-Binding header of a response, which the MBSF keeps for the resource the response is about and sends back as the
 * 3gpp-Sbi-Routing-Binding header of the later requests that target that resource.
 *
 * The functions on the text of the headers have no state and no dependency, so that they can be exercised without a live Open5GS.
 */
namespace bindingindication {

namespace detail {

inline std::string trim(const std::string &text)
{
    size_t first = 0, last = text.size();
    while (first < last && std::isspace(static_cast<unsigned char>(text[first]))) first++;
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) last--;
    return text.substr(first, last - first);
}

/** The parts of @p text that are separated by @p separator, each with the white space at its ends taken off. A separator inside a quoted string is no separator: the quoted
 * strings of the headers (the recovery time, with the comma of its date, and the callback URI prefix) are as RFC 9110 clause 5.6.4 has them, a backslash in one escapes the next
 * character, and one that is not closed goes to the end of the text.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.6 (the ABNF of the 3gpp-Sbi-Binding header, a comma-delimited list in which the recovery time is a quoted date-time). */
inline std::vector<std::string> split(const std::string &text, char separator)
{
    std::vector<std::string> parts;
    size_t from = 0;
    bool quoted = false;
    for (size_t at = 0; at <= text.size(); at++) {
        if (at < text.size()) {
            const char c = text[at];
            if (quoted && c == '\\') { if (at + 1 < text.size()) at++; continue; }
            if (c == '"') { quoted = !quoted; continue; }
            if (quoted || c != separator) continue;
        }
        parts.push_back(trim(text.substr(from, at - from)));
        from = at + 1;
    }
    return parts;
}

/** Whether @p s is a token of RFC 9110 clause 5.6.2 (what the value of a parameter of the headers is). */
inline bool isToken(const std::string &s)
{
    static const std::string tchar("!#$%&'*+-.^_`|~");
    if (s.empty()) return false;
    for (const unsigned char c : s) {
        if (!std::isalnum(c) && tchar.find(static_cast<char>(c)) == std::string::npos) return false;
    }
    return true;
}

}  // namespace detail

/** What the Binding Indication of a response that is for the resource gives: the value of the 3gpp-Sbi-Routing-Binding header, and whether the resource is exclusively bound to
 * an NF service instance, in which case no Routing Binding Indication is sent for it. */
struct Indication {
    std::string routing;     ///< the value of the 3gpp-Sbi-Routing-Binding header, which is not sent when @c exclusive
    bool exclusive = false;  ///< the parameter no-redundancy is true
};

/** The Binding Indication of a response that is for the resource, nothing when the response carries none that can be used.
 *
 * The 3gpp-Sbi-Binding header holds one binding indication or more, separated by commas, each "bl=<level>" followed by parameters. The indication that is for the resource is the
 * one without the "scope" parameter (the ones with it are for callbacks or for other services of the consumer). Its binding level and the parameters that the
 * 3gpp-Sbi-Routing-Binding header has (nfinst, nfset, nfservinst, nfserviceset, servname, backupamfinst, backupnf) are copied in the order they come, the parameters that only the
 * 3gpp-Sbi-Binding header has (the recovery time, the notification receiver, the group) are left out. The indication is used when it has the parameters that its binding
 * level needs: nfinst for "nf-instance", nfset for "nf-set", nfservinst and, for the instance, nfserviceset or nfinst for "nfservice-instance", nfserviceset for "nfservice-set".
 * An indication with no-redundancy=true says that the resource is exclusively bound to the NF service instance: it is used whatever else it has (the clause requires the level
 * nfservice-instance, the nfservinst and the nfserviceset or the nfinst with it, and says nothing on one that does not; implementation choice), and no Routing Binding Indication
 * is to be sent for the resource.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.12.2 (the NF Service Consumer stores the Binding Indication and includes it in a 3gpp-Sbi-Routing-Binding header), clauses 5.2.3.2.5 and
 * 5.2.3.2.6 (the headers) and clause 5.2.3.2.6 for the no-redundancy parameter (the HTTP client does not include any routing binding indication in the requests that target a resource with no-redundancy).
 */
inline std::optional<Indication> indicationFrom(const std::string &binding_header)
{
    /* The parameters of the Routing Binding Indication include the backup NF of the Binding Indication (backupnf), as well as the backup AMF.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.5 (the parametername of the 3gpp-Sbi-Routing-Binding header). */
    static const std::vector<std::string> kept = {"nfinst", "nfset", "nfservinst", "nfserviceset", "servname", "backupamfinst", "backupnf"};
    for (const std::string &indication : detail::split(binding_header, ',')) {
        const std::vector<std::string> parts(detail::split(indication, ';'));
        if (parts.size() < 2 || parts[0].compare(0, 3, "bl=") != 0) continue;
        const std::string level(parts[0].substr(3));
        if (level != "nf-instance" && level != "nf-set" && level != "nfservice-instance" && level != "nfservice-set") continue;
        std::map<std::string, std::string> values;
        std::string out("bl=" + level);
        bool for_other_use = false, malformed = false, exclusive = false;
        for (size_t idx = 1; idx < parts.size(); idx++) {
            const size_t eq = parts[idx].find('=');
            if (eq == std::string::npos) { malformed = true; break; }
            const std::string name(parts[idx].substr(0, eq)), value(parts[idx].substr(eq + 1));
            if (name == "scope") { for_other_use = true; break; }
            /* The only value of no-redundancy is true. */
            if (name == "no-redundancy") { if (value == "true") exclusive = true; continue; }
            if (std::find(kept.begin(), kept.end(), name) == kept.end()) continue;
            if (!detail::isToken(value)) { malformed = true; break; }
            values[name] = value;
            out += "; " + name + "=" + value;
        }
        if (for_other_use || malformed) continue;
        bool complete = false;
        if (level == "nf-instance") complete = values.count("nfinst") != 0;
        else if (level == "nf-set") complete = values.count("nfset") != 0;
        else if (level == "nfservice-set") complete = values.count("nfserviceset") != 0;
        else complete = values.count("nfservinst") != 0 && (values.count("nfserviceset") != 0 || values.count("nfinst") != 0);
        if (complete || exclusive) return Indication{out, exclusive};
    }
    return std::nullopt;
}

/** The value of the 3gpp-Sbi-Routing-Binding header that a Binding Indication of a response gives, nothing when the response carries none that can be used or when it says that
 * the resource is exclusively bound to an NF service instance (no Routing Binding Indication is sent for such a resource, see indicationFrom()). */
inline std::optional<std::string> routingBindingFrom(const std::string &binding_header)
{
    const std::optional<Indication> indication(indicationFrom(binding_header));
    if (!indication || indication->exclusive) return std::nullopt;
    return indication->routing;
}

/** The key under which the Binding Indication of the resource is kept: the path of the resource below the API root and the version, e.g. "dist-sessions/<id>". */
inline std::string resourceKey(const std::vector<std::string> &components)
{
    std::string key;
    for (const std::string &component : components) {
        if (component.empty()) break;
        key += (key.empty() ? "" : "/") + component;
    }
    return key;
}

/** The key of the resource that a Location header names (an absolute URI or a path that holds the resource under "/dist-sessions/"), empty when there is none. */
inline std::string resourceKeyOfLocation(const std::string &location)
{
    const size_t at = location.find("/dist-sessions/");
    if (at == std::string::npos) return std::string();
    std::string path(location.substr(at + 1));
    path = path.substr(0, path.find_first_of("?#"));
    while (!path.empty() && path.back() == '/') path.pop_back();
    return path;
}

/** The Binding Indications that the MBSTF gave, by resource. */
class Store {
public:
    /** Keeps the routing binding that @p binding_header (the value of the 3gpp-Sbi-Binding header of a response) gives for the resource @p key, in the place of the one held.
     * A response with no usable Binding Indication leaves the one held as it is. A Binding Indication that says no-redundancy ends the one held and holds none: the requests that
     * target the resource carry no Routing Binding Indication. Returns whether the response had a usable Binding Indication. */
    bool remember(const std::string &key, const std::string &binding_header)
    {
        if (key.empty()) return false;
        const std::optional<Indication> indication(indicationFrom(binding_header));
        if (!indication) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        if (indication->exclusive) m_bindings.erase(key);
        else m_bindings[key] = indication->routing;
        return true;
    }

    /** The value of the 3gpp-Sbi-Routing-Binding header for a request that targets the resource @p key, nothing when the MBSTF gave no binding for it. */
    std::optional<std::string> routingBindingFor(const std::string &key) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto it = m_bindings.find(key);
        if (it == m_bindings.end()) return std::nullopt;
        return it->second;
    }

    /** The resource is gone, and so are the ones below it. */
    void forget(const std::string &key)
    {
        if (key.empty()) return;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_bindings.erase(key);
        const std::string below(key + "/");
        for (auto it = m_bindings.begin(); it != m_bindings.end();) {
            if (it->first.compare(0, below.size(), below) == 0) it = m_bindings.erase(it);
            else ++it;
        }
    }

    /** What the answer to a request tells about the binding of the resource: a successful answer that carries a Binding Indication gives the binding of the resource that the
     * request created (the one that the Location header names) or modified (the one the request targets), and the answer to the removal of a resource, or to the request about a
     * resource that is not there, ends what was kept for it. @p binding_header is the value of the 3gpp-Sbi-Binding header, nullptr when the answer has none. */
    void noteAnswer(const std::string &method, const std::vector<std::string> &components, const std::string &location, int status, const char *binding_header)
    {
        const bool success = status >= 200 && status < 300;
        if (method == "DELETE") {
            if (success || status == 404) forget(resourceKey(components));
            return;
        }
        if (!success || !binding_header) return;
        std::string key;
        if (method == "POST") key = resourceKeyOfLocation(location);
        if (key.empty()) key = resourceKey(components);
        remember(key, binding_header);
    }

    size_t size() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_bindings.size();
    }

private:
    mutable std::mutex m_mutex;
    std::map<std::string, std::string> m_bindings;
};

/** The Binding Indications of the resources at the MBSTF that this MBSF makes requests about. */
inline Store &mbstf()
{
    static Store store;
    return store;
}

}  // namespace bindingindication

MBSF_NAMESPACE_STOP

#endif /* _MBS_F_BINDING_INDICATION_RULES_HH_ */
