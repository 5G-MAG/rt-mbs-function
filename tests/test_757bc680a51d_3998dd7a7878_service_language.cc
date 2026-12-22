/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the main service language of the announcement, unit test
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

/* Covers servicelang::announced(), which gives the serviceLanguage of the User Service Description of an MBS User Service Announcement from the main service
 * language (mainServLang) that the MBS Application Provider gave the MBS User Service, and the UserServiceDesc that carries it. The MBSF read the language
 * and built every announcement without it, so serviceLanguage was never announced.
 *
 * Case 757bc680a51d (ProjectTrackers card 290) and case 3998dd7a7878 (card 646), the same property in the two specifications.
 *
 * TS 26.502 V19.6.0 Table 4.5.7-1: "Main service language | 0..1 | | The main language of the MBS User Service."
 *
 * TS 26.517 V19.3.0 Table 5.2.3-1: “serviceLanguage | string | O | 0..1 | The Main service language of the MBS User Service as defined in table 4.5.7-1 of TS 26.502 [6], encoded using an ISO "alpha-3" language code according to ISO 639-2 [28].”
 *
 * TS 29.580 gives the language to the MBSF as a string without a form (mainServLang, Table 6.1.6.2.2-1), so a value that is not three letters is not announced:
 * the attribute is optional, and a value of another form is not an ISO 639-2 alpha-3 code.
 */

#include "ServiceLanguage.hh"
#include "UserServiceDesc.hh"

#include "openapi/model/CJson.hh"

#include <cstdio>
#include <list>
#include <memory>
#include <optional>
#include <string>

using namespace com::fiveg_mag::ref_tools::mbsf;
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
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

static std::optional<std::string> announced(const char *language)
{
    return servicelang::announced(language ? std::optional<std::string>(language) : std::nullopt);
}

int main()
{
    check(announced("eng") == std::optional<std::string>("eng"), "757bc680a51d a main service language of three letters is announced as it is");
    check(announced("fra") == std::optional<std::string>("fra"), "757bc680a51d another alpha-3 code is announced as it is");
    check(announced("ENG") == std::optional<std::string>("eng"), "757bc680a51d the code is announced in the lower case that ISO 639-2 writes it in");
    check(!announced("en").has_value(), "757bc680a51d a two-letter code is not announced, as no clause says which of two codes to take");
    check(!announced("english").has_value(), "757bc680a51d a language written out is not announced");
    check(!announced("en-GB").has_value(), "757bc680a51d a language tag is not announced");
    check(!announced("e1g").has_value(), "757bc680a51d three characters that are not all letters are not announced");
    check(!announced("").has_value(), "757bc680a51d an empty language is not announced");
    check(!announced(nullptr).has_value(), "757bc680a51d no main service language, no serviceLanguage");

    /* The description of the announcement carries it. */
    {
        std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> > names{
            std::make_shared<UserServiceDesc::serviceNameLanguageDescription>("Service", "eng")};
        std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription> > descriptions{
            std::make_shared<UserServiceDesc::serviceNameLanguageDescription>("A service", "eng")};
        reftools::mbsf::UserServiceDescription::ServiceIdsType ids{"urn:test:service"};
        UserServiceDesc with(ids, "urn:example:class", names, descriptions, {}, std::nullopt, announced("eng"));
        UserServiceDesc without(ids, "urn:example:class", names, descriptions, {}, std::nullopt, announced("en"));
        const CJson with_json(with.json(false));
        const CJson without_json(without.json(false));
        const CJson language(with_json.getObjectItemCaseSensitive("serviceLanguage"));
        check(language.isString() && std::string(language) == "eng",
              "3998dd7a7878 the User Service Description carries serviceLanguage when a language is announced");
        check(without_json.getObjectItemCaseSensitive("serviceLanguage").isNull(),
              "3998dd7a7878 the User Service Description carries no serviceLanguage when none is announced");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
