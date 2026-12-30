/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the User Service Descriptions bundle at MBS-5 and the announcement channel at MBS-4-MC, at the daemon
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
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

/* Cases whose rows these tests prove as well:
 * Case 9ca6ff7f4c5b:
 * TS 26.517 V19.3.0 clause 5.2.5: "Each MBS Distribution Session shall be described by a Session Description document that shall be formatted according to RFC 8866 [8]. The Session Description document may be packaged in the same MBS User Service Bundle (see clause 5.3.1A) as the MBS User Service Descriptions document."
 * Case ef45e9339477:
 * TS 23.247 V19.3.0 clause 6.11: "The service announcement may contain a start time and/or a sequence of scheduled activation times (e.g. a first time and a periodicity) of the MBS session when the AF may activate the MBS session (for multicast only) and transmit MBS data as described in clause 6.16. When the AF decides that the start time and/or scheduled activation times for the MBS session need to be updated and the UE is unreachable (e.g. due to power saving function), the AF can send service announcement containing the updated time information to the UE at the old start time (if earlier than the new start time) or next scheduled activation time previously provided to the UE for the MBS session via multicast or broadcast."
 * Case 3e923b0dc6c3:
 * TS 23.247 V19.3.0 clause 6.11: "Service Announcement information may be delivered to the UE via application specific means or as defined in TS 26.502 [18], using one of the following methods:"
 * Case 749630a17bfb:
 * TS 23.247 V19.3.0 clause 4.2.2: "- Service announcement: Service announcement is used to distribute information towards UEs about the service required for service reception (e.g. IP multicast address(es)) and possibly other service related parameters (e.g. service start time). This step can occur in parallel or after the MBS session configuration. However, TMGI allocation is required before. The information of the service announcement, is defined in clause 6.11."
 * Case 25fdc3597bdd:
 * TS 23.247 V19.3.0 clause 7.1.1.2: "7. The AF may perform a Service Announcement towards UEs. The AF informs UEs about MBS Session information with MBS Session ID, e.g. TMGI, SSM, and possibly other information e.g. MBS service area, session description information, etc."
 * Case b80e3117f9f7:
 * TS 23.247 V19.3.0 clause 7.2.6: "2. The AF providing the updated service area may also inform UEs at application level about the new service area via a service announcement."
 * Case 53d1bf46468e:
 * TS 23.247 V19.3.0 clause 7.1.1.6: "For local multicast services and location dependent multicast services, the AF may perform a Service Announcement towards UEs to update the MBS service area before the MBS Session Update procedure is started or after the MBS Session Update procedure is completed."
 * Case e7e63b65d774:
 * TS 23.247 V19.3.0 clause 7.1.1.2: "21. Same as step 7. The AF may also perform a service announcement at this stage."
 * Case 554011414888:
 * TS 23.247 V19.3.0 clause 7.1.1.4: "1. AF of content provider may request to delete the MBS session (MBS Session ID)."
 * Case 10d5dff44d61:
 * TS 23.247 V19.3.0 clause 6.11: "For local MBS service, the Service Announcement may include the MBS service area. The MBS service area used by AF can be Cell ID list, TAI list, geographical area information or civic address information. Amongst them, Cell ID list and TAI list shall only be used by AFs who reside in trust domain, and when the AFs are aware of such information."
 * Case a222797f8523:
 * TS 23.247 V19.3.0 clause A: "- An application function within the trusted domain may be collocated with MBSF."
 * Case 167ec81f915e:
 * TS 23.247 V19.3.0 clause 6.2.1: "The MBS service area may be updated by the AF for both multicast MBS sessions and broadcast MBS sessions as specified in clause 7.1.1.6."
 * Case 41f51fe7684f:
 * TS 23.247 V19.3.0 clause 6.14: "The MBS Service Information consists of an optional AF Application Identifier, an optional Session-AMBR and the description of one or more data flows/media components. For each data flow/media component, the following information may be provided:"
 * Case 8c5cc950f32f:
 * TS 23.247 V19.3.0 clause A: "MBSTF shall be used when MBSF is used."
 * Case 5d43cff30c14:
 * TS 29.580 V19.6.0 Table 6.2.8-1: "3 | MBSErrorHandling | Represents the support of the MBS related error handling procedures. The following functionalities are supported: - Support of the missing MBS Session related error handling procedures to enable end-to-end relaying of errors. - Support MBS Data Ingest Session specific error handling. - Support partial MBS Distribution Session creation/update failure management."
 * Case c8865a254bad:
 * TS 26.517 V19.3.0 Table 5.2.4-1: "availabilityInfos | array(AvailabilityInformation) | O | 1..N | Additional information pertaining to the availability of this MBS Distribution Session within the MBS System. For details, refer to clause 5.2.9."
 * Case 06e18e2b4da1:
 * TS 26.502 V19.6.0 clause 4.2.6: "When using the Object Distribution Method, Object Repair procedures may be enabled by the MBSF. This feature allows an MBS Client to retrieve from the MBS AS (via reference point The following Object Repair procedures are defined in clause 5.6 of the present document:"
 * Case 2cdaae82a78a:
 * TS 26.502 V19.6.0 clause 4.5.2: "- Back-off parameters may be assigned by the MBSF in order to spread the operational load on the MBS AS of Object Repair procedures."
 * Case d380e9e6e965:
 * TS 26.502 V19.6.0 clause 4.2.6: "- Post-session Object Repair after the completion of the MBS Distribution Session, including a randomized back-off period for different MBS Clients in order to avoid overloading the MBS AS."
 * Case d643c78306b5:
 * TS 26.502 V19.6.0 Table 4.5.6-2: "Object repair base URL | 0..1 | MBSF | A URL prefix substituted by the MBSTF Client in place of the Object distribution base URL when repairing objects not received completely intact from this MBS Distribution Session (see NOTE 1, NOTE 2). The value shall point to the MBS AS. Present only when object repair is enabled for this MBS Distribution Session. The same URL is used for both in-session repair (see clause 5.6.2) and post-session repair (see clause 5.6.3)."
 */

