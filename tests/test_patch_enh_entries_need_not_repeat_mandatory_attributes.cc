/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: a PATCH entry of an MBS Distribution Session where MBSPatchEnh is negotiated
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

/* A PATCH to an Individual MBS User Data Ingest Session that names one attribute of a Distribution Session was answered 400 MANDATORY_IE_MISSING (maxContBitRate),
 * even where the MBSPatchEnh feature is negotiated. The MBSF checked each entry of mbsDisSessInfos as a whole MBSDistributionSessionInfo.
 *
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “feature is supported, the MBSUserDataIngSessionPatch data type is deprecated and the MBSUserDataIngSessionPatchEnh should be used instead in the HTTP PATCH request body.”
 *
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “The attributes that may be updated/modified at any time are as follows:”
 *
 * The attributes that follow are the MBS Service Information, the MBS FSA Identifier and the target service areas, to be changed in an entry of the map. The entry
 * is of the type MBSDistributionSessionInfoRm, which the OpenAPI of the specification gives the mandatory attributes of the whole type:
 *
 * TS 29.580 V19.6.0 clause 6.2.6.2.20: “This data type is defined in the same way as the MBSDistributionSessionInfo data type defined in clause 6.2.6.2.3 but with the OpenAPI”
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “Represents the maximum bit rate for content distribution in this MBS Distribution Session.”
 *
 * That is the specification's own tension: the attributes may be updated one by one, and the entry that does so has to carry two more. TS 29.501 expects a body that
 * is a patch to be of a type that does not have the mandatory attributes of the whole:
 *
 * TS 29.501 V19.5.0 clause 5.3.8.2: “A derived structured data type is beneficial if the data types used to describe a complete representation of the resource contains mandatory attributes, if attributes are allowed to be removed by the PATCH operation”
 *
 * So, where the feature is negotiated, the entry of a Distribution Session that the Ingest Session holds is checked together with the mandatory attributes that it
 * has, patchenh::completeEntries(). A body is still checked for the type of each attribute it carries, and the merged result is still checked as the whole MBS
 * User Data Ingest Session. An entry for a Distribution Session that the Ingest Session does not hold creates one, which is given as the whole type:
 *
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “the AF shall include its properties encoded using the MBSDistributionSessionInfo data structure as a new map entry within the”
 *
 * This is reported as a defect of the specification (the OpenAPI of MBSDistributionSessionInfoRm requires distrMethod and maxContBitRate), and what is done is the
 * reading that lets the attributes be updated one by one. Where the feature is not negotiated nothing changes. */

#include <cstdio>
#include <string>

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserDataIngSessionPatchEnh.h"

#include "PatchEnhRules.hh"

namespace pe = com::fiveg_mag::ref_tools::mbsf::patchenh;
using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using reftools::mbsf::MBSUserDataIngSessionPatchEnh;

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

/** What reading @p patch as the PATCH body gives: empty when it is accepted, the problem when it is not. */
static std::string read_patch(const CJson &patch)
{
    try {
        MBSUserDataIngSessionPatchEnh model(patch, true);
    } catch (const ModelException &ex) {
        return ex.what();
    }
    return std::string();
}

/** The string that @p parent has under @p name, empty when it has none. */
static std::string str(const CJson &parent, const char *name)
{
    const CJson item(parent.getObjectItemCaseSensitive(name));
    return item.isString() ? std::string(item) : std::string();
}

static bool contains(const std::string &text, const std::string &part)
{
    return text.find(part) != std::string::npos;
}

