/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the in-session Object Repair Parameters of an announced Distribution Session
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

/* Case 49eab36061aa, the Object Repair Parameters of a Distribution Session Description for the repair during the session.
 *
 * TS 26.517 V19.3.0 clause 5.1.1: “Each Distribution Session Description object may include Object Repair Parameters objects for in-session repair and for post-session repair.”
 *
 * TS 26.517 V19.3.0 clause 5.2.8: “The maximum number of incomplete transmission objects that the MBS Client is allowed to repair out of the last 100 objects received on this session. If not present, the value is assumed to be 100.0. Not present for post-session Object Repair.”
 *
 * TS 26.517 V19.3.0 clause 5.2.8: “If present, at least one of the contained parameters shall be present.”
 *
 * TS 26.502 V19.6.0 clause 4.5.8: “Different parameters may be provided for in-session repair (see clause 5.6.2) and post-session repair (see clause 5.6.3).”
 *
 * TS 26.502 V19.6.0 clause 4.5.8: “The same URL is used for both in-session repair (see clause 5.6.2) and post-session repair (see clause 5.6.3).”
 *
 * TS 26.517 V19.3.0 clause 6.2.3.1: “The Object Repair mechanism for FLUTE shall not be used with the OBJECT_STREAMING mode (as specified in clause 6.2.3.5) in this Release.”
 *
 * The MBSF wrote only the parameters of the repair after the session. The operator gives those of the repair during the session as well, and a session that has an
 * object repair base URL is announced with them, apart from an OBJECT_STREAMING session. */

#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>

#include "ObjRepairParameters.hh"
#include "ObjectRepairLocator.hh"

#include "openapi/model/CJson.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;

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

/* The JSON of the object without the white space between its tokens */
static std::string compact_json(const std::shared_ptr<reftools::mbsf::ObjectRepairParameters> &model)
{
    std::string text = model->toJSON(false).serialise();
    text.erase(std::remove_if(text.begin(), text.end(), [](char c) { return c == ' ' || c == '\n' || c == '\t'; }), text.end());
    return text;
}

int main()
{
    const std::optional<std::string> repair = "http://as.example/repair/s1/";
    const std::optional<std::string> distribution = "http://mbstf.example/dist/s1/";

    {
        objectrepair::InSessionSettings all;
        all.offsetTime = 2;
        all.randomTimePeriod = 5;
        all.repairLimitPercentage = 10.0;
        const auto announced = objectrepair::inSession(all, false, repair, distribution);
        check(announced.has_value(), "49eab36061aa a session with the settings of the repair during the session and a repair base URL has in-session parameters");
        check(announced && announced->settings.offsetTime == 2 && announced->settings.randomTimePeriod == 5 && announced->settings.repairLimitPercentage == 10.0,
              "49eab36061aa the in-session parameters are the settings that the operator gave");
        check(announced && announced->repairBaseLocator == *repair, "49eab36061aa d2696a35516d the repair base URL is the one of the repair after the session");
        check(announced && announced->distributionBaseLocator == distribution, "49eab36061aa the distribution base URL goes with it");
    }

    {
        objectrepair::InSessionSettings only_limit;
        only_limit.repairLimitPercentage = 25.5;
        const auto announced = objectrepair::inSession(only_limit, false, repair, std::nullopt);
        check(announced.has_value(), "49eab36061aa one setting is enough for the in-session parameters to be announced");
        check(announced && !announced->settings.offsetTime && !announced->settings.randomTimePeriod && announced->settings.repairLimitPercentage == 25.5,
              "49eab36061aa the settings that were not given stay absent, they are not announced as zero");
    }

    {
        objectrepair::InSessionSettings only_offset;
        only_offset.offsetTime = 0;
        check(objectrepair::inSession(only_offset, false, repair, distribution).has_value(), "49eab36061aa an offset time of zero given by the operator is a setting");
    }

    {
        objectrepair::InSessionSettings none;
        check(!objectrepair::inSession(none, false, repair, distribution).has_value(), "49eab36061aa no setting given, no in-session parameters");
    }

    {
        objectrepair::InSessionSettings all;
        all.offsetTime = 2;
        all.randomTimePeriod = 5;
        all.repairLimitPercentage = 10.0;
        check(!objectrepair::inSession(all, true, repair, distribution).has_value(), "49eab36061aa an OBJECT_STREAMING session has no in-session parameters, the repair is not used with it");
        check(!objectrepair::inSession(all, false, std::nullopt, distribution).has_value(), "49eab36061aa d2696a35516d a session with no repair base URL has no in-session parameters");
    }

    /* what the Distribution Session Description carries */
    {
        objectrepair::InSessionSettings all;
        all.offsetTime = 2;
        all.randomTimePeriod = 5;
        all.repairLimitPercentage = 10.0;
        const auto announced = objectrepair::inSession(all, false, repair, distribution);
        if (announced) {
            const std::string text = compact_json(objectrepair::model(*announced));
            check(text.find("\"offsetTime\":2") != std::string::npos && text.find("\"randomTimePeriod\":5") != std::string::npos &&
                      text.find("\"backOffParameters\"") != std::string::npos,
                  "49eab36061aa the back-off parameters of the repair during the session are the offset time and the random time period");
            check(text.find("\"repairLimitPercentage\":10") != std::string::npos, "49eab36061aa the repair limit percentage is announced");
            check(text.find("\"objectRepairBaseLocator\":\"http://as.example/repair/s1/\"") != std::string::npos, "49eab36061aa the object repair base URL is announced");
            check(text.find("\"objectDistributionBaseLocator\":\"http://mbstf.example/dist/s1/\"") != std::string::npos, "49eab36061aa the object distribution base URL is announced");
        } else {
            check(false, "49eab36061aa the parameters of the repair during the session could not be built");
        }

        objectrepair::InSessionSettings only_limit;
        only_limit.repairLimitPercentage = 25.5;
        const auto limit = objectrepair::inSession(only_limit, false, repair, std::nullopt);
        if (limit) {
            const std::string text = compact_json(objectrepair::model(*limit));
            check(text.find("\"backOffParameters\"") == std::string::npos, "49eab36061aa no back-off parameters are announced when the operator gave none, as at least one of them would have to be present");
            check(text.find("\"repairLimitPercentage\":25.5") != std::string::npos, "49eab36061aa the repair limit percentage that is given alone is announced");
        } else {
            check(false, "49eab36061aa the parameters of the repair during the session with a limit alone could not be built");
        }
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