/* The MBS User Service Descriptions bundle that the MBSF gives, and the announcement channel, at the daemon: the real open5gs-mbsfd (its path is the first argument), with an
 * NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that the NRF names. What an MBS Client gets at MBS-5 is read at the MBS AF server of the
 * daemon, with the two operations of the User Service Description retrieval API (clause 9.2), and what the MBSTF is asked at Nmb2 for the announcement channel and its
 * object manifest is read at the MBSTF stand-in.
 *
 * Cases 13143d328710 9f81b66d3e34 5d65b24adad4 741399e606be da398730ac36 (the API), 181889ef621e de98291e18e6 39d373026cc2 e17f47d9b517 65f682af4e80 fe2d7cd8bb7b
 * ba0fd6b69e4b f82ffbcf3bd6 215ff87389a9 2ae9af65577e 44eca1568b7d (the bundle entity), 8d8a4c21ac95 d6049b42c645 c1bb55fd325f 9c35718f2984 f038b7449033 c956141bd0e0
 * (the document and its media type), d501a0bb2bb9 d738c6122e0e 9c07c3a6c760 b652092a3d1d 85ad7d804fe1 dc91b38436aa 885063a6df20 dd29a43cd560 998c52417a41 8003c287183e (the
 * document properties), and 1f5193a0797e a0353e34c968 92c788051e8d e0485d1988a4 98c6a0f5d9e8 (the delivery and the announcement channel).
 *
 * TS 26.517 V19.3.0 clause 5.3.1A: "The set of resources comprising a User Service Bundle shall be aggregated into a single multipart entity, referred to as a User Service Descriptions Bundle Entity. Each such resource shall be encapsulated as a distinct body part of this multipart entity. The headers and body of this entity may be conveyed by different application protocols, for example as the headers and body of an HTTP message or as a multicast transmission object. Individual body parts or the entire entity body may be compressed in transit (e.g. using GZip [41]) if the application protocol supports this."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- The Content-Type header of the entity shall be multipart/related as specified in RFC 2387 [38]."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- The root body part of the entity shall be a User Service Descriptions document as defined in clause 5.2.2."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- The type parameter of this root body part shall be present as specified in RFC 2387 [38] and shall be set to the MIME content type of the User Service Descriptions document specified in clause E.2."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- The User Service Descriptions document shall be the first body part of the multipart/related entity, and hence the start parameter specified in RFC 2387 [38] should be absent. If present, the start parameter shall be set to the content-id of the MBS User Service Description body part."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- Every other body part in the entity shall have a URI indicated in its Content-Location header per RFC 2557 [39] so that it may be cross-referenced by other resources in the same entity. The value of this header may be an absolute URI, or it may be expressed as a path that can be resolved relative to the base URI of the enclosing body part using the rules specified in clause 5 of [39]."
 * TS 26.517 V19.3.0 clause 5.3.1A: "- The User Service Descriptions document shall not use external references to any resource that it directly references."
 * TS 26.517 V19.3.0 clause 5.3.1A: "The User Service Descriptions Bundle includes a single MBS User Service Descriptions document as well as dependent Service Description document(s) directly referenced by the MBS User Service Description(s) included in that document. Each associated resource included in the User Service Bundle shall have a URL and shall have a MIME content type."
 * TS 26.517 V19.3.0 clause 5.1A: "- The MIME type of the User Service Description document is specified in clause E.2."
 * TS 26.517 V19.3.0 clause 5.1A: "- The encoding of the User Service Description document shall be UTF-8 as defined in IETF RFC 3629 [26]."
 * TS 26.517 V19.3.0 clause 5.1A: "- The extension of the schemas specified in clause A.2, in particular the addition of information elements, is reserved to 3GPP."
 * TS 26.517 V19.3.0 Table E.2.1-1: "MIME subtype name | 3gpp-mbs-user-service-descriptions+json"
 * TS 26.517 V19.3.0 Table E.2.1-1: "Required parameters | version (see clause E.2.3 of 3GPP TS 26.517)."
 * TS 26.517 V19.3.0 Table E.2.2-1: "Parameter value | Optional attribute indicating one or more profiles to which the resource representation claims conformance. The contents of this attribute shall conform to either the pro-simple or pro-fancy productions specified in clause 4.5 of IETF RFC 6381. The value is a fully-qualified term identifier URI from a controlled vocabulary. The set of profile identifiers indicated in this parameter should match the set indicated in the profiles attribute of the corresponding User Service Description."
 * TS 26.517 V19.3.0 Table C.2-1: "urn:3GPP:26517:17:baseline | Baseline MBS Distribution Session Profile | TS 26.517, clause 12.4 | Thomas Stockhammer tsto@qti.qualcomm.com | None."
 * TS 26.517 V19.3.0 clause 9.2.2: "{apiRoot}/3gpp-mbs-user-service-discovery/{apiVersion}/"
 * TS 26.517 V19.3.0 clause 9.2.2: "The operations and the corresponding HTTP methods in table 9.2.2-1 are supported through the above API base path. In each case, the sub-resource path specified in the second column shall be appended to the URL base path. The provisions of clause 8.2.3.4 shall apply to all operations."
 * TS 26.517 V19.3.0 Table 9.2.2-1: "Discover User Service Descriptions | user-service-descriptions?{queryParameters} | GET | Used to discover a set of User Service Descriptions that match a set of filtering criteria corresponding to at least one of the query parameters specified in table 9.2.2-2. Multiple query parameters may be concatenated using the ampersand ('&') character as a separator with the resulting semantics of logical conjunction (i.e., Boolean AND). It is an error to invoke this operation with no query parameters. A User Service Descriptions Bundle (see clause 9.2.3.1) is returned containing User Service Descriptions matching all of the specified filtering criteria and their dependent resources, which may be empty if none match all of the criteria."
 * TS 26.517 V19.3.0 Table 9.2.2-1: "Retrieve User Service Description | user-service-descriptions/{externalServiceId} | GET | The {externalServiceId} uniquely identifies a single User Service Description resource in the MBS AF. If the requested User Service is known to the MBS AF, a User Service Descriptions Bundle (see clause 9.2.3.2) is returned comprising a single User Service Description and its dependent resources. Otherwise, a suitable HTTP error response code is returned."
 * TS 26.517 V19.3.0 clause 9.2.3.1: "The HTTP response message shall convey a User Service Descriptions Bundle Entity as specified in clause 5.3.1A in which the root body part is a User Service Descriptions document that includes a User Service Description for each User Service that matches the filtering criteria. This response message shall conform to the following requirements:"
 * TS 26.517 V19.3.0 clause 9.2.3.2: "The HTTP response message shall convey a User Service Bundle Entity as specified in clause 5.3.1A in which the root body part is a User Service Descriptions document that includes a single User Service Description. This response message shall conform to the following requirements:"
 * TS 26.517 V19.3.0 clause 8.2.3.4: "All responses from the MBS AF that carry a resource message body shall include:"
 * TS 26.517 V19.3.0 clause 8.2.3.4: "- a strong entity tag for the resource, conveyed in an ETag response header per clause 8.8.3 of RFC 9110 [19],"
 * TS 26.517 V19.3.0 clause 5.2.2: "The MBS User Service Descriptions document conveys one or more User Service Description objects. Table 5.2.2-1 provides the detailed semantics for the UserServiceDescriptions data type that conveys these objects."
 * TS 26.517 V19.3.0 clause 5.1.1: "Each User Service Description object shall include at least one Distribution Service Description object describing the set of MBS Distribution Sessions currently associated with the MBS User Service Session."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "class | Uri | M | 1 | The Service class of the MBS User Service as defined in table 4.5.7-1 of TS 26.502 [6]. The value is expressed as a fully-qualified term identifier URI."
 * TS 26.517 V19.3.0 Table 5.2.3-1: "serviceScheduleDescriptions | array(ServiceScheduleDescription) | O | 1..N | The Active periods of the MBS User Data Ingest Session as defined in clause 4.5.5 of TS 26.502 [6]. An array of service schedules indicating when the MBS User Service is scheduled to be active (see clause 5.2.7). If omitted, the MBS User Service is always active (see NOTE)."
 * TS 26.517 V19.3.0 Table 5.2.4-1: "distributionMethod | DistributionMethod | M | 1 | The distribution method used for this MBS Distribution Session. For details, refer to table 5.2.4-2."
 * TS 26.517 V19.3.0 clause 5.2.4: "If the applicationServiceDescriptions array is present:"
 * TS 26.517 V19.3.0 Table 5.2.6-1: "entryPointLocator | Uri | M | 1 | Reference to an Application Service Entry Point document, for example to a DASH MPD."
 * TS 26.517 V19.3.0 Table 5.2.6-1: "contentType | string | M | 1 | Format of the document referenced by entryPointLocator. This shall be a MIME content type, for example application/dash+xml."
 * TS 26.517 V19.3.0 Table 5.2.7-1: "version | integer | M | 1 | The version number of this scheduled MBS User Service Session instance. The value increases monotonically whenever a change to the remaining properties needs to be signalled to the MBS Client. Minimum value: 1."
 * TS 26.502 V19.6.0 clause 5.3A: "3. The MBSF creates the MBS Distribution Session in the MBSTF by invoking the Nmbstf_MBSDistributionSession_Create service operation at reference point Nmb2. This is a mirror of the entity in the MBSF (see clause 4.5.6). The Object Distribution Method and carousel operating mode are indicated. Either push- or pull-based object acquisition may be provisioned. A single object acquisition identifier is provisioned. In the case of pull-based object acquisition, this is the path, relative to the Object ingest base URL, of an object manifest resource available for retrieval from the MBS AF. In the case of push-based object acquisition it is a URL path, relative to the Object ingest base URL, to which the object manifest will be published by the MBSF."
 * TS 26.502 V19.6.0 clause 5.4: "For both pull- and push-based acquisition, the MBS User Service Announcement itself is pulled from the MBS AF by the MBSTF at reference point MBS-11 as directed by the object manifest for inclusion in the MBS User Service Announcement Channel carousel, as defined in clause 4.3.3.2. In addition, the object manifest may direct the MBSTF to fetch ancillary objects (e.g., Application Service Entry Point documents referenced by the MBS User Service Announcement and/or MPEG-DASH initialisation segments) for inclusion in the MBS User Service Announcement Channel carousel."
 */