int main()
{
    const CJson stored(CJson::parse("{\"mbsDisSessInfos\":{\"ds1\":{\"distrMethod\":\"OBJECT\",\"maxContBitRate\":\"10 Mbps\",\"mbsFSAId\":\"000001\"},"
                                    "\"ds2\":{\"distrMethod\":\"PACKET\",\"maxContBitRate\":\"2 Mbps\"}}}"));

    /* The entry that changes one attribute. */
    const CJson one(CJson::parse("{\"mbsDisSessInfos\":{\"ds1\":{\"mbsFSAId\":\"A0B1C2\"}}}"));
    const std::string before(read_patch(one));
    check(contains(before, "maxContBitRate") || contains(before, "distrMethod"), "the entry that names one attribute is refused for the mandatory attributes it leaves out as it is");
    const CJson completed(pe::completeEntries(one, stored));
    check(read_patch(completed).empty(), "with the mandatory attributes of the Distribution Session it is accepted");
    const CJson entry(completed.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds1"));
    check(str(entry, "mbsFSAId") == "A0B1C2", "and the attribute it changes is as it was sent");
    check(str(entry, "distrMethod") == "OBJECT" && str(entry, "maxContBitRate") == "10 Mbps", "the mandatory attributes are those of the Distribution Session");
    check(one.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds1").getObjectItemCaseSensitive("distrMethod").isNull(),
          "the body that was sent is not changed");

    /* What the entry does say stays. */
    {
        const CJson own(CJson::parse("{\"mbsDisSessInfos\":{\"ds1\":{\"maxContBitRate\":\"20 Mbps\"}}}"));
        const CJson done(pe::completeEntries(own, stored));
        const CJson ds1(done.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds1"));
        check(str(ds1, "maxContBitRate") == "20 Mbps" && str(ds1, "distrMethod") == "OBJECT", "an attribute that the entry gives is not replaced by the one that was stored");
        check(read_patch(done).empty(), "and it is accepted");
    }

    /* The other members of the body, and several entries. */
    {
        const CJson both(CJson::parse("{\"actPeriodsRepRule\":null,\"mbsDisSessInfos\":{\"ds1\":{\"mbsFSAId\":\"A0B1C2\"},\"ds2\":{\"maxContDelay\":80}}}"));
        const CJson done(pe::completeEntries(both, stored));
        check(done.getObjectItemCaseSensitive("actPeriodsRepRule").isNull() && done.arraySize() == 2 && done.index(0).key() && std::string(done.index(0).key()) == "actPeriodsRepRule",
              "the other members of the body are kept");
        check(read_patch(done).empty(), "every entry that names a Distribution Session of the Ingest Session is completed");
        const CJson ds2(done.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds2"));
        check(str(ds2, "maxContBitRate") == "2 Mbps" && str(ds2, "distrMethod") == "PACKET", "each from its own Distribution Session");
    }

    /* A Distribution Session that the Ingest Session does not hold is created, as the whole type. */
    {
        const CJson added(CJson::parse("{\"mbsDisSessInfos\":{\"ds3\":{\"mbsFSAId\":\"A0B1C2\"}}}"));
        const CJson done(pe::completeEntries(added, stored));
        const std::string problem(read_patch(done));
        check(!problem.empty() && (contains(problem, "maxContBitRate") || contains(problem, "distrMethod")),
              "an entry for a Distribution Session that is not there is not completed, and is refused for the mandatory attributes");
    }

    /* A removal and a body that has no entries. */
    {
        const CJson removal(CJson::parse("{\"mbsDisSessInfos\":{\"ds2\":null}}"));
        const CJson done(pe::completeEntries(removal, stored));
        check(done.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("ds2").isNull() && done.getObjectItemCaseSensitive("mbsDisSessInfos").arraySize() == 1,
              "d6288db67b01 the entry that removes a Distribution Session stays null");
        const CJson periods(CJson::parse("{\"actPeriodsRepRule\":null}"));
        check(pe::completeEntries(periods, stored) == periods, "a body with no entries is as it was");
        check(pe::completeEntries(one, CJson::parse("{}")) == one, "with nothing stored there is nothing to complete from");
    }

    /* A type that is wrong stays wrong. */
    {
        const CJson wrong(CJson::parse("{\"mbsDisSessInfos\":{\"ds1\":{\"mbsFSAId\":7}}}"));
        check(!read_patch(pe::completeEntries(wrong, stored)).empty(), "an attribute of the wrong type is refused as before");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
