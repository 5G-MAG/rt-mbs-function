/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: JSON Merge Patch of an MBS User Service unit test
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

/* Covers userservicepatch::removals() and userservicepatch::remove() (UserServicePatch.hh), which UserService::modify() uses for the attributes that an HTTP
 * PATCH request gives as null. The handler needs a live Open5GS and is not run by the test: it takes the stored service and a patch body as modify() does.
 *
 * Case 5adf6f1194ab (ProjectTrackers board 84), the PATCH of an MBS User Service is a JSON Merge Patch. In that format an attribute whose value is null is
 * removed (IETF RFC 7396 clause 2). The MBSF only replaced the attributes that the patch gave a value, so a null was taken for an attribute that the patch
 * did not name: a main service language that a consumer removed stayed, and the removal of an attribute that the type requires was answered 200.
 *
 * TS 29.580 V19.6.0 clause 6.1.2.2.2: “JSON object used in the HTTP PATCH request shall be encoded according to "JSON Merge Patch" and shall be signalled by the content type "application/merge-patch+json", as defined in IETF RFC 7396 [22].”
 *
 * The attributes a patch may carry are those of the MBSUserServicePatch type, of which the MBSUserService type requires all but the main service language.
 *
 * TS 29.580 V19.6.0 clause 5.2.2.4.2: “Only the "servType" attribute shall not be updated.”
 */

#include "UserServicePatch.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserService.h"

#include <cstdio>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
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

/** A broadcast MBS User Service, with a main service language when @p with_language. */
static MBSUserService stored(bool with_language = true)
{
    const CJson json(CJson::parse(std::string("{\"extServiceIds\":[\"urn:example:service\"],"
                                              "\"servClass\":\"https://www.example.org/service-class\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],"
                                              "\"servNameDescs\":[{\"language\":\"en\",\"servName\":\"Service\"}]") +
                                  (with_language ? ",\"mainServLang\":\"en\"}" : "}")));
    return MBSUserService(json, true);
}

/** The names that @p patch removes, or the text "refused" when the patch is refused. */
static std::string removed(const std::string &patch)
{
    try {
        std::string names;
        for (const auto &name : userservicepatch::removals(CJson::parse(patch))) names += (names.empty() ? "" : ",") + name;
        return names;
    } catch (const ModelException &) {
        return "refused";
    }
}

static bool has(const MBSUserService &service, const std::string &name)
{
    return !service.toJSON(false).getObjectItemCaseSensitive(name).isNull();
}

int main()
{
    /* An attribute that is null is removed: the one attribute that the type does not require. */
    check(removed("{\"mainServLang\":null}") == "mainServLang", "5adf6f1194ab a patch that gives the main service language as null removes it");
    {
        MBSUserService service(stored());
        userservicepatch::remove(service, userservicepatch::removals(CJson::parse("{\"mainServLang\":null}")));
        check(!has(service, "mainServLang"), "5adf6f1194ab the main service language is no longer in the service");
        check(has(service, "servClass") && has(service, "servNameDescs") && has(service, "extServiceIds") && has(service, "servAnnModes") && has(service, "servType"),
              "the attributes the patch does not name are left as they were");
    }

    /* A required attribute cannot be removed. */
    for (const char *name : {"servClass", "extServiceIds", "servAnnModes", "servNameDescs"}) {
        check(removed(std::string("{\"") + name + "\":null}") == "refused", std::string("5adf6f1194ab a patch that gives ") + name + " as null is refused, the type requires it");
    }
    check(removed("{\"mainServLang\":null,\"servClass\":null}") == "refused", "a patch that removes the language and a required attribute is refused whole");

    /* Nothing removed. */
    check(removed("{\"mainServLang\":\"fr\"}").empty(), "a patch that gives a value removes nothing");
    check(removed("{\"servClass\":\"https://www.example.org/other\",\"servNameDescs\":[{\"language\":\"fr\",\"servDescrip\":\"Un service\"}]}").empty(),
          "a patch that replaces required attributes removes nothing");
    check(removed("{}").empty(), "an empty patch removes nothing");
    check(removed("[1,2]").empty(), "a body that is not an object names nothing, its refusal is that of the type of a patch");

    /* An attribute that a patch cannot carry is not one it removes: servType is refused by modify() before this, and the others are not in the type. */
    check(removed("{\"suppFeat\":null}").empty(), "an attribute that the type of a patch does not carry is not removed");

    /* A removal of what the service has not got changes nothing and is not refused. */
    {
        MBSUserService service(stored(false));
        userservicepatch::remove(service, userservicepatch::removals(CJson::parse("{\"mainServLang\":null}")));
        check(!has(service, "mainServLang") && has(service, "servClass"), "removing the language of a service that has none changes nothing");
    }

    std::printf("Test: MBSUserService PATCH removals Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