#include "MbsfPeers.hh"
#include "standin_json_server.hh"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <thread>

using namespace daemonharness;

static const char *const MBSTF = "/nmbstf-distsession/v1/dist-sessions";
static const char *const API = "/nmbsf-mbs-ud-ingest/v1/sessions";
static const char *const DISCOVERY = "/3gpp-mbs-user-service-discovery/v1/";
static const char *const USD_TYPE = "application/3gpp-mbs-user-service-descriptions+json";
static const char *const CLASS_A = "urn:oma:bcast:oma_bsc:st:1.0";
static const char *const CLASS_A_QUERY = "service-class=urn%3Aoma%3Abcast%3Aoma_bsc%3Ast%3A1.0";
static const char *const BASELINE_QUERY = "profile=urn%3A3GPP%3A26517%3A17%3Abaseline";

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1200).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

static size_t countOf(const std::string &text, const std::string &needle)
{
    size_t n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) n++;
    return n;
}

/* The text of the JSON array that is the value of the member \p name of \p json, empty when there is none. */
static std::string arrayMember(const std::string &json, const std::string &name)
{
    const auto at = json.find("\"" + name + "\":");
    if (at == std::string::npos) return std::string();
    const size_t i = json.find('[', at);
    if (i == std::string::npos) return std::string();
    int depth = 0;
    bool in_string = false;
    for (size_t j = i; j < json.size(); j++) {
        const char c = json[j];
        if (in_string) { if (c == '\\') j++; else if (c == '"') in_string = false; continue; }
        if (c == '"') in_string = true;
        else if (c == '[') depth++;
        else if (c == ']' && --depth == 0) return json.substr(i, j - i + 1);
    }
    return std::string();
}

/* The objects that are the elements of the JSON array \p array. */
static std::vector<std::string> elementsOf(const std::string &array)
{
    std::vector<std::string> objects;
    int depth = 0;
    bool in_string = false;
    size_t begin = 0;
    for (size_t j = 1; j < array.size(); j++) {
        const char c = array[j];
        if (in_string) { if (c == '\\') j++; else if (c == '"') in_string = false; continue; }
        if (c == '"') in_string = true;
        else if (c == '{') { if (depth++ == 0) begin = j; }
        else if (c == '}' && --depth == 0) objects.push_back(array.substr(begin, j - begin + 1));
    }
    return objects;
}

/* The names of the members of the JSON object \p object, at its top level. */
static std::set<std::string> keysOf(const std::string &object)
{
    std::set<std::string> keys;
    int depth = 0;
    bool in_string = false;
    size_t start = 0;
    for (size_t j = 0; j < object.size(); j++) {
        const char c = object[j];
        if (in_string) {
            if (c == '\\') { j++; continue; }
            if (c == '"') {
                in_string = false;
                if (depth == 1) {
                    size_t k = j + 1;
                    while (k < object.size() && std::isspace(static_cast<unsigned char>(object[k]))) k++;
                    if (k < object.size() && object[k] == ':') keys.insert(object.substr(start + 1, j - start - 1));
                }
            }
            continue;
        }
        if (c == '"') { in_string = true; start = j; }
        else if (c == '{' || c == '[') depth++;
        else if (c == '}' || c == ']') depth--;
    }
    return keys;
}

/* A part of a multipart/related body. */
struct Part {
    std::map<std::string, std::string> headers;   /* names in lower case */
    std::string body;
};

/* The parameter \p name of the header value \p value (Content-Type), without the quotes; empty when it is not there. */
static std::string parameterOf(const std::string &value, const std::string &name)
{
    std::smatch found;
    if (std::regex_search(value, found, std::regex(";\\s*" + name + "\\s*=\\s*(\"([^\"]*)\"|([^;\\s]*))"))) return found[2].matched ? found[2].str() : found[3].str();
    return std::string();
}

/* The parts of the multipart body of \p reply, split at the boundary that its Content-Type names. */
static std::vector<Part> partsOf(const Reply &reply)
{
    std::vector<Part> parts;
    const std::string boundary = parameterOf(reply.header("content-type"), "boundary");
    if (boundary.empty()) return parts;
    const std::string delimiter = "--" + boundary;
    const std::string &body = reply.body;
    size_t at = body.find(delimiter);
    while (at != std::string::npos) {
        if (body.compare(at + delimiter.size(), 2, "--") == 0) break;
        const size_t line_end = body.find('\n', at);
        if (line_end == std::string::npos) break;
        const size_t next = body.find(delimiter, line_end + 1);
        if (next == std::string::npos) break;
        std::string chunk = body.substr(line_end + 1, next - line_end - 1);
        if (chunk.size() >= 2 && chunk.compare(chunk.size() - 2, 2, "\r\n") == 0) chunk.resize(chunk.size() - 2);
        else if (!chunk.empty() && chunk.back() == '\n') chunk.pop_back();
        size_t split = chunk.find("\r\n\r\n"), skip = 4;
        if (split == std::string::npos) { split = chunk.find("\n\n"); skip = 2; }
        Part part;
        const std::string head = split == std::string::npos ? chunk : chunk.substr(0, split);
        part.body = split == std::string::npos ? std::string() : chunk.substr(split + skip);
        std::istringstream lines(head);
        std::string line;
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string name = line.substr(0, colon), value = line.substr(colon + 1);
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
            while (!value.empty() && value.front() == ' ') value.erase(value.begin());
            part.headers[name] = value;
        }
        parts.push_back(part);
        at = next;
    }
    return parts;
}

static std::string headerOf(const Part &part, const std::string &name)
{
    const auto found = part.headers.find(name);
    return found == part.headers.end() ? std::string() : found->second;
}

/* Whether \p text is well-formed UTF-8 as RFC 3629 has it: no overlong form, no surrogate, nothing above U+10FFFF. */
static bool isUtf8(const std::string &text)
{
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = text[i];
        size_t extra = 0;
        unsigned long code = 0;
        if (c < 0x80) { i++; continue; }
        else if (c >= 0xC2 && c <= 0xDF) { extra = 1; code = c & 0x1F; }
        else if (c >= 0xE0 && c <= 0xEF) { extra = 2; code = c & 0x0F; }
        else if (c >= 0xF0 && c <= 0xF4) { extra = 3; code = c & 0x07; }
        else return false;
        if (i + extra >= text.size()) return false;
        for (size_t k = 1; k <= extra; k++) {
            const unsigned char cc = text[i + k];
            if ((cc & 0xC0) != 0x80) return false;
            code = (code << 6) | (cc & 0x3F);
        }
        if ((extra == 2 && code < 0x800) || (extra == 3 && code < 0x10000) || (code >= 0xD800 && code <= 0xDFFF) || code > 0x10FFFF) return false;
        i += extra + 1;
    }
    return true;
}

static std::string percentDecoded(const std::string &text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '%' && i + 2 < text.size() && std::isxdigit(static_cast<unsigned char>(text[i + 1])) && std::isxdigit(static_cast<unsigned char>(text[i + 2]))) {
            out += static_cast<char>(std::stoi(text.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

/* The date and time \p at, as the date-time of the OpenAPI specifications has it. */
static std::string isoAt(std::time_t at)
{
    std::tm parts{};
    gmtime_r(&at, &parts);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &parts);
    return text;
}

/* An MBS User Service of the broadcast type; its identifier. The name has a letter that is not ASCII. */
static std::string createService(unsigned port, const std::string &ids, const std::string &service_class, const std::string &modes)
{
    const Reply reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
        "{\"extServiceIds\":[" + ids + "],\"servClass\":\"" + service_class + "\",\"servType\":\"BROADCAST\",\"servAnnModes\":[" + modes + "],"
        "\"servNameDescs\":[{\"language\":\"fra\",\"servName\":\"\xC3\x89" "coute en direct\",\"servDescrip\":\"\xC3\x89mission\"}],\"mainServLang\":\"fra\"}");
    return reply.status == 201 ? createdId(reply) : std::string();
}

/* The PUT of \p body to \p path, repeated until the answer is 200 and has the announcement with \p locators Session Descriptions, for at most \p seconds; the last answer. */
static Reply putUntilAnnounced(unsigned port, const std::string &path, const std::string &body, size_t locators, int seconds)
{
    Reply last;
    const auto begin = std::chrono::steady_clock::now();
    do {
        last = request(port, "PUT", path, body);
        if (last.status == 200 && countOf(last.body, "\"sessionDescriptionLocator\"") == locators && last.body.find("\"mbsUserServiceAnmt\"") != std::string::npos) return last;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    } while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds));
    return last;
}

