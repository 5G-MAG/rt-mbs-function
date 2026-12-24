/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the mbsDistSessState of a request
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

/* Case d03813f4b04a (card 601). The MBSF took the mbsDistSessState of the Distribution Sessions from the body of a POST, a PUT or a PATCH, where the specification
 * gives the attribute to the response only.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “This attribute shall only be present in the HTTP POST/PUT/PATCH response to the corresponding MBS User Data Ingest session creation or update/modification request.”
 *
 * A request that carries it is a request of the Application Provider that the specification does not provide for, and the MBSF used it as the way to hold a
 * Distribution Session in a state where no active periods are given. As the attribute is for the response, the default is now ignore: the attribute of a request is
 * left out before anything is read from it and the state is the MBSF's own, the one of the schedule, or active where there is none. A deployment that depends on the
 * hold sets mbsf.requestedDistSessState to accept, which is what the MBSF did before.
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: “the MBS User Data Ingest Session shall stay active until it is explicitly terminated by the AF.”
 *
 * The specification does not say what a server does with an attribute that it gives to the response only, so neither choice is the one it requires. The answer
 * to a GET is another matter: it is no response to a creation or an update, so it does not carry the attribute (rs::forRetrieval()). */

#include <cstdio>
#include <string>

#include "openapi/model/CJson.hh"

#include "RequestedStateRules.hh"

namespace rs = com::fiveg_mag::ref_tools::mbsf::requestedstate;
using fiveg_mag_reftools::CJson;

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

static std::string str(const CJson &parent, const char *name)
{
    const CJson item(parent.getObjectItemCaseSensitive(name));
    return item.isString() ? std::string(item) : std::string();
}

