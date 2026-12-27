/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the overload control and the request checks of the HTTP layer of the Nmbsf APIs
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

/* Case b5cae9f9a40d (the protocol and application errors of the table of TS 29.500 for the Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession APIs), which
 * closes with the same fix the cases of the response tables of the methods that name the mandatory status codes of TS 29.500 (ba6271278e5b d6e8bf30430b
 * 316ab002c214 57244488e5d1 f8e6f88ec9af 12181b56d4f8 bf093ba484b9 b2d2f7f33f80 add44771f545 fdbf55fbac51 1663a7342016 757957b96d70 fc8841c6f089 1a55a21f0511
 * 90fbba613ed1). The MBSF produced none of the overload causes (429 NF_CONGESTION_RISK and NF_SERVICE_CONGESTION_RISK, 503 NF_CONGESTION and NF_SERVICE_CONGESTION),
 * 411 INCORRECT_LENGTH or 400 INVALID_QUERY_PARAM.
 *
 * TS 29.580 V19.6.0 clause 6.1.7.1: “Protocol errors and application errors specified in table 5.2.7.2-1 of 3GPP TS 29.500 [4] shall be supported for an HTTP method if the corresponding HTTP status codes are specified as mandatory for that HTTP method in table 5.2.7.1-1 of 3GPP TS 29.500 [4].”
 *
 * TS 29.580 V19.6.0 clause 6.2.7.1: “Protocol errors and application errors specified in table 5.2.7.2-1 of 3GPP TS 29.500 [4] shall be supported for an HTTP method if the corresponding HTTP status codes are specified as mandatory for that HTTP method in table 5.2.7.1-1 of 3GPP TS 29.500 [4].”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The request is rejected due to excessive traffic which, if continued over time, may lead to (or may increase) an overload situation of the NF instance.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The request is rejected due to excessive traffic which, if continued over time, may lead to (or may increase) an overload situation of the NF service instance.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The NF instance experiences congestion and performs overload control, which does not allow the request to be processed.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The NF service instance experiences congestion and performs overload control, which does not allow the request to be processed.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The request is rejected due to incorrect value of a Content-length header field.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The HTTP request contains an unsupported query parameter in the URI.”
 *
 * TS 29.580 V19.6.0 clause 6.1.3.2.3.1: “This method shall support the URI query parameters specified in table 6.1.3.2.3.1-1.”
 *
 * TS 29.500 V19.7.1 clause 5.2.9: “Unless specified otherwise for an API, a NF Service Producer that receives an HTTP request with one or more unsupported (i.e. not comprehended) query parameters shall:”
 *
 * TS 29.500 V19.7.1 clause 5.2.9: “ignore the unsupported query parameters and respond to the request based on the rest of the request (e.g. other supported query parameters); or”
 *
 * TS 29.500 V19.7.1 clause 5.2.9: “reject the request with a 400 Bad Request including a ProblemDetails IE with:”
 *
 * TS 29.500 V19.7.1 clause 5.2.9: “the supportedFeatures attribute listing the features supported by the NF Service Producer, if any, set as specified for HTTP responses in clause 6.6.2.”
 *
 * Reading, recorded as an assumption. Table 5.2.7.1-1 of TS 29.500 marks 429 and 503 as M for every method, 411 as M for PATCH, POST and PUT, and 400 as M for every
 * method, and clause 5.2.7.1 reads M as the processing of the status code when it is received in a response. TS 29.580 says the errors shall be supported for a method
 * whose status codes are M, which this reads as supported by the MBSF acting as the server as well, that is to say it can generate them. How full an NF is before it
 * is overloaded is for the NF to say (TS 29.500 clause 6.4.2), so the limits are the operator's, none is set by default, and the rates are counted in windows of a
 * second as the MBSTF does (AdmissionControl.hh). The causes NF_FAILOVER and NF_SERVICE_FAILOVER are not produced, as the MBSF has no failover. The
 * unsupported query parameter is rejected for a method that is not safe, as the specification says, and for a safe method as mbsf.unsupportedQueryParameters says
 * (ignore by default), as the specification lets the producer choose.
 * The 411 is given when a Content-Length header field is there and its value is not the length of the content; the HTTP/2 library refuses most such requests before the
 * MBSF is called, so this is the check at the MBSF for the ones it hands over. */

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "AdmissionRules.hh"

