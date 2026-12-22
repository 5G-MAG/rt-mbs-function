/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: feature negotiation of the Nmbsf_MBSUserService API unit test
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

/* Covers suppFeat of an MBS User Service, which the MBSF answered with what the consumer had sent. The API defines no optional feature, so what the MBSF
 * supports of the features that a consumer offers is none, and that is what the response to a create (POST) and to a replace (PUT) says. The handlers need a
 * live Open5GS and are not run by the test: it makes the model of a body as they do, negotiates it as UserService does, and reads the response representation.
 *
 * Case 78e0c449dadb (ProjectTrackers board 84), suppFeat of MBSUserService.
 *
 * TS 29.580 V19.6.0 Table 6.1.6.2.2-1: “Used to negotiate the supported optional features of the API described in clause 6.1.8. This attribute shall be provided in an HTTP POST/PUT request and response, if feature negotiation needs to take place.”
 *
 * TS 29.580 V19.6.0 clause 6.1.8: “The optional features listed in table 6.1.8-1 are defined for the Nmbsf_MBSUserService API.”
 *
 * That table has no row: the API has no optional feature.
 *
 * TS 29.500 V19.7.1 clause 6.6.2: “The HTTP server shall determine the supported features for the corresponding resource by comparing the supported features indicated by the client with the supported features the HTTP server supports. Features that are supported both by the client and the server are supported for that resource.”
 */

#include "UserServiceFeatures.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserService.h"

#include <cstdio>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MBSUserService;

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

/** The body of a create or a replace of a broadcast MBS User Service, with @p supp_feat as its suppFeat when it is not empty. */
static CJson body(const std::string &supp_feat)
{
    return CJson::parse(std::string("{") + (supp_feat.empty() ? "" : "\"suppFeat\":\"" + supp_feat + "\",") +
                        "\"extServiceIds\":[\"urn:example:service\"],"
                        "\"servClass\":\"https://www.example.org/service-class\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],"
                        "\"servNameDescs\":[{\"language\":\"en\",\"servName\":\"Service\"}]}");
}

/** The suppFeat of the response to a create or a replace by @p supp_feat, which is the representation of the service once its suppFeat is negotiated;
 * empty when the response has none. */
static std::string answered(const std::string &supp_feat)
{
    const CJson json(body(supp_feat));
    MBSUserService service(json, true);
    userservicefeat::negotiate(service);
    const CJson representation(service.toJSON(false));
    const CJson answer(representation.getObjectItemCaseSensitive("suppFeat"));
    return answer.isNull() ? std::string() : static_cast<std::string>(answer);
}

int main()
{
    /* The API defines no feature, so none of what a consumer offers is supported. */
    check(answered("1") == "0", "78e0c449dadb an offer of feature 1 is answered with none supported");
    check(answered("f") == "0", "an offer of features 1 to 4 is answered with none supported");
    check(answered("1f3") == "0", "an offer with features of the higher digits is answered with none supported");
    check(answered("7") == "0", "an offer of features 1 to 3 is answered with none supported");
    check(answered("0") == "0", "an offer of none is answered with none");
    check(answered("1A") == "0", "an upper case offer is read, and none of it is supported");

    /* No offer is no negotiation: nothing is added to the response. */
    check(answered("").empty(), "78e0c449dadb a body that offers nothing has nothing negotiated, and the response has no suppFeat");

    /* The negotiation is of the offer only: the rest of the service is as it was given. */
    {
        const CJson json(body("f"));
        MBSUserService service(json, true);
        userservicefeat::negotiate(service);
        const CJson answer(service.toJSON(false));
        check(answer.getObjectItemCaseSensitive("servClass").isString() && !answer.getObjectItemCaseSensitive("extServiceIds").isNull() &&
                  static_cast<std::string>(answer.getObjectItemCaseSensitive("servClass")) == "https://www.example.org/service-class",
              "the other attributes of the service are left as given");
    }

    std::printf("Test: MBSUserService suppFeat Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
