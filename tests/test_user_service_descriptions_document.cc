/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: User Service Descriptions document unit test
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

/* Covers the root body part of a User Service Descriptions Bundle Entity, the document the MBSF builds for
 * the announcement.json of an Ingest Session's bundle (announcement channel, MBS-1) and for the root part of
 * the MBS-5 answers.
 *
 * TS 26.517 V19.3.0 clause 5.3.1A: "The root body part of the entity shall be a User Service Descriptions document as defined in clause 5.2.2."
 *
 * Table 5.2.2-1 of clause 5.2.2 gives the document the optional integer property version and the mandatory
 * array userServiceDescriptions of User Service Description objects, cardinality 1..N. announcement.json used
 * to be one bare User Service Description object (serviceIds, class, ...), without the array.
 *
 * The checks go through UserServiceAnnBundle::announcementDocument(), which writeAnnouncement() calls for the
 * text of announcement.json, and UserServiceDesc::descriptionsDocument(), which it and the MBS-5 handler call. The
 * document is also read back through the generated UserServiceDescriptions model, which is generated from the
 * schema of TS 26.517 and refuses a document without userServiceDescriptions. Whether the same bytes pass the
 * schema file itself is checked outside this test, with a JSON schema validator, on the documents this test
 * writes when MBSF_TEST_DUMP_DIR names a directory.
 */

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "UserServiceAnnBundle.hh"
#include "UserServiceDesc.hh"
#include "openapi/model/UserServiceDescription.h"
#include "openapi/model/UserServiceDescriptions.h"

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;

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

static std::string service_json(const std::string &id)
{
    return "{\"serviceIds\":[\"urn:t1:" + id + "\"],\"class\":\"urn:oma:bcast:oma_bsc:st:1.0\","
           "\"names\":[{\"name\":\"T1 " + id + "\",\"lang\":\"eng\"}],"
           "\"descriptions\":[{\"description\":\"unit test\",\"lang\":\"eng\"}],"
           "\"distributionSessionDescriptions\":[{\"distributionMethod\":\"OBJECT\","
           "\"sessionDescriptionLocator\":\"AP_MBS_SESSION_1.sdp\","
           "\"applicationServiceDescriptions\":[{\"entryPointLocator\":\"http://t1.example/" + id + ".json\","
           "\"contentType\":\"application/json\"}]}]}";
}

static std::shared_ptr<UserServiceDesc> make_service(const std::string &id)
{
    CJson json = CJson::parse(service_json(id));
    return std::shared_ptr<UserServiceDesc>(new UserServiceDesc(json, true));
}

/* The elements of the array property userServiceDescriptions, in order. */
static std::vector<CJson> elements_of(const CJson &doc)
{
    std::vector<CJson> out;
    CJson array = doc.getObjectItemCaseSensitive("userServiceDescriptions");
    if (array.isArray()) {
        for (auto element : array) out.push_back(element);
    }
    return out;
}

static void dump(const char *name, const std::string &text)
{
    const char *dir = std::getenv("MBSF_TEST_DUMP_DIR");
    if (!dir || !*dir) return;
    std::ofstream out(std::string(dir) + "/" + name, std::ios::binary);
    out << text;
}

/* Whether the generated model, which requires userServiceDescriptions, accepts the text as a User Service Descriptions document. */
static bool model_accepts(const std::string &text, size_t services)
{
    try {
        reftools::mbsf::UserServiceDescriptions model(text, false);
        return model.getUserServiceDescriptions().size() == services;
    } catch (const ModelException &) {
        return false;
    }
}

int main(int argc, char *argv[])
{
    /* announcement.json of an Ingest Session: one service. */
    auto one = make_service("one");
    const std::string one_text = UserServiceAnnBundle::announcementDocument(one);
    dump("announcement-one.json", one_text);
    CJson one_doc = CJson::parse(one_text);
    check(one_doc.isObject(), "announcement.json is a JSON object");
    check(one_doc.getObjectItemCaseSensitive("userServiceDescriptions").isArray(),
          "announcement.json has the array property userServiceDescriptions");
    check(elements_of(one_doc).size() == 1, "announcement.json conveys one User Service Description");
    check(one_doc.getObjectItemCaseSensitive("serviceIds").isNull() && one_doc.getObjectItemCaseSensitive("class").isNull(),
          "announcement.json is not a bare User Service Description object (no serviceIds or class at the root)");
    check(one_doc.getObjectItemCaseSensitive("version").isNull(),
          "announcement.json sets no version, an optional property no clause obliges the MBSF to set");
    {
        auto elements = elements_of(one_doc);
        check(elements.size() == 1 && elements[0] == one->json(true),
              "the one User Service Description carries everything the service holds, unchanged");
    }
    check(model_accepts(one_text, 1), "the generated model reads announcement.json as a User Service Descriptions document of one service");
    check(!model_accepts(one->json(true).serialise(), 1),
          "control: the generated model refuses the bare User Service Description object that announcement.json used to be");

    /* The root of an MBS-5 answer: several services in one document, in the order given. */
    auto two = make_service("two");
    auto three = make_service("three");
    const std::vector<std::shared_ptr<reftools::mbsf::UserServiceDescription>> three_services{
        one->userServiceDescription(), two->userServiceDescription(), three->userServiceDescription()};
    const std::string three_text = UserServiceDesc::descriptionsDocument(three_services).serialise();
    dump("mbs5-three.json", three_text);
    CJson three_doc = CJson::parse(three_text);
    {
        auto elements = elements_of(three_doc);
        check(elements.size() == 3, "a document of three services conveys three User Service Description objects");
        check(elements.size() == 3 && elements[0] == one->json(true) && elements[1] == two->json(true) && elements[2] == three->json(true),
              "the objects are the services' own, in the order given");
    }
    check(three_doc.getObjectItemCaseSensitive("version").isNull(), "a document of several services sets no version either");
    check(model_accepts(three_text, 3), "the generated model reads it as a User Service Descriptions document of three services");

    /* What the MBS-5 handler built before it shared this function: the same bytes. */
    {
        reftools::mbsf::UserServiceDescriptions before;
        before.addUserServiceDescriptions(one->userServiceDescription());
        before.addUserServiceDescriptions(two->userServiceDescription());
        before.addUserServiceDescriptions(three->userServiceDescription());
        check(before.toJSON(false).serialise() == three_text,
              "the document is byte for byte what the MBS-5 handler built before it used this function");
    }

    /* A document conveys one or more objects. */
    bool threw = false;
    try {
        UserServiceDesc::descriptionsDocument({});
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    check(threw, "no User Service Description at all is refused, not written as an empty array");
    threw = false;
    try {
        UserServiceDesc::descriptionsDocument({nullptr, nullptr});
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    check(threw, "entries that are all empty are refused too");
    {
        CJson doc = UserServiceDesc::descriptionsDocument({nullptr, two->userServiceDescription()});
        auto elements = elements_of(doc);
        check(elements.size() == 1 && elements[0] == two->json(true), "an empty entry among others is skipped");
    }

    std::printf("%d checks, %d failed\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