namespace ad = com::fiveg_mag::ref_tools::mbsf::admission;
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
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

using clock_type = ad::Controller::clock;

int main()
{
    const clock_type::time_point t0(clock_type::now());
    const auto ms = [](int n) { return std::chrono::milliseconds(n); };

    /* The causes. */
    check(ad::problemCause(ad::Cause::NF_CONGESTION_RISK).statusCode() == 429 && ad::problemCause(ad::Cause::NF_CONGESTION_RISK).cause() == "NF_CONGESTION_RISK",
          "NF_CONGESTION_RISK is the 429");
    check(ad::problemCause(ad::Cause::NF_SERVICE_CONGESTION_RISK).statusCode() == 429 &&
          ad::problemCause(ad::Cause::NF_SERVICE_CONGESTION_RISK).cause() == "NF_SERVICE_CONGESTION_RISK", "NF_SERVICE_CONGESTION_RISK is the 429");
    check(ad::problemCause(ad::Cause::NF_CONGESTION).statusCode() == 503 && ad::problemCause(ad::Cause::NF_CONGESTION).cause() == "NF_CONGESTION",
          "NF_CONGESTION is the 503");
    check(ad::problemCause(ad::Cause::NF_SERVICE_CONGESTION).statusCode() == 503 && ad::problemCause(ad::Cause::NF_SERVICE_CONGESTION).cause() == "NF_SERVICE_CONGESTION",
          "NF_SERVICE_CONGESTION is the 503");
    check(ProblemCause::INCORRECT_LENGTH.statusCode() == 411 && ProblemCause::INVALID_QUERY_PARAM.statusCode() == 400, "INCORRECT_LENGTH is the 411 and INVALID_QUERY_PARAM the 400");

    /* Nothing is limited unless the configuration limits it. */
    {
        ad::Controller none;
        bool rejected = false;
        for (int i = 0; i < 1000; i++) rejected = rejected || none.admitRequest(ad::Service::USER_SERVICES, t0).has_value();
        ad::Counts huge;
        huge.userServices = huge.ingestSessions = huge.statusSubscriptions = 100000;
        check(!rejected && !none.admitCreation(ad::Creation::USER_SERVICE, huge) && !none.admitCreation(ad::Creation::INGEST_SESSION, huge) &&
              !none.admitCreation(ad::Creation::STATUS_SUBSCRIPTION, huge) && !none.limits().hasCountLimit() && !none.rejectUnsupportedQueryParameters(),
              "with no limit set, no request is turned away, and a query parameter of a safe method is not refused");
    }

    /* The rate of the requests to the NF instance. */
    {
        ad::Controller c;
        ad::Limits limits;
        limits.requestRate = 3;
        limits.retryAfter = 7;
        c.configure(limits);
        check(!c.admitRequest(ad::Service::USER_SERVICES, t0) && !c.admitRequest(ad::Service::USER_DATA_INGEST, t0 + ms(10)) && !c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(20)),
              "the requests of the limit of a second are taken, of the two services together");
        const std::optional<ad::Rejection> over(c.admitRequest(ad::Service::USER_DATA_INGEST, t0 + ms(30)));
        check(over && over->cause == ad::Cause::NF_CONGESTION_RISK && over->retryAfter && *over->retryAfter == 7, "the request over the limit is the 429 NF_CONGESTION_RISK with the Retry-After");
        check(c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(40)).has_value(), "and so is the next one in the same second");
        check(!c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1100)), "the first request after the second has ended starts a new window");
        check(!c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1110)) && !c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1120)) &&
              c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1130)).has_value(), "the limit of the new window is the same");
    }

    /* The rate of the requests to a service. */
    {
        ad::Controller c;
        ad::Limits limits;
        limits.serviceRequestRate = 2;
        c.configure(limits);
        check(!c.admitRequest(ad::Service::USER_SERVICES, t0) && !c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1)), "two requests to the service are taken");
        const std::optional<ad::Rejection> over(c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(2)));
        check(over && over->cause == ad::Cause::NF_SERVICE_CONGESTION_RISK && !over->retryAfter, "the third is the 429 NF_SERVICE_CONGESTION_RISK, with no Retry-After when none is set");
        check(!c.admitRequest(ad::Service::USER_DATA_INGEST, t0 + ms(3)) && !c.admitRequest(ad::Service::USER_DATA_INGEST, t0 + ms(4)),
              "the other service has a count of its own");
        check(c.admitRequest(ad::Service::USER_DATA_INGEST, t0 + ms(5)).has_value(), "and its own limit");
    }

    /* Both, the NF instance first. */
    {
        ad::Controller c;
        ad::Limits limits;
        limits.requestRate = 1;
        limits.serviceRequestRate = 1;
        c.configure(limits);
        check(!c.admitRequest(ad::Service::USER_SERVICES, t0), "the first request is taken");
        const std::optional<ad::Rejection> over(c.admitRequest(ad::Service::USER_SERVICES, t0 + ms(1)));
        check(over && over->cause == ad::Cause::NF_CONGESTION_RISK, "over both limits, it is the NF instance that is said to be at risk");
    }

    /* The resources held. */
    {
        ad::Controller c;
        ad::Limits limits;
        limits.userServices = 2;
        limits.ingestSessions = 3;
        limits.statusSubscriptions = 4;
        limits.retryAfter = 30;
        c.configure(limits);
        ad::Counts held;
        held.userServices = 1;
        held.ingestSessions = 2;
        held.statusSubscriptions = 3;
        check(!c.admitCreation(ad::Creation::USER_SERVICE, held) && !c.admitCreation(ad::Creation::INGEST_SESSION, held) &&
              !c.admitCreation(ad::Creation::STATUS_SUBSCRIPTION, held), "one fewer than each limit is held: the creation is taken");
        held.userServices = 2;
        const std::optional<ad::Rejection> user_service(c.admitCreation(ad::Creation::USER_SERVICE, held));
        check(user_service && user_service->cause == ad::Cause::NF_SERVICE_CONGESTION && user_service->retryAfter && *user_service->retryAfter == 30,
              "as many MBS User Services as the limit: the 503 NF_SERVICE_CONGESTION with the Retry-After");
        check(!c.admitCreation(ad::Creation::INGEST_SESSION, held), "the limit of the MBS User Services does not turn an Ingest Session away");
        held.ingestSessions = 3;
        check(c.admitCreation(ad::Creation::INGEST_SESSION, held).has_value(), "as many Ingest Sessions as the limit: turned away");
        held.statusSubscriptions = 4;
        check(c.admitCreation(ad::Creation::STATUS_SUBSCRIPTION, held).has_value(), "as many Status Subscriptions as the limit: turned away");
        check(!c.admitCreation(ad::Creation::NONE, held), "a request that creates nothing is not turned away by a limit on the resources");
    }
    {
        ad::Controller c;
        ad::Limits limits;
        limits.resources = 5;
        limits.userServices = 5;
        c.configure(limits);
        ad::Counts held;
        held.userServices = 2;
        held.ingestSessions = 2;
        held.statusSubscriptions = 0;
        check(!c.admitCreation(ad::Creation::USER_SERVICE, held), "fewer resources than the limit of the NF are held: taken");
        held.statusSubscriptions = 1;
        const std::optional<ad::Rejection> nf(c.admitCreation(ad::Creation::INGEST_SESSION, held));
        check(nf && nf->cause == ad::Cause::NF_CONGESTION && !nf->retryAfter, "as many resources as the limit of the NF: the 503 NF_CONGESTION, for any creation");
        check(c.admitCreation(ad::Creation::USER_SERVICE, held) && c.admitCreation(ad::Creation::USER_SERVICE, held)->cause == ad::Cause::NF_CONGESTION,
              "and the NF instance is named before the service");
    }

    /* What a request creates. */
    check(ad::creationOf("nmbsf-mbs-us", "POST", "mbs-user-services", false) == ad::Creation::USER_SERVICE, "a POST to the collection of MBS User Services creates one");
    check(ad::creationOf("nmbsf-mbs-ud-ingest", "POST", "sessions", false) == ad::Creation::INGEST_SESSION, "a POST to the collection of Ingest Sessions creates one");
    check(ad::creationOf("nmbsf-mbs-ud-ingest", "POST", "status-subscriptions", false) == ad::Creation::STATUS_SUBSCRIPTION, "a POST to the collection of Status Subscriptions creates one");
    check(ad::creationOf("nmbsf-mbs-us", "GET", "mbs-user-services", false) == ad::Creation::NONE && ad::creationOf("nmbsf-mbs-us", "PUT", "mbs-user-services", true) == ad::Creation::NONE &&
          ad::creationOf("nmbsf-mbs-us", "POST", "mbs-user-services", true) == ad::Creation::NONE && ad::creationOf("nmbsf-mbs-us", "POST", "sessions", false) == ad::Creation::NONE,
          "nothing else creates one");
    check(ad::serviceOf("nmbsf-mbs-us") == ad::Service::USER_SERVICES && ad::serviceOf("nmbsf-mbs-ud-ingest") == ad::Service::USER_DATA_INGEST &&
          !ad::serviceOf("nnrf-nfm") && !ad::serviceOf("notify") && !ad::serviceOf(""), "the limits are applied to the two services and to no other");

    /* The values of the configuration. */
    check(ad::parseLimit("1") && *ad::parseLimit("1") == 1 && ad::parseLimit("250") && *ad::parseLimit("250") == 250, "a limit is a whole number of decimal digits");
    check(!ad::parseLimit("") && !ad::parseLimit("0") && !ad::parseLimit("-1") && !ad::parseLimit("1.5") && !ad::parseLimit("ten") && !ad::parseLimit("1000000000") && !ad::parseLimit(" 5"),
          "and nothing else, not even 0");
    check(ad::parseQueryParameterMode("ignore") && !*ad::parseQueryParameterMode("ignore") && ad::parseQueryParameterMode("reject") && *ad::parseQueryParameterMode("reject") &&
          !ad::parseQueryParameterMode("Reject") && !ad::parseQueryParameterMode(""), "mbsf.unsupportedQueryParameters is ignore or reject");

    /* The query parameters. */
    {
        const std::vector<std::string> names{"filter", "page"};
        check(ad::unsupportedQueryParameters(names) == names && ad::unsupportedQueryParameters({}).empty(), "every query parameter of a request is unsupported, as the tables name none");
    }

    /* The method decides: a request that is not safe is rejected for an unsupported query parameter, and a safe one as the configuration says. */
    {
        check(ad::rejectsQueryParameters("POST", false) && ad::rejectsQueryParameters("PUT", false) && ad::rejectsQueryParameters("PATCH", false) &&
              ad::rejectsQueryParameters("DELETE", false), "a request with a method that is not safe is rejected for an unsupported query parameter, whatever the configuration says");
        check(!ad::rejectsQueryParameters("GET", false) && !ad::rejectsQueryParameters("HEAD", false) && !ad::rejectsQueryParameters("OPTIONS", false),
              "a request with a safe method has it ignored by default");
        check(ad::rejectsQueryParameters("GET", true) && ad::rejectsQueryParameters("HEAD", true), "and rejected when the configuration says reject");
        check(ad::safeMethod("GET") && !ad::safeMethod("POST") && !ad::safeMethod("get"), "the safe methods are GET, HEAD, OPTIONS and TRACE");
        check(ad::listedFeatures("1") && *ad::listedFeatures("1") == "1" && ad::listedFeatures("1F") && *ad::listedFeatures("1F") == "1F",
              "the rejection lists the features that the service supports");
        check(!ad::listedFeatures("0") && !ad::listedFeatures("00") && !ad::listedFeatures("") && !ad::listedFeatures(nullptr), "and none when it supports none");
    }

    /* The Content-Length. */
    check(!ad::contentLengthIncorrect(std::nullopt, 12), "no Content-Length header field has no incorrect value");
    check(!ad::contentLengthIncorrect(std::string("12"), 12) && !ad::contentLengthIncorrect(std::string(" 12 "), 12) && !ad::contentLengthIncorrect(std::string("0"), 0),
          "the value that is the length of the content is correct");
    check(ad::contentLengthIncorrect(std::string("13"), 12) && ad::contentLengthIncorrect(std::string("11"), 12) && ad::contentLengthIncorrect(std::string("0"), 1),
          "a value that is not the length of the content is incorrect");
    check(ad::contentLengthIncorrect(std::string(""), 0) && ad::contentLengthIncorrect(std::string("abc"), 3) && ad::contentLengthIncorrect(std::string("-1"), 1) &&
          ad::contentLengthIncorrect(std::string("1 2"), 12) && ad::contentLengthIncorrect(std::string("99999999999999999999"), 5), "and so is a value that is not a number");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