int main()
{
    /* mbsf.requestedDistSessState */
    check(rs::defaultMode() == rs::Mode::IGNORE, "without the configuration the attribute of a request is ignored, as the specification gives it to the response only");
    check(rs::parseMode("accept") && *rs::parseMode("accept") == rs::Mode::ACCEPT, "the configuration accept keeps the attribute of a request");
    check(rs::parseMode("ignore") && *rs::parseMode("ignore") == rs::Mode::IGNORE, "the configuration ignore leaves it out");
    check(!rs::parseMode("") && !rs::parseMode("Ignore") && !rs::parseMode("true") && !rs::parseMode("ignore "), "no other value is one");

    /* The body of a POST or a PUT */
    const CJson body(CJson::parse("{\"mbsUserServId\":\"svc1\",\"mbsDisSessInfos\":{"
                                  "\"ds1\":{\"distrMethod\":\"OBJECT\",\"maxContBitRate\":\"10 Mbps\",\"mbsDistSessState\":\"ESTABLISHED\"},"
                                  "\"ds2\":{\"distrMethod\":\"PACKET\",\"maxContBitRate\":\"2 Mbps\",\"mbsDistSessState\":\"ACTIVE\"},"
                                  "\"ds3\":{\"distrMethod\":\"PACKET\",\"maxContBitRate\":\"1 Mbps\"}}}"));
    const CJson without(rs::withoutRequestedState(body));
    const CJson infos(without.getObjectItemCaseSensitive("mbsDisSessInfos"));
    check(infos.isObject() && infos.arraySize() == 3, "every Distribution Session is still in the body");
    check(infos.getObjectItemCaseSensitive("ds1").getObjectItemCaseSensitive("mbsDistSessState").isNull() &&
          infos.getObjectItemCaseSensitive("ds2").getObjectItemCaseSensitive("mbsDistSessState").isNull(), "none has the state any more");
    check(str(infos.getObjectItemCaseSensitive("ds1"), "distrMethod") == "OBJECT" && str(infos.getObjectItemCaseSensitive("ds1"), "maxContBitRate") == "10 Mbps" &&
          str(infos.getObjectItemCaseSensitive("ds2"), "distrMethod") == "PACKET", "and the rest of each is as it was sent");
    check(str(infos.getObjectItemCaseSensitive("ds3"), "maxContBitRate") == "1 Mbps", "one that had no state is as it was");
    check(str(without, "mbsUserServId") == "svc1", "so are the other attributes of the body");
    check(str(body.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds1"), "mbsDistSessState") == "ESTABLISHED", "the body that was given is not changed");

    /* The body of a PATCH names what changes, and an entry that is null deletes the Distribution Session */
    const CJson patch(CJson::parse("{\"mbsDisSessInfos\":{\"ds1\":{\"mbsDistSessState\":\"INACTIVE\",\"mbsFSAId\":\"A0B1C2\"},\"ds2\":null}}"));
    const CJson patch_without(rs::withoutRequestedState(patch));
    const CJson patch_infos(patch_without.getObjectItemCaseSensitive("mbsDisSessInfos"));
    check(patch_infos.getObjectItemCaseSensitive("ds1").getObjectItemCaseSensitive("mbsDistSessState").isNull() &&
          str(patch_infos.getObjectItemCaseSensitive("ds1"), "mbsFSAId") == "A0B1C2", "the state of an entry of a patch is left out and what changes is not");
    check(patch_infos.arraySize() == 2 && patch_infos.getObjectItemCaseSensitive("ds2").isNull(), "a null entry, which deletes a Distribution Session, is kept");

    /* Bodies that have nothing to leave out */
    const CJson no_infos(CJson::parse("{\"mbsUserServId\":\"svc1\"}"));
    check(str(rs::withoutRequestedState(no_infos), "mbsUserServId") == "svc1", "a body without Distribution Sessions is as it was");

    /* The answer to a GET of one session, and of the collection */
    const CJson stored(CJson::parse("{\"mbsUserServId\":\"svc1\",\"mbsDisSessInfos\":{"
                                    "\"ds1\":{\"distrMethod\":\"OBJECT\",\"mbsDistSessState\":\"ACTIVE\"},"
                                    "\"ds2\":{\"distrMethod\":\"PACKET\",\"mbsDistSessState\":\"INACTIVE\"}}}"));
    const CJson one(rs::forRetrieval(stored));
    const CJson one_infos(one.getObjectItemCaseSensitive("mbsDisSessInfos"));
    check(str(one, "mbsUserServId") == "svc1", "the answer to a GET keeps what is not the state");
    check(!CJson(CJson(one_infos.getObjectItemCaseSensitive("ds1")).getObjectItemCaseSensitive("mbsDistSessState")).isString() &&
          !CJson(CJson(one_infos.getObjectItemCaseSensitive("ds2")).getObjectItemCaseSensitive("mbsDistSessState")).isString(),
          "the answer to a GET of one session carries no mbsDistSessState");
    check(str(CJson(one_infos.getObjectItemCaseSensitive("ds2")), "distrMethod") == "PACKET", "and keeps the other attributes of the Distribution Sessions");

    CJson collection(CJson::newArray());
    collection.append(stored);
    collection.append(stored);
    const CJson many(rs::forRetrieval(collection));
    check(many.isArray() && many.arraySize() == 2, "the answer to a GET of the collection has the sessions it had");
    bool none = true;
    for (std::size_t idx = 0; idx < many.arraySize(); idx++) {
        const CJson infos(many.index(idx).getObjectItemCaseSensitive("mbsDisSessInfos"));
        for (std::size_t entry = 0; entry < infos.arraySize(); entry++) {
            if (CJson(infos.index(entry).getObjectItemCaseSensitive("mbsDistSessState")).isString()) none = false;
        }
    }
    check(none, "none of them carries an mbsDistSessState");
    check(CJson(CJson(stored.getObjectItemCaseSensitive("mbsDisSessInfos")).getObjectItemCaseSensitive("ds1")).isObject() &&
          CJson(CJson(CJson(stored.getObjectItemCaseSensitive("mbsDisSessInfos")).getObjectItemCaseSensitive("ds1")).getObjectItemCaseSensitive("mbsDistSessState")).isString(),
          "the stored session is not changed by it");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
