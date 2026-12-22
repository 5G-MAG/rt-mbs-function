/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: a malformed StatusNotify request from the MBSTF unit test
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

/* Covers statusnotify::read(), which reads the content of the StatusNotify request (POST to the callback URI, Nmb2 notifications) that the MBSTF sends to
 * the MBSF. The handler built the StatusNotifyReqData (DistributionSessionInfo::processStatusNotifyReqData()) outside any try block, so a request that the
 * model refuses (reportList missing, an eventType missing or not a string) threw a ModelException through the Open5GS event loop and stopped the MBSF, and
 * content that is not JSON was answered 502 INBOUND_SERVER_ERROR, which means that an inbound server answered with a 5xx. The handler is not run by the
 * test, it needs a live Open5GS: what it answers is a function of the content, and statusnotify::read() is that function.
 *
 * Case eb3e968be652 (ProjectTrackers board 84), the failure of the StatusNotify operation.
 *
 * TS 29.581 V19.3.0 clause 5.2.2.8.1: “2b. On failure, one of the HTTP status code listed in the data structures supported by the POST Response Body (see Table 6.1.5.2.3.1-2) shall be returned. The message body shall contain a ProblemDetails structure with the "cause" attribute set to one of the application error listed in the same Table 6.1.5.2.3.1-2).”
 *
 * That table names the 2xx and 3xx answers only and refers to the HTTP error status codes of TS 29.500 for the rest, whose application errors are those of its Table 5.2.7.2-1.
 *
 * TS 29.500 V19.7.1 clause 5.2.7.2: “If a received HTTP request contains IEs or query parameters not compliant with the schema defined in the corresponding OpenAPI specification, the NF should reject the request with the appropriate error code, e.g. "400 Bad Request (INVALID_MSG_FORMAT)", even when the failed IEs are defined as optional by the schema.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “MANDATORY_IE_MISSING | 400 Bad Request | A mandatory IE (within the JSON body or within the variable part of an "apiSpecificResourceUriPart" or within an HTTP header), or conditional IE but mandatory required, for an HTTP method is not included in the request. (NOTE 1)”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “NOTE 1: "invalidParams" attribute shall be included in the "ProblemDetails" data structure indicating unsupported, missing or incorrect IE(s) or query parameter(s) or 3gpp-Sbi-Discovery-* header(s).”
 */

#include "StatusNotifyContent.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/ModelException.hh"
#include "openapi/model/ProblemCause.hh"
#include "openapi/model/StatusNotifyReqData.h"

#include <cstdio>
#include <map>
#include <optional>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using fiveg_mag_reftools::ProblemCause;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

/** What the handler would answer to @p content, nothing when the notification is accepted. */
static std::optional<statusnotify::Refusal> read(const std::string &content)
{
    CJson json(CJson::Null);
    return statusnotify::read(content, json);
}

/** True when the refusal is a 4xx whose cause is @p cause. */
static bool refused_with(const std::optional<statusnotify::Refusal> &refusal, const ProblemCause &cause)
{
    return refusal.has_value() && refusal->cause == cause && refusal->cause.statusCode() >= 400 && refusal->cause.statusCode() < 500;
}

/** True when @p content is refused with one of the 400 causes that name an IE that is wrong. */
static bool refused_as_wrong_ie(const std::string &content)
{
    const auto refusal(read(content));
    return refused_with(refusal, ProblemCause::INVALID_MSG_FORMAT) || refused_with(refusal, ProblemCause::MANDATORY_IE_INCORRECT) ||
           refused_with(refusal, ProblemCause::OPTIONAL_IE_INCORRECT) || refused_with(refusal, ProblemCause::MANDATORY_IE_MISSING);
}

