/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the authorization of a UE to the user services by local configuration or by the UDM
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Case 1045702416d5, the MBSSF as the function that authorizes a UE to the MBS user services.
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “After receiving the HTTP POST message (see clause 6.3.2 of TS 33.246 [102]) that] includes the identifier(s) of MBS user service(s), MBSSF shall authorize the UE based on local configuration if available.”
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “If no local configuration is available, the MBSSF should send verification request with user id (e.g., IMPI in GBA or GPSI in AKMA) and identifier(s) of MBS user service(s) to UDM to acquire the authorization result.”
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “If the UE is authorized, the MBSSF registers the UE to the MBS user service(s).”
 *
 * TS 29.503 V19.7.0 clause 5.2.2.2.23: “The request contains the UE's identity (/{supi}), the type of the requested information (/mbs-data) and query parameters (supported-features).”
 *
 * TS 29.503 V19.7.0 Table 6.1.6.2.84-1: “This IE indicates whether the UE is authorized to receive multicast MBS session data.”
 *
 * The MBSSF only had the local configuration (users, services and allowAll), so a user with no rule was refused. It now asks the UDM where the local configuration has no rule for the
 * user: the GET of the 5MBS subscription data of the user (Nudm_SDM, the one operation of the UDM that gives the MBS subscription data of a UE), with the user id as the supi and
 * the result read from mbsAllowed. Assumption, as the specifications are silent: the identifiers of the user services are not in MbsSubscriptionData (mbsAllowed, mbsSessionIdList,
 * ueMbsAssistanceInfo) and the GET has no place for them, so mbsAllowed set to true authorizes the UE to every user service, and anything else is a refusal.
 *
 * The UDM is a fake getter here (JsonGetter): the exchange over HTTP is not run. The UdmAuthorizer and the reading of the answer are, as is the configuration of mbssf.udm. */

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "Mbssf.hh"
#include "Udm.hh"

namespace m = com::fiveg_mag::ref_tools::mbssf;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

struct FakeUdm : m::JsonGetter {
    std::vector<std::string> urls;
    m::GetResult answer;
    m::GetResult get(const std::string &url) override
    {
        urls.push_back(url);
        return answer;
    }
};

static m::GetResult ok(const std::string &body)
{
    m::GetResult r;
    r.status = 200;
    r.body = body;
    return r;
}

int main()
{
    m::UdmConfig config;
    config.udmUrl = "https://udm.example.org:7777/";

    check(m::UdmAuthorizer::subscriptionDataUrl(config, "262011234567890") == "https://udm.example.org:7777/nudm-sdm/v2/262011234567890/mbs-data", "the 5MBS subscription data of the user, with the user id as the supi");
    check(m::UdmAuthorizer::subscriptionDataUrl(config, "imsi-26201/1@x") == "https://udm.example.org:7777/nudm-sdm/v2/imsi-26201%2F1%40x/mbs-data", "a user id is one path segment, percent-encoded");

    check(m::UdmAuthorizer::readMbsAllowed(ok("{\"mbsAllowed\":true}")), "mbsAllowed true: authorized");
    check(m::UdmAuthorizer::readMbsAllowed(ok("{\"mbsAllowed\":true,\"mbsSessionIdList\":[]}")), "with the sessions that it may join besides");
    check(!m::UdmAuthorizer::readMbsAllowed(ok("{\"mbsAllowed\":false}")), "mbsAllowed false: refused");
    check(!m::UdmAuthorizer::readMbsAllowed(ok("{}")), "mbsAllowed absent, which is false by default: refused");
    check(!m::UdmAuthorizer::readMbsAllowed(ok("{\"mbsAllowed\":\"true\"}")), "a value that is no boolean: refused");
    check(!m::UdmAuthorizer::readMbsAllowed(ok("not json")), "an answer that is no JSON: refused");
    check(!m::UdmAuthorizer::readMbsAllowed(ok("[true]")), "an answer that is no object: refused");
    m::GetResult not_found;
    not_found.status = 404;
    not_found.body = "{\"mbsAllowed\":true}";
    check(!m::UdmAuthorizer::readMbsAllowed(not_found), "a UE that the UDM does not know (404): refused, whatever the body says");
    m::GetResult no_answer;
    no_answer.transport = false;
    no_answer.error = "timeout";
    std::string why;
    check(!m::UdmAuthorizer::readMbsAllowed(no_answer, &why) && why.find("timeout") != std::string::npos, "no answer from the UDM: refused, with the reason");

    /* The local configuration decides where it has a rule for the user; the UDM is not asked */
    {
        m::LocalAuthorizer local;
        local.allow("user-a", "svc-1");
        auto getter = std::make_unique<FakeUdm>();
        FakeUdm *udm = getter.get();
        udm->answer = ok("{\"mbsAllowed\":true}");
        m::UdmAuthorizer authorizer(local, config, std::move(getter));
        check(authorizer.mayRegister("user-a", "svc-1"), "a rule of the local configuration authorizes the user");
        check(!authorizer.mayRegister("user-a", "svc-2"), "and it refuses the services that the rule does not name, though the UDM would allow it");
        check(udm->urls.empty(), "the UDM was not asked for a user that the local configuration has a rule for");
        check(local.hasConfigurationFor("user-a") && !local.hasConfigurationFor("user-b"), "the local configuration has a rule for the user, and not for another");

        /* No local configuration for the user: the UDM decides */
        check(authorizer.mayRegister("user-b", "svc-1"), "a user without a local rule is authorized when the UDM says mbsAllowed");
        check(udm->urls.size() == 1 && udm->urls[0] == "https://udm.example.org:7777/nudm-sdm/v2/user-b/mbs-data", "after one GET of the 5MBS subscription data of the user");
        udm->answer = ok("{\"mbsAllowed\":false}");
        check(!authorizer.mayRegister("user-b", "svc-1"), "and refused when it does not");
        udm->answer.transport = false;
        check(!authorizer.mayRegister("user-b", "svc-1"), "and refused when the UDM does not answer (the authorization fails closed)");
        check(!authorizer.mayRegister("", "svc-1") && udm->urls.size() == 3, "a user id that is empty is refused without asking");
        check(authorizer.udmRequests() == 3, "the requests to the UDM are counted");
    }

    /* A rule for all users ("*") or allowAll is a local configuration for every user */
    {
        m::LocalAuthorizer local;
        local.allow("*", "svc-1");
        auto getter = std::make_unique<FakeUdm>();
        FakeUdm *udm = getter.get();
        m::UdmAuthorizer authorizer(local, config, std::move(getter));
        check(authorizer.mayRegister("anyone", "svc-1") && !authorizer.mayRegister("anyone", "svc-2") && udm->urls.empty(), "the rule for all users is a local configuration for every user: the UDM is not asked");
        m::LocalAuthorizer all;
        all.allowAll();
        check(all.hasConfigurationFor("anyone"), "allowAll too");
    }

    /* No UDM configured: the authorizer refuses a user without a rule, as the local one does */
    {
        m::LocalAuthorizer local;
        m::UdmAuthorizer authorizer(local, m::UdmConfig{}, nullptr);
        check(!authorizer.mayRegister("user-b", "svc-1"), "without a UDM address a user without a rule is refused");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
