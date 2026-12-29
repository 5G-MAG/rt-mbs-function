/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the language of the names and descriptions of a User Service Description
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

/* Case ca0ecf5e1799 (the language of a service name) and case 71652aa99bbc (the language of a service description), the same rule in two rows, and case
 * 06d2e4386ce2, the language that the MBS Application Provider gives for the name and the description, which is the one that they are announced in.
 *
 * TS 26.517 V19.3.0 clause 5.2.3: “Language of the service name encoded using an ISO "alpha-3" language code according to ISO 639-2 [28].”
 * TS 26.517 V19.3.0 clause 5.2.3: “Language of the service description encoded using an ISO "alpha-3" language code according to ISO 639-2 [28].”
 *
 * The MBS Application Provider gives the language as a string without a form (TS 29.580 V19.6.0 table 6.1.6.2.3-1), so the MBSF announces the name or the
 * description that has an alpha-3 code, in the lower case that ISO 639-2 writes it in, and leaves out one that has not: the property lang is mandatory
 * of an entry and the arrays are optional, and no clause tells the MBSF which of the two codes a language of two letters stands for. */

#include <cstdio>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "UserServiceDesc.hh"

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

using Texts = std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> >;

static std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> text(const std::string &text, const std::string &lang)
{
    return std::make_shared<UserServiceDesc::serviceNameLanguageDescription>(text, lang);
}

/* "lang:text" of each name that the description announces */
static std::vector<std::string> announced_names(const UserServiceDesc &desc)
{
    std::vector<std::string> result;
    const auto &names = desc.names();
    if (!names.has_value()) return result;
    for (const auto &name : names.value()) {
        if (name.has_value() && name.value()) result.push_back(name.value()->getLang() + ":" + name.value()->getName());
    }
    return result;
}

static std::vector<std::string> announced_descriptions(const UserServiceDesc &desc)
{
    std::vector<std::string> result;
    const auto &descriptions = desc.descriptions();
    if (!descriptions.has_value()) return result;
    for (const auto &description : descriptions.value()) {
        if (description.has_value() && description.value()) {
            result.push_back(description.value()->getLang() + ":" + description.value()->getDescription());
        }
    }
    return result;
}

int main()
{
    reftools::mbsf::UserServiceDescription::ServiceIdsType ids{"urn:test:service"};

    {
        const Texts names{text("Service", "eng"), text("Dienst", "DEU"), text("Servicio", "es"), text("Service", "en-GB"), text("Nom", ""), text("Name", "e1g")};
        const Texts descriptions{text("A service", "eng"), text("Ein Dienst", "DEU"), text("Un servicio", "es"), text("Un service", "fr-CA"), text("Eine", "")};
        UserServiceDesc desc(ids, "urn:example:class", names, descriptions, {}, std::nullopt, std::nullopt);
        const auto announced = announced_names(desc);
        const auto described = announced_descriptions(desc);
        check(announced == std::vector<std::string>({"eng:Service", "deu:Dienst"}),
              "ca0ecf5e1799 06d2e4386ce2 only the names with a code of three letters are announced, in lower case");
        check(described == std::vector<std::string>({"eng:A service", "deu:Ein Dienst"}),
              "71652aa99bbc only the descriptions with a code of three letters are announced, in lower case");
    }

    {
        /* the arrays are optional: when no language is usable, none is announced */
        const Texts names{text("Servicio", "es")};
        const Texts descriptions{text("Un servicio", "spanish")};
        UserServiceDesc desc(ids, "urn:example:class", names, descriptions, {}, std::nullopt, std::nullopt);
        check(announced_names(desc).empty(), "ca0ecf5e1799 a name whose language is not a code leaves no names");
        check(announced_descriptions(desc).empty(), "71652aa99bbc a description whose language is not a code leaves no descriptions");
        const fiveg_mag_reftools::CJson json(desc.json(false));
        check(json.getObjectItemCaseSensitive("names").isNull(), "ca0ecf5e1799 the User Service Description carries no names property then");
        check(json.getObjectItemCaseSensitive("descriptions").isNull(), "71652aa99bbc the User Service Description carries no descriptions property then");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