/* The GET at the MBS AF of the daemon, which asks for the bundle. */
static Reply getAtMbsAf(const std::string &path, const std::vector<std::string> &headers = {})
{
    std::vector<std::string> all{"Accept: multipart/related"};
    all.insert(all.end(), headers.begin(), headers.end());
    return request(g_mbsafPort, "GET", path, "", "application/json", all, true);
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-usd-bundle");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    /* The Object ingest base URL that the stand-in MBSTF gives is a server of HTTP/1.1, which is what the MBSF's client for the object manifest speaks. */
    StandInJsonServer ingest;
    if (!ingest.start()) { std::printf("the stand-in ingest server did not start\n"); return 2; }
    ingest.answer(204, "");
    peers.objDistributionDataExtra = "\"objIngestBaseUrl\":\"" + ingest.url() + "/ingest/\"";
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30,
        "  actPeriodGoToEstablishedState: 1000\n"
        "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n"
        "  userServiceAnnouncement:\n    mbr: 1 Mbps\n    ssmSourceAddress: 10.0.0.2\n    ssmDestinationAddress: 232.1.1.2\n    ssmPort: 4001\n    docRoot: " + g_dir + "/docroot\n"
        "  objectRepairParameters:\n    objectRepairBaseLocator: http://127.0.0.1:9/repair\n    offsetTime: 2\n    randomTimePeriod: 5\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");

        /* An MBS User Service with two service identifiers, whose Ingest Session has a streaming Object Distribution Session and a packet one, with two active periods that
         * are far in the future; and a service of another class with a packet session and no active period. */
        const std::string service_a = createService(port, "\"urn:example:n1a\",\"urn:example:n1b\"", CLASS_A, "\"VIA_MBS_5\",\"VIA_MBS_DISTRIBUTION_SESSION\",\"PASSED_BACK\"");
        const std::string service_c = createService(port, "\"urn:example:n1c\"", "urn:example:other-class", "\"VIA_MBS_5\"");
        const std::string service_d = createService(port, "\"urn:example:n1d\"", "urn:example:area-class", "\"VIA_MBS_5\"");
        check(!service_a.empty() && !service_c.empty() && !service_d.empty(), "the three MBS User Services are created");
        const std::string stream = "{\"maxContBitRate\":\"2 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\","
            "\"objAcqIds\":[\"live/manifest.mpd\"],\"objIngUri\":\"http://127.0.0.1:9/ingest/\"}}";
        const std::time_t now = std::time(nullptr);
        const std::time_t start1 = now + 600, stop1 = now + 630, start2 = now + 660, stop2 = now + 690;
        const std::string windows = "\"actPeriods\":[{\"startTime\":\"" + isoAt(start1) + "\",\"stopTime\":\"" + isoAt(stop1) + "\"},{\"startTime\":\"" + isoAt(start2) + "\",\"stopTime\":\"" + isoAt(stop2) + "\"}]";
        const std::string infos_a = "\"S1\":" + stream + ",\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000051"));
        const std::string body_a = ingestBody(service_a, infos_a, windows);
        const Reply created_a = request(port, "POST", API, body_a);
        check(created_a.status == 201, "the Ingest Session of the first service is created (got " + std::to_string(created_a.status) + ")");
        const std::string path_a = pathOf(created_a.header("location"));
        const std::string body_c = ingestBody(service_c, "\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000052")));
        const Reply created_c = request(port, "POST", API, body_c);
        check(created_c.status == 201, "the Ingest Session of the second service is created (got " + std::to_string(created_c.status) + ")");
        /* A service whose broadcast Distribution Session has a target service area, two tracking areas, and an MBS FSA identifier. */
        auto area = [](const char *first, const char *second) {
            return std::string("\"tgtServAreas\":{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"") + first + "\"},{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"" + second + "\"}]}";
        };
        const std::string service_info = "\"mbsServInfo\":{\"mbsMediaComps\":{\"1\":{\"mbsMedCompNum\":1,\"mbsFlowDescs\":[\"permit out 17 from 10.0.0.1 to 232.1.1.1 5000\"],\"mbsQoSReq\":{\"5qi\":9,\"maxBitRate\":\"2 Mbps\"}}}}";
        const std::string body_d = ingestBody(service_d, "\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000053") + "," + area("000001", "000002") + ",\"mbsFSAId\":\"A1B2C3\"," + service_info));
        const Reply created_d = request(port, "POST", API, body_d);
        check(created_d.status == 201, "the Ingest Session of the third service, with a target service area, is created (got " + std::to_string(created_d.status) + ")");
        const std::string path_d = pathOf(created_d.header("location"));
        const Reply announced_a = putUntilAnnounced(port, path_a, body_a, 2, 60);
        const Reply announced_c = putUntilAnnounced(port, pathOf(created_c.header("location")), body_c, 1, 60);
        check(announced_a.status == 200 && countOf(announced_a.body, "\"sessionDescriptionLocator\"") == 2 && announced_c.status == 200, "the Distribution Sessions are established and announced");

        /* The three ways that the bundle is delivered: MBS-8 (passed back to the Application Provider), MBS-5 (the discovery API) and MBS-4-MC (the carousel). */
        check(announced_a.body.find("\"mbsUserServiceAnmtUrl\"") != std::string::npos && announced_a.body.find("\"mbsUserServiceAnmt\"") != std::string::npos,
              "1f5193a0797e the bundle is delivered via application-private means at MBS-8: the MBSF passes the announcement and its URL back to the MBS Application Provider");

        /* Discover User Service Descriptions. */
        const std::string root = std::string(DISCOVERY) + "user-service-descriptions";
        const Reply discover = getAtMbsAf(root + "?" + CLASS_A_QUERY);
        std::printf("INFO: discover: %ld %s\n", discover.status, discover.header("content-type").c_str());
        check(discover.answered && discover.status == 200,
              "13143d328710 9f81b66d3e34 5d65b24adad4 3e923b0dc6c3 the Discover operation, GET of user-service-descriptions with the query appended to the URL base path {apiRoot}/3gpp-mbs-user-service-discovery/v1/, is answered 200 (got " +
                  std::to_string(discover.status) + ")");
        check(getAtMbsAf(root).status == 400, "5d65b24adad4 it is an error to invoke the Discover operation with no query parameters: 400");
        check(getAtMbsAf(root + "?" + CLASS_A_QUERY + "&" + BASELINE_QUERY).status == 200,
              "5d65b24adad4 query parameters are concatenated with the ampersand: the service class and the conformance profile together are accepted");
        check(getAtMbsAf(root + "?" + CLASS_A_QUERY + "&profile=urn%3Aexample%3Aunknown-profile").status == 204,
              "5d65b24adad4 the filtering criteria are a logical conjunction: a service of the class whose sessions do not have the profile does not match, and no service matches");
        {
            const Reply other_class = getAtMbsAf(root + "?service-class=urn%3Aexample%3Aother-class");
            const std::vector<Part> p = partsOf(other_class);
            const std::vector<std::string> usd = p.empty() ? std::vector<std::string>() : elementsOf(arrayMember(p[0].body, "userServiceDescriptions"));
            check(other_class.status == 200 && usd.size() == 1 && usd[0].find("urn:example:n1c") != std::string::npos && usd[0].find("urn:example:n1a") == std::string::npos,
                  "5d65b24adad4 181889ef621e the Discover operation selects the User Service Descriptions that are tagged with the supplied service class, and only those");
        }
        const Reply post_discover = request(g_mbsafPort, "POST", root + "?" + CLASS_A_QUERY, "{}", "application/json", {}, true);
        check(post_discover.answered && post_discover.status == 405 && matches(post_discover.header("allow"), "GET"),
              "13143d328710 the operations are supported with the HTTP method that table 9.2.2-1 allows, GET: another method is answered 405 with Allow: GET (got " + std::to_string(post_discover.status) + ")");

        /* Retrieve User Service Description. */
        const Reply retrieve = getAtMbsAf(root + "/urn%3Aexample%3An1a");
        std::printf("INFO: retrieve: %ld %s\n", retrieve.status, retrieve.header("content-type").c_str());
        check(retrieve.answered && retrieve.status == 200,
              "13143d328710 9f81b66d3e34 741399e606be the Retrieve operation, GET of user-service-descriptions/{externalServiceId} appended to the URL base path, is answered 200 (got " + std::to_string(retrieve.status) + ")");
        check(getAtMbsAf(root + "/urn%3Aexample%3An1b").status == 200 && getAtMbsAf(root + "/urn%3Aexample%3Anot-known").status == 404,
              "741399e606be the externalServiceId identifies a single User Service Description: each of its identifiers finds it, and one that is not known is an HTTP error, 404");

        const std::vector<Part> discover_parts = partsOf(discover);
        const std::vector<Part> retrieve_parts = partsOf(retrieve);
        for (int which = 0; which < 2; which++) {
            const Reply &reply = which == 0 ? discover : retrieve;
            const std::vector<Part> &parts = which == 0 ? discover_parts : retrieve_parts;
            const std::string what = which == 0 ? "the Discover response" : "the Retrieve response";
            const std::string content_type = reply.header("content-type");
            const std::string doc = parts.empty() ? std::string() : parts[0].body;
            std::printf("INFO: %s: %s\n  document: %s\n", what.c_str(), content_type.c_str(), doc.c_str());

            check(content_type.rfind("multipart/related", 0) == 0 && !parameterOf(content_type, "boundary").empty(),
                  "39d373026cc2 ba0fd6b69e4b " + what + " is one entity whose Content-Type is multipart/related, with its boundary (" + content_type + ")");
            const std::string first_type = parts.empty() ? std::string() : headerOf(parts[0], "content-type");
            check(!first_type.empty() && percentDecoded(parameterOf(content_type, "type")) == first_type.substr(0, first_type.find(';')) &&
                      parameterOf(content_type, "type") == USD_TYPE,
                  "e17f47d9b517 the type parameter of the root body part is present and is the MIME content type of the User Service Descriptions document (got " + parameterOf(content_type, "type") + ")");
            check(parts.size() >= 1 && first_type.rfind(USD_TYPE, 0) == 0 && keysOf(doc).count("userServiceDescriptions") == 1 &&
                      (parameterOf(content_type, "start").empty() || parameterOf(content_type, "start") == headerOf(parts[0], "content-id")),
                  "65f682af4e80 fe2d7cd8bb7b the User Service Descriptions document is the first body part, and the start parameter is absent or is its content-id (got start=" +
                      parameterOf(content_type, "start") + ")");
            const std::vector<std::string> usds = elementsOf(arrayMember(doc, "userServiceDescriptions"));
            check(!usds.empty(), "d501a0bb2bb9 the User Service Descriptions document contains one or more User Service Description objects");
            check(which == 1 ? usds.size() == 1 : usds.size() == 1 && usds[0].find("urn:example:n1a") != std::string::npos,
                  which == 1 ? std::string("de98291e18e6 741399e606be the root document of the Retrieve response includes a single User Service Description")
                             : std::string("181889ef621e the root document of the Discover response has a User Service Description for each User Service that matches (here the one of the class)"));

            /* The body parts. */
            std::set<std::string> locations;
            bool all_located = parts.size() > 1, all_typed = !parts.empty() && !first_type.empty(), distinct = true;
            for (size_t i = 1; i < parts.size(); i++) {
                const std::string location = headerOf(parts[i], "content-location");
                all_located = all_located && !location.empty() && location.find(' ') == std::string::npos;
                all_typed = all_typed && !headerOf(parts[i], "content-type").empty();
                distinct = distinct && locations.insert(location).second;
            }
            check(parts.size() == 3 && distinct, "f82ffbcf3bd6 ba0fd6b69e4b 9ca6ff7f4c5b " + what + " has the document and each dependent resource, the Session Description of each of the two Distribution Sessions, as a distinct body part (got " +
                                                      std::to_string(parts.size()) + " parts)");
            check(all_located, "215ff87389a9 every other body part has a URI in its Content-Location header, which is a path that can be resolved relative to the base URI");
            check(all_typed && all_located, "2ae9af65577e each resource of the bundle has a URL (its Content-Location) and a MIME content type (its Content-Type)");
            const std::vector<std::string> sessions = usds.empty() ? std::vector<std::string>() : elementsOf(arrayMember(usds[0], "distributionSessionDescriptions"));
            bool internal = !sessions.empty();
            for (const std::string &s : sessions) {
                const std::string locator = stringMember(s, "sessionDescriptionLocator");
                /* The locator is an absolute URL (case 0c05789bdac4), which is the Content-Location of the body part that holds the document: the reference stays within the entity. */
                internal = internal && !locator.empty() && locations.count(locator) == 1;
            }
            check(internal && sessions.size() == locations.size(),
                  "44eca1568b7d the User Service Descriptions document uses no external reference to a resource that it directly references: the sessionDescriptionLocator of each Distribution Session Description is the Content-Location of a body part of the entity");
            check(which == 1 && sessions.size() == 2 ? true : sessions.size() == 2, "d738c6122e0e each User Service Description object includes the Distribution Session Descriptions of the MBS Distribution Sessions that its MBS User Service Session has (two here, got " +
                                                                                            std::to_string(sessions.size()) + ")");
        }

        /* The document and its media type. */
        const std::string first_type = discover_parts.empty() ? std::string() : headerOf(discover_parts[0], "content-type");
        const std::string doc = discover_parts.empty() ? std::string() : discover_parts[0].body;
        check(first_type.rfind(std::string(USD_TYPE) + ";", 0) == 0, "8d8a4c21ac95 d6049b42c645 the User Service Descriptions document is identified with the MIME media type application/3gpp-mbs-user-service-descriptions+json (got " + first_type + ")");
        check(parameterOf(first_type, "version") == "Rel19", "c1bb55fd325f d6049b42c645 8d8a4c21ac95 the version parameter contains the value Rel19 (got " + parameterOf(first_type, "version") + ")");
        {
            const std::string profiles_part = first_type.find(";profiles*=") != std::string::npos ? first_type.substr(first_type.find(";profiles*=") + 11) : std::string();
            const std::string value = profiles_part.substr(0, profiles_part.find(';'));
            check(matches(value, "^''[A-Za-z0-9%._~-]+$") && percentDecoded(value.substr(2)) == "urn:3GPP:26517:17:baseline",
                  "d6049b42c645 9c35718f2984 the profiles parameter includes the fully-qualified term identifier of table C.2-1 (urn:3GPP:26517:17:baseline), in the pro-fancy form (got " + value + ")");
        }
        check(isUtf8(doc) && doc.rfind("\xEF\xBB\xBF", 0) != 0 && (doc.find("\xC3\x89" "coute en direct") != std::string::npos || doc.find("\\u00c9coute en direct") != std::string::npos || doc.find("\\u00C9coute en direct") != std::string::npos) &&
                  doc.find("\xC9" "coute") == std::string::npos,
              "f038b7449033 the User Service Descriptions document is encoded in UTF-8: well-formed, with no byte order mark, and the name with a letter that is not ASCII is that letter in UTF-8");

        /* The document has the properties that the schema of clause A.2 has, and no other. */
        {
            const std::set<std::string> root_keys{"version", "userServiceDescriptions"};
            const std::set<std::string> usd_keys{"serviceIds", "class", "names", "descriptions", "serviceLanguage", "distributionSessionDescriptions", "serviceScheduleDescriptions"};
            const std::set<std::string> dsd_keys{"distributionMethod", "conformanceProfiles", "sessionDescriptionLocator", "applicationServiceDescriptions", "inSessionObjectRepairParameters",
                                                 "postSessionObjectRepairParameters", "availabilityInfos", "securityDescription", "timeSynchronizationParameters"};
            const std::set<std::string> app_keys{"entryPointLocator", "contentType"};
            const std::set<std::string> schedule_keys{"id", "version", "start", "stop", "repetitionRule", "cancelled"};
            auto within = [](const std::set<std::string> &keys, const std::set<std::string> &allowed) { return std::includes(allowed.begin(), allowed.end(), keys.begin(), keys.end()); };
            bool only_known = within(keysOf(doc), root_keys);
            for (const std::string &usd : elementsOf(arrayMember(doc, "userServiceDescriptions"))) {
                only_known = only_known && within(keysOf(usd), usd_keys);
                for (const std::string &dsd : elementsOf(arrayMember(usd, "distributionSessionDescriptions"))) {
                    only_known = only_known && within(keysOf(dsd), dsd_keys);
                    for (const std::string &app : elementsOf(arrayMember(dsd, "applicationServiceDescriptions"))) only_known = only_known && within(keysOf(app), app_keys);
                }
                for (const std::string &schedule : elementsOf(arrayMember(usd, "serviceScheduleDescriptions"))) only_known = only_known && within(keysOf(schedule), schedule_keys);
            }
            check(only_known, "c956141bd0e0 the User Service Descriptions document adds no information element to the schema of clause A.2.1: every property of its objects is one that the pinned schema (TS26517_MBSUserServiceAnnouncement.yaml of V19.3.0) has");
        }

        /* The properties of the User Service Description. */
        const std::vector<std::string> usds = elementsOf(arrayMember(doc, "userServiceDescriptions"));
        const std::string usd = usds.empty() ? std::string() : usds[0];
        check(stringMember(usd, "class") == CLASS_A, "9c07c3a6c760 class is the Service class of the MBS User Service, a fully-qualified term identifier URI (got " + stringMember(usd, "class") + ")");
        const std::vector<std::string> dsds = elementsOf(arrayMember(usd, "distributionSessionDescriptions"));
        std::string packet_dsd, object_dsd;
        for (const std::string &s : dsds) {
            if (matches(s, "\"distributionMethod\"\\s*:\\s*\"PACKET\"")) packet_dsd = s;
            if (matches(s, "\"distributionMethod\"\\s*:\\s*\"OBJECT\"")) object_dsd = s;
        }
        check(!packet_dsd.empty() && !object_dsd.empty() && dsds.size() == 2,
              "b652092a3d1d distributionMethod is the distribution method of each provisioned Distribution Session, OBJECT for the streaming session and PACKET for the other");
        const std::vector<std::string> apps = elementsOf(arrayMember(object_dsd, "applicationServiceDescriptions"));
        check(apps.size() == 1 && stringMember(apps[0], "entryPointLocator") == "http://127.0.0.1:9/ingest/live/manifest.mpd",
              "85ad7d804fe1 entryPointLocator of the member is the reference to the Application Service Entry Point document, the DASH MPD that the session is provisioned with");
        check(apps.size() == 1 && stringMember(apps[0], "contentType") == "application/dash+xml", "dc91b38436aa contentType of the member is the MIME content type of the document that the entryPointLocator references: application/dash+xml");
        bool app_only_object = true;
        for (const std::string &s : dsds) if (s.find("applicationServiceDescriptions") != std::string::npos && !matches(s, "\"distributionMethod\"\\s*:\\s*\"OBJECT\"")) app_only_object = false;
        check(app_only_object && packet_dsd.find("applicationServiceDescriptions") == std::string::npos,
              "885063a6df20 if the applicationServiceDescriptions array is present the distributionMethod of the DistributionSessionDescription is OBJECT: the packet session has none");
        {
            const std::string locator = stringMember(object_dsd, "sessionDescriptionLocator");
            std::string sdp;
            for (size_t i = 1; i < discover_parts.size(); i++) if (headerOf(discover_parts[i], "content-location") == locator) sdp = discover_parts[i].body;
            std::printf("INFO: Session Description of the object session (%s): %s\n", locator.c_str(), sdp.c_str());
            check(!locator.empty() && !sdp.empty() && matches(sdp, "(^|\n)v=0\r?\n") && matches(sdp, "(^|\n)c=IN IP4 232\\.1\\.1\\.1\r?\n"),
                  "dd29a43cd560 25fdc3597bdd 749630a17bfb the sessionDescriptionLocator of the Distribution Session Description with the entry point points to a Session Description document, of the MBS Distribution Session that delivers its objects (the multicast address of the traffic flow)");
        }

        /* The schedule: a Service Schedule Description for each active period, with its id and a version of at least 1; none for a service with no active period. */
        const std::vector<std::string> schedules = elementsOf(arrayMember(usd, "serviceScheduleDescriptions"));
        bool schedule_ok = schedules.size() == 2;
        std::map<std::string, int> versions;
        for (const std::string &s : schedules) {
            std::smatch found;
            const bool has_version = std::regex_search(s, found, std::regex("\"version\"\\s*:\\s*([0-9]+)")) && std::stoi(found[1]) >= 1;
            schedule_ok = schedule_ok && !stringMember(s, "id").empty() && has_version;
            if (has_version) versions[stringMember(s, "id")] = std::stoi(found[1]);
        }
        check(schedule_ok && schedules.size() == 2 && stringMember(schedules[0], "start").compare(0, 19, isoAt(start1), 0, 19) == 0 && stringMember(schedules[1], "stop").compare(0, 19, isoAt(stop2), 0, 19) == 0,
              "998c52417a41 8003c287183e ef45e9339477 serviceScheduleDescriptions has the active periods of the Ingest Session, one object for each, and the version of each is an integer of at least 1 (the minimum value)");
        {
            const Reply c_only = getAtMbsAf(root + "/urn%3Aexample%3An1c");
            const std::vector<Part> c_parts = partsOf(c_only);
            check(c_only.status == 200 && !c_parts.empty() && c_parts[0].body.find("serviceScheduleDescriptions") == std::string::npos,
                  "998c52417a41 the property is optional: a service with no active period has none, so that it is always active");
        }
        /* The version increases when a change has to be signalled: the first period is moved, the other is not. */
        {
            const std::string moved = "\"actPeriods\":[{\"startTime\":\"" + isoAt(start1 + 10) + "\",\"stopTime\":\"" + isoAt(stop1 + 10) + "\"},{\"startTime\":\"" + isoAt(start2) + "\",\"stopTime\":\"" + isoAt(stop2) + "\"}]";
            const Reply revised = request(port, "PUT", path_a, ingestBody(service_a, infos_a, moved));
            check(revised.status == 200, "the PUT that moves the first active period is answered 200 (got " + std::to_string(revised.status) + ")");
            std::vector<std::string> after;
            waitFor([&] {
                const Reply again = getAtMbsAf(root + "/urn%3Aexample%3An1a");
                const std::vector<Part> again_parts = partsOf(again);
                if (again.status != 200 || again_parts.empty()) return false;
                const std::vector<std::string> again_usds = elementsOf(arrayMember(again_parts[0].body, "userServiceDescriptions"));
                if (again_usds.empty()) return false;
                after = elementsOf(arrayMember(again_usds[0], "serviceScheduleDescriptions"));
                return after.size() == 2 && stringMember(after[0], "start").compare(0, 19, isoAt(start1 + 10), 0, 19) == 0;
            }, 40);
            std::smatch v0, v1;
            const bool read = after.size() == 2 && std::regex_search(after[0], v0, std::regex("\"version\"\\s*:\\s*([0-9]+)")) && std::regex_search(after[1], v1, std::regex("\"version\"\\s*:\\s*([0-9]+)"));
            check(read && stringMember(after[0], "id") == stringMember(schedules[0], "id") && std::stoi(v0[1]) > versions[stringMember(schedules[0], "id")] &&
                      stringMember(after[1], "id") == stringMember(schedules[1], "id") && std::stoi(v1[1]) == versions[stringMember(schedules[1], "id")],
                  "8003c287183e the value increases monotonically whenever a change to the object needs to be signalled: the period that moved has the same id and a higher version, the other is unchanged");
        }

        /* The HTTP provisions of clause 8.2.3.4 apply to both operations. */
        for (int which = 0; which < 2; which++) {
            const std::string path = which == 0 ? root + "?" + CLASS_A_QUERY : root + "/urn%3Aexample%3An1a";
            /* The schedule was moved above, so the earlier answers carry the entity tag of a representation that is gone: ask again. */
            const Reply reply = getAtMbsAf(path);
            const std::string etag = reply.header("etag");
            check(!etag.empty() && etag.rfind("W/", 0) != 0 && !reply.header("last-modified").empty() && matches(reply.header("cache-control"), "max-age=[0-9]+"),
                  std::string("da398730ac36 the ") + (which == 0 ? "Discover" : "Retrieve") + " response carries a strong entity tag, a Last-Modified and a Cache-Control: max-age (got ETag " + etag + ", Cache-Control " + reply.header("cache-control") + ")");
            const Reply not_modified = getAtMbsAf(path, {"If-None-Match: " + etag});
            check(!etag.empty() && not_modified.status == 304 && not_modified.header("etag") == etag,
                  std::string("da398730ac36 the ") + (which == 0 ? "Discover" : "Retrieve") + " operation supports the conditional GET with If-None-Match: the entity tag that it gave is answered 304 (got " + std::to_string(not_modified.status) + ")");
        }

        /* The availability of a Distribution Session in the announcement: the target service area and the MBS FSA identifier are conveyed in availabilityInfos, and the announcement is
         * built again when the Application Provider updates the service area. */
        {
            const Reply announced_d = putUntilAnnounced(port, path_d, body_d, 1, 60);
            check(announced_d.status == 200, "the Distribution Session of the service with the target service area is established and announced (got " + std::to_string(announced_d.status) + ")");
            auto availabilityOf = [&]() {
                const Reply got = getAtMbsAf(root + "/urn%3Aexample%3An1d");
                const std::vector<Part> parts = partsOf(got);
                if (got.status != 200 || parts.empty()) return std::string();
                const std::vector<std::string> usds = elementsOf(arrayMember(parts[0].body, "userServiceDescriptions"));
                return usds.empty() ? std::string() : arrayMember(usds[0], "availabilityInfos");
            };
            const std::string before = availabilityOf();
            bool flow_sent = false;
            for (const auto &r : peers.requests("POST", "/nmbsmf-mbssession/v1/mbs-sessions")) flow_sent = flow_sent || matches(r.body, "\"mbsFlowDescs\"\\s*:\\s*\\[\\s*\"permit out 17 from 10\\.0\\.0\\.1 to 232\\.1\\.1\\.1 5000\"");
            const std::string d_id = path_d.substr(path_d.rfind('/') + 1);
            check(waitFor([&] { for (const auto &r : peers.requestsTo("POST", MBSTF)) if (stringMember(objectMember(r.body, "distSession"), "notifyCorrelationId").rfind(d_id, 0) == 0) return true; return false; }, 30),
                  "8c5cc950f32f the MBSTF is used when the MBSF is used: the MBSF has the MBSTF create the Distribution Session of the Ingest Session");
            /* A TAC is four or six hexadecimal digits, so 0001 and 000001 are the same code: the service area is compared by the code and not by the number of digits that carry it. */
            bool area_sent = false;
            for (const auto &r : peers.requests("POST", "/nmbsmf-mbssession/v1/mbs-sessions")) area_sent = area_sent || (matches(r.body, "\"taiList\"") && matches(r.body, "\"tac\"\\s*:\\s*\"(00)?0001\"") && matches(r.body, "\"tac\"\\s*:\\s*\"(00)?0002\""));
            check(area_sent, "10d5dff44d61 the MBS service area that the MBSF, an AF of the trusted domain, gives the MB-SMF is a TAI list");
            check(flow_sent, "41f51fe7684f the information of a data flow, its flow description, is provided for the media component: the MBSF gives the MB-SMF the flow description that the Application Provider gave");
            check(!before.empty() && matches(before, "\"mbsFSAId\"\\s*:\\s*\"A1B2C3\"") && matches(before, "\"targetServiceAreas\"") && matches(before, "\"tac\"\\s*:\\s*\"000002\"") && !matches(before, "\"tac\"\\s*:\\s*\"000003\""),
                  "c8865a254bad 53d1bf46468e the announcement of a Distribution Session that has a target service area and an MBS FSA identifier has availabilityInfos, with the target service areas and the identifier");
            const Reply updated_d = request(port, "PUT", path_d, ingestBody(service_d, "\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000053") + "," + area("000001", "000003") + ",\"mbsFSAId\":\"A1B2C3\"," + service_info)));
            check(updated_d.status == 200, "the Application Provider updates the target service area (got " + std::to_string(updated_d.status) + ")");
            check(waitFor([&peers] { for (const auto &r : peers.requests("PATCH", "/nmbsmf-mbssession/v1/mbs-sessions/")) if (matches(r.body, "\"tac\"\\s*:\\s*\"(00)?0003\"")) return true; return false; }, 60),
                  "167ec81f915e a222797f8523 the MBS service area is updated by the AF for a broadcast MBS session: the MBSF, the AF of the MB-SMF, gives the updated service area in an update of the MBS Session");
            check(waitFor([&] { return matches(availabilityOf(), "\"tac\"\\s*:\\s*\"000003\""); }, 60) && !matches(availabilityOf(), "\"tac\"\\s*:\\s*\"000002\""),
                  "b80e3117f9f7 53d1bf46468e e7e63b65d774 the AF providing the updated service area informs the UEs by a service announcement: the announcement is built again and carries the new target service area");
        }

        /* Object repair, as the operator configured it: a Distribution Session of the Object Distribution Method that is not a stream has the parameters of the repair after the session, with
         * the back-off that the MBSF assigns; the stream of the first service has none. */
        {
            const std::string service_e = createService(port, "\"urn:example:n1e\"", "urn:example:repair-class", "\"VIA_MBS_5\"");
            const std::string collection_session = "{\"maxContBitRate\":\"2 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"COLLECTION\",\"objAcqMethod\":\"PULL\","
                "\"objAcqIds\":[\"a/index.html\"],\"objIngUri\":\"http://127.0.0.1:9/ingest/\",\"objDistrUri\":\"http://127.0.0.1:9/dist/\"}}";
            const std::string body_e = ingestBody(service_e, "\"C1\":" + collection_session);
            const Reply created_e = request(port, "POST", API, body_e);
            check(!service_e.empty() && created_e.status == 201, "the Ingest Session of the service with an Object Distribution Session of the collection mode is created (got " + std::to_string(created_e.status) + ")");
            const Reply announced_e = putUntilAnnounced(port, pathOf(created_e.header("location")), body_e, 1, 60);
            check(announced_e.status == 200, "the Distribution Session of the collection is established and announced (got " + std::to_string(announced_e.status) + ")");
            auto descriptionOf = [&](const char *service_id) {
                const Reply got = getAtMbsAf(root + "/" + service_id);
                const std::vector<Part> parts = partsOf(got);
                if (got.status != 200 || parts.empty()) return std::string();
                const std::vector<std::string> usds = elementsOf(arrayMember(parts[0].body, "userServiceDescriptions"));
                const std::vector<std::string> sessions = usds.empty() ? std::vector<std::string>() : elementsOf(arrayMember(usds[0], "distributionSessionDescriptions"));
                std::string all;
                for (const auto &one : sessions) all += one;
                return all;
            };
            const std::string repair = descriptionOf("urn%3Aexample%3An1e");
            std::printf("INFO: the description of the collection: %s\n", repair.c_str());
            const std::string post = objectMember(repair, "postSessionObjectRepairParameters");
            check(!post.empty(), "06e18e2b4da1 d380e9e6e965 the Object Repair procedure is enabled by the MBSF for the Distribution Session of the Object Distribution Method that the operator configured it for: the announcement has the parameters of the post-session repair");
            check(matches(post, "\"offsetTime\"\\s*:\\s*2") && matches(post, "\"randomTimePeriod\"\\s*:\\s*5") && post.find("\"backOffParameters\"") != std::string::npos,
                  "2cdaae82a78a d380e9e6e965 the back-off parameters that the MBSF assigns, an offset time and a random time period, are announced for the post-session repair (the ones that the operator configured: 2 and 5)");
            check(matches(post, "\"objectRepairBaseLocator\"\\s*:\\s*\"http://127\\.0\\.0\\.1:9/repair[^\"]*\"") && matches(post, "\"objectDistributionBaseLocator\"\\s*:\\s*\"http://127\\.0\\.0\\.1:9/dist/?\""),
                  "d643c78306b5 the object repair base URL is the one of the MBS AS that the operator configured, and goes with the object distribution base URL that it replaces");
            check(repair.find("inSessionObjectRepairParameters") == std::string::npos,
                  "06e18e2b4da1 the parameters of the repair during the session are not announced when the operator gave no setting for them");
            const std::string streaming = descriptionOf("urn%3Aexample%3An1a");
            check(!streaming.empty() && streaming.find("postSessionObjectRepairParameters") == std::string::npos,
                  "d643c78306b5 the object repair base URL is present only when object repair is enabled for the Distribution Session: the streaming session does not have it, as the repair is not used with OBJECT_STREAMING");
        }

        /* The MBS User Service Announcement Channel at MBS-4-MC: the Distribution Session of the carousel, provisioned at the MBSTF as the step 3 of the procedure says, and the object manifest. */
        check(waitFor([&peers] {
                  for (const auto &r : peers.requestsTo("POST", MBSTF)) if (matches(r.body, "\"objAcquisitionIdPush\"\\s*:\\s*\"carousel\"")) return true;
                  return false;
              }, 40),
              "e0485d1988a4 the MBSF creates the Distribution Session of the MBS User Service Announcement Channel at the MBSTF, with Nmbstf_MBSDistributionSession_Create at Nmb2");
        std::string channel;
        for (const auto &r : peers.requestsTo("POST", MBSTF)) if (matches(r.body, "\"objAcquisitionIdPush\"\\s*:\\s*\"carousel\"")) channel = r.body;
        std::printf("INFO: the channel at the MBSTF: %s\n", channel.c_str());
        const std::string channel_data = objectMember(channel, "objDistributionData");
        check(matches(channel_data, "\"objDistributionOperatingMode\"\\s*:\\s*\"CAROUSEL\"") && channel.find("pktDistributionData") == std::string::npos,
              "e0485d1988a4 98c6a0f5d9e8 3e923b0dc6c3 the Object Distribution Method and the carousel operating mode are indicated: the operating mode of the Distribution Session is OBJECT_CAROUSEL");
        check(matches(channel_data, "\"objAcquisitionMethod\"\\s*:\\s*\"PUSH\"") && countOf(channel_data, "\"carousel\"") == 1 && channel_data.find("objAcquisitionIdsPull") == std::string::npos,
              "e0485d1988a4 push-based object acquisition is provisioned, with a single object acquisition identifier, the URL path relative to the Object ingest base URL to which the object manifest will be published");
        auto manifest_posts = [&ingest] {
            std::vector<StandInJsonServer::Seen> found;
            for (const auto &r : ingest.seen()) if (r.method == "POST" && r.url == "/ingest/carousel") found.push_back(r);
            return found;
        };
        check(waitFor([&manifest_posts] { return !manifest_posts().empty(); }, 60),
              "98c6a0f5d9e8 e0485d1988a4 the MBSF publishes the object manifest to the URL path that is relative to the Object ingest base URL of the Distribution Session of the channel");
        const auto manifests = manifest_posts();
        if (!manifests.empty()) {
            const std::string manifest = manifests.back().body;
            std::printf("INFO: the object manifest: %s\n", manifest.c_str());
            std::vector<std::string> locators;
            const std::regex locator_member("\"locator\"\\s*:\\s*\"([^\"]+)\"");
            for (auto it = std::sregex_iterator(manifest.begin(), manifest.end(), locator_member); it != std::sregex_iterator(); ++it) locators.push_back((*it)[1]);
            const std::set<std::string> distinct(locators.begin(), locators.end());
            check(distinct.size() == 1, "1f5193a0797e the bundle is delivered via an MBS Distribution Session at MBS-4-MC: the object manifest of the carousel lists the bundle of the service that is announced that way, and only that one (got " + std::to_string(distinct.size()) + " distinct locators)");
            if (!locators.empty()) {
                /* The locator is the URL of the directory of the bundle without its final slash: the MBS AF answers it with the redirection to the one that has it, which the client of the MBSTF follows. */
                Reply pulled = getAtMbsAf(pathOf(locators[0]).empty() ? locators[0] : pathOf(locators[0]));
                if (pulled.status == 308 && !pulled.header("location").empty()) pulled = getAtMbsAf(pathOf(pulled.header("location")));
                const std::vector<Part> pulled_parts = partsOf(pulled);
                check(pulled.status == 200 && pulled.header("content-type").rfind("multipart/related", 0) == 0 && !pulled_parts.empty() && pulled_parts[0].body.find("urn:example:n1a") != std::string::npos,
                      "92c788051e8d a0353e34c968 the MBS User Service Announcement is pulled from the MBS AF at the locator that the object manifest directs, and it is the same entity that HTTP conveys: multipart/related, with the document of the service (got " +
                          std::to_string(pulled.status) + " " + pulled.header("content-type") + ")");
            }
        }

        /* 5d43cff30c14: a Distribution Session that fails at the MBSTF is reported in failedDistSessions where the MBSErrorHandling feature was negotiated, while the other sessions of the
         * request stay created; and 554011414888: the Application Provider has the MBS Session of an Ingest Session deleted, and the MBSF deletes it at the MB-SMF. */
        {
            const std::string service_f = createService(port, "\"urn:example:n1f\"", "urn:example:error-class", "\"VIA_MBS_5\"");
            peers.refusedConsumerKey = "F2";
            const Reply mixed = request(port, "POST", API, ingestBody(service_f, "\"F1\":" + packetSession("1 Mbps", tmgiSessionId("000061")) + ",\"F2\":" + packetSession("1 Mbps", tmgiSessionId("000062")), "\"suppFeat\":\"4\""));
            peers.refusedConsumerKey.clear();
            std::printf("INFO: mixed outcome: %ld %s\n", mixed.status, mixed.body.c_str());
            check(mixed.answered && mixed.status == 201 && matches(objectMember(mixed.body, "failedDistSessions"), "\"F2\"") && !matches(objectMember(mixed.body, "failedDistSessions"), "\"F1\""),
                  "5d43cff30c14 a Distribution Session that fails at the MBSTF is reported in failedDistSessions, and the creation of the other one is not refused (got " + std::to_string(mixed.status) + ")");
            check(matches(objectMember(mixed.body, "mbsDisSessInfos"), "\"F1\"") && !matches(objectMember(mixed.body, "mbsDisSessInfos"), "\"F2\""),
                  "5d43cff30c14 the Distribution Session that was created stays created, and the one that failed is not in the Ingest Session");
            const size_t before_delete = peers.requests("DELETE", "/nmbsmf-mbssession/v1/mbs-sessions/").size();
            const Reply removed = request(port, "DELETE", path_d);
            check(removed.answered && removed.status == 204, "the Ingest Session of the service with the target service area is deleted (got " + std::to_string(removed.status) + ")");
            check(waitFor([&] { return peers.requests("DELETE", "/nmbsmf-mbssession/v1/mbs-sessions/").size() > before_delete; }, 30),
                  "554011414888 a222797f8523 the AF of the content provider requests the deletion of the MBS Session: the MBSF deletes it at the MB-SMF");
        }
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