int main()
{
    /* The premise: the model refuses these by throwing, and the handler made it outside a try block. */
    {
        bool threw = false;
        try {
            reftools::mbsf::StatusNotifyReqData data(CJson::parse("{}"), true);
        } catch (const ModelException &) {
            threw = true;
        }
        check(threw, "the model throws a ModelException for a StatusNotifyReqData without reportList, as the handler built it outside any try block");
    }

    /* What is accepted. */
    check(!read("{\"reportList\":{\"eventReportList\":[{\"eventType\":\"SESSION_ACTIVATED\",\"timeStamp\":\"2026-12-24T17:00:00Z\"}]}}").has_value(),
          "a report with an event type and a time stamp is accepted");
    check(!read("{\"reportList\":{\"notifyCorrelationId\":\"c1\",\"eventReportList\":[{\"eventType\":\"DATA_INGEST_FAILURE\"},"
                 "{\"eventType\":\"SESSION_DEACTIVATED\",\"timeStamp\":\"2026-12-24T18:00:00+01:00\"}]}}").has_value(),
          "reports without a time stamp and with a time zone offset, and a correlation id, are accepted");
    check(!read("{\"reportList\":{\"eventReportList\":[{\"eventType\":\"SOME_EVENT_OF_A_LATER_RELEASE\"}]}}").has_value(),
          "an event type this release does not know is accepted, an unknown value is ignored by the receiver and does not make the request malformed");
    check(!read("{\"reportList\":{\"eventReportList\":[{\"eventType\":\"SESSION_ACTIVATED\"}]},\"anAttributeOfALaterRelease\":1}").has_value(),
          "an attribute this release does not know is accepted");

    /* Content that is not JSON, or not a JSON object, is not 502 INBOUND_SERVER_ERROR: the request itself is the failure. */
    check(refused_with(read(""), ProblemCause::INVALID_MSG_FORMAT), "empty content is refused 400 INVALID_MSG_FORMAT");
    check(refused_with(read("{\"reportList\":"), ProblemCause::INVALID_MSG_FORMAT), "content that is cut short is refused 400 INVALID_MSG_FORMAT");
    check(refused_with(read("not json"), ProblemCause::INVALID_MSG_FORMAT), "text that is not JSON is refused 400 INVALID_MSG_FORMAT");
    check(refused_with(read("[]"), ProblemCause::INVALID_MSG_FORMAT), "a JSON array is refused 400 INVALID_MSG_FORMAT");
    check(refused_with(read("42"), ProblemCause::INVALID_MSG_FORMAT), "a JSON number is refused 400 INVALID_MSG_FORMAT");
    check(refused_with(read("null"), ProblemCause::INVALID_MSG_FORMAT), "JSON null is refused 400 INVALID_MSG_FORMAT");

    /* A mandatory attribute that is missing is MANDATORY_IE_MISSING and invalidParams names it. */
    {
        const auto refusal(read("{}"));
        check(refused_with(refusal, ProblemCause::MANDATORY_IE_MISSING), "a request without reportList is refused 400 MANDATORY_IE_MISSING");
        check(refusal.has_value() && refusal->invalidParams.count("reportList") == 1, "invalidParams names reportList");
    }
    {
        const auto refusal(read("{\"reportList\":{}}"));
        check(refused_with(refusal, ProblemCause::MANDATORY_IE_MISSING), "a reportList without eventReportList is refused 400 MANDATORY_IE_MISSING");
        check(refusal.has_value() && refusal->invalidParams.count("reportList.eventReportList") == 1, "invalidParams names reportList.eventReportList");
    }
    {
        const auto refusal(read("{\"reportList\":{\"eventReportList\":[{\"timeStamp\":\"2026-12-24T17:00:00Z\"}]}}"));
        check(refused_with(refusal, ProblemCause::MANDATORY_IE_MISSING), "a report without eventType is refused 400 MANDATORY_IE_MISSING");
        bool names_event_type = false;
        if (refusal.has_value()) {
            for (const auto &[name, reason] : refusal->invalidParams) {
                if (name.find("eventType") != std::string::npos) names_event_type = true;
            }
        }
        check(names_event_type, "invalidParams names the eventType of the report");
    }

    /* An attribute of the wrong type is refused with a 400 that says which request is wrong, not by an exception. */
    check(refused_as_wrong_ie("{\"reportList\":\"SESSION_ACTIVATED\"}"), "a reportList that is a string is refused 400");
    check(refused_as_wrong_ie("{\"reportList\":[{\"eventType\":\"SESSION_ACTIVATED\"}]}"), "a reportList that is an array is refused 400");
    check(refused_as_wrong_ie("{\"reportList\":{\"eventReportList\":{\"eventType\":\"SESSION_ACTIVATED\"}}}"), "an eventReportList that is an object is refused 400");
    check(refused_as_wrong_ie("{\"reportList\":{\"eventReportList\":[42]}}"), "a report that is a number is refused 400");
    check(refused_as_wrong_ie("{\"reportList\":{\"eventReportList\":[{\"eventType\":5}]}}"), "an eventType that is a number is refused 400");
    check(refused_as_wrong_ie("{\"reportList\":{\"eventReportList\":[{\"eventType\":\"SESSION_ACTIVATED\",\"timeStamp\":7}]}}"), "a timeStamp that is a number is refused 400");

    /* Every refusal is a 4xx with a cause and a detail, so that the ProblemDetails is complete. */
    {
        bool all_complete = true;
        for (const char *content : {"", "{", "[]", "{}", "{\"reportList\":{}}", "{\"reportList\":{\"eventReportList\":[{}]}}", "{\"reportList\":3}",
                                    "{\"reportList\":{\"eventReportList\":[{\"eventType\":false}]}}"}) {
            const auto refusal(read(content));
            if (!refusal.has_value() || refusal->cause.statusCode() < 400 || refusal->cause.statusCode() >= 500 ||
                refusal->cause.cause().empty() || refusal->detail.empty()) {
                all_complete = false;
            }
        }
        check(all_complete, "every malformed request is refused with a 4xx, a cause and a detail");
    }

    /* The parsed content is handed back for the handler to process, and is not touched when the request is refused. */
    {
        CJson json(CJson::Null);
        const auto refusal(statusnotify::read("{\"reportList\":{\"eventReportList\":[{\"eventType\":\"SESSION_ACTIVATED\"}]}}", json));
        check(!refusal.has_value() && json.isObject() && !json.getObjectItemCaseSensitive("reportList").isNull(),
              "an accepted request leaves its parsed content for the handler");
    }

    std::printf("Test: StatusNotify content Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
