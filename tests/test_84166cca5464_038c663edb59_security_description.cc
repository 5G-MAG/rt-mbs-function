/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Security Description of an announced MBS Distribution Session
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

/* Cases 84166cca5464, 038c663edb59 and ffe460da746d, the SecurityDescription of the DistributionSessionDescription of an MBS Distribution Session that the MBSSF protects.
 *
 * TS 26.517 V19.3.0 clause 5.2.10: “In order to support the transport security for MBS, the DistributionSessionDescription object may contain an object of type SecurityDescription indicating the User Plane security parameters for the MBS Distribution Session as defined in table 4.5.8-1 of TS 26.502 [6].”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “A list of key management servers (i.e., MBSSF instances). At least one endpoint address shall be listed.”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “Indicates whether UICC-based key management is required for the parent MBS Distribution Session. If false or omitted, this is not required.”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “Indicates whether the 2G GBA is permitted for the parent MBS Distribution Session. If false or omitted, this is not permitted.”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “If present, at least one of the contained parameters shall be present. If omitted, no back-off delay is required.”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “The minimum time that an MBSF Client shall wait after initiating reception of the parent MBS User Distribution Session before sending its first MSK request.”
 *
 * TS 26.517 V19.3.0 table 5.2.10-1: “The maximum time window length over which an MBSF Client shall calculate the value of RandomTime to be used as a delay to its first MSK request in addition to offsetTime.”
 *
 * TS 33.501 V19.7.0 clause W.4.2: “It may include indications for which security procedures are supported by the network: control-plane procedure or user-plane procedure.”
 *
 * The announcement indicates the user-plane procedure with the key management servers of MBS-10 (mBSSFAddresses) and the MSK that is asked of them; that it
 * does not announce the control-plane procedure as well is the choice of this implementation, as the clause only says “may”.
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “Key Domain ID = MCC || MNC and is 3 bytes long.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “The Key Number part value zero (0x0) is reserved for special use to denote the current MSK.”
 *
 * Table 5.2.10-1 names the two identifiers mSKId and mSKDomainId, and the OpenAPI of annex A.2 of the same specification mBSId and mBSDomainId. The announcement
 * is JSON that the MBS Client reads by the OpenAPI, so the names are those of annex A.2 (the model generated from it, setMBSId() and setMBSDomainId()). The
 * specifications do not say how the two strings are coded; the coding is the Base64 of the octets (3 for the domain, 4 for the MSK ID with the Key Number part
 * zero) that the XML of the key management messages uses for the same identifiers.
 *
 * Before, no Distribution Session was announced with a SecurityDescription (git grep SecurityDescription in src found no use of the model). The rules are
 * securitydesc::violation(), which the configuration is checked with, and securitydesc::model(), which builds what is set in the description of each
 * protected Distribution Session. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "DistributionSessionDesc.hh"
#include "SecurityDescriptionRules.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistributionMethod.h"

using fiveg_mag_reftools::CJson;
using com::fiveg_mag::ref_tools::mbsf::DistributionSessionDesc;
namespace securitydesc = com::fiveg_mag::ref_tools::mbsf::securitydesc;
namespace mbssf = com::fiveg_mag::ref_tools::mbssf;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::string string_of(const CJson &json, const char *name)
{
    CJson member(json.getObjectItemCaseSensitive(name));
    return member.isString() ? std::string(member) : std::string("<not a string>");
}

static securitydesc::Settings basic()
{
    securitydesc::Settings s;
    s.mbssfAddresses.push_back("https://mbssf.example.org:8443");
    return s;
}

int main(int, char *[])
{
    const auto domain = mbssf::KeyDomainId::fromPlmn("001", "01").value();

    /* What can be announced. */
    CHECK(!securitydesc::violation(basic()), "a key management server and nothing else can be announced");
    {
        securitydesc::Settings s;
        CHECK(securitydesc::violation(s).has_value(), "at least one key management server address is needed");
        s.mbssfAddresses.push_back("mbssf.example.org");
        CHECK(securitydesc::violation(s).has_value(), "an address is an absolute URL, a host name alone is not");
        s.mbssfAddresses = {"https://mbssf.example.org", "http://"};
        CHECK(securitydesc::violation(s).has_value(), "a URL without a host is not one");
        s = basic();
        s.backOffOffsetTime = -1;
        CHECK(securitydesc::violation(s).has_value(), "a negative offsetTime is refused");
        s = basic();
        s.backOffRandomTimePeriod = -5;
        CHECK(securitydesc::violation(s).has_value(), "a negative randomTimePeriod is refused");
    }

    /* The identifiers. */
    CHECK(securitydesc::keyDomainText(domain) == "APEQ", "the Key Domain ID of MCC 001 and MNC 01 is three octets, 00 f1 10, in Base64");
    CHECK(securitydesc::mskIdText(0x0102) == "AQIAAA==", "the MSK ID is the Key Group and a Key Number of zero, four octets, in Base64");

    /* The object that the announcement carries. */
    {
        auto description = securitydesc::model(basic(), domain, 0x0102);
        CHECK(description != nullptr, "the Security Description is made for a valid configuration");
        CJson json(description->toJSON(false));
        CJson addresses(json.getObjectItemCaseSensitive("mBSSFAddresses"));
        CHECK(addresses.isArray() && addresses.arraySize() == 1 && std::string(addresses.index(0)) == "https://mbssf.example.org:8443",
              "ffe460da746d mBSSFAddresses lists the key management server, which indicates the user-plane procedure");
        CJson info(json.getObjectItemCaseSensitive("mBSServiceKeyInfo"));
        CHECK(info.isObject(), "mBSServiceKeyInfo is present");
        CHECK(string_of(info, "mBSId") == "AQIAAA==", "the MSK is identified by its Key Group and the Key Number zero");
        CHECK(string_of(info, "mBSDomainId") == "APEQ", "and the domain by the Key Domain ID");
        CHECK(json.getObjectItemCaseSensitive("uICCKeyManagement").isNull(), "UICC key management is not announced when it is not required");
        CHECK(json.getObjectItemCaseSensitive("2GGBAallowed").isNull(), "2G GBA is not announced when it is not permitted");
        CHECK(json.getObjectItemCaseSensitive("backOffParameters").isNull(), "no back-off is announced when none is configured");
    }
    {
        securitydesc::Settings s = basic();
        s.mbssfAddresses.push_back("https://mbssf2.example.org");
        s.uiccKeyManagement = true;
        s.gba2gAllowed = true;
        s.backOffOffsetTime = 10;
        s.backOffRandomTimePeriod = 30;
        auto description = securitydesc::model(s, domain, 7);
        CHECK(description != nullptr, "a configuration with all the options is announced");
        CJson json(description->toJSON(false));
        CHECK(json.getObjectItemCaseSensitive("mBSSFAddresses").arraySize() == 2, "both key management servers are listed, in order");
        CHECK(json.getObjectItemCaseSensitive("uICCKeyManagement").isBool() && bool(json.getObjectItemCaseSensitive("uICCKeyManagement")),
              "UICC key management is announced as required");
        CHECK(json.getObjectItemCaseSensitive("2GGBAallowed").isBool() && bool(json.getObjectItemCaseSensitive("2GGBAallowed")), "2G GBA is announced as permitted");
        CJson back_off(json.getObjectItemCaseSensitive("backOffParameters"));
        CHECK(back_off.isObject() && int(back_off.getObjectItemCaseSensitive("offsetTime")) == 10 && int(back_off.getObjectItemCaseSensitive("randomTimePeriod")) == 30,
              "the back-off parameters give the offset and the random time period");
    }
    {
        securitydesc::Settings s = basic();
        s.backOffRandomTimePeriod = 20;
        CJson json(securitydesc::model(s, domain, 7)->toJSON(false));
        CJson back_off(json.getObjectItemCaseSensitive("backOffParameters"));
        CHECK(back_off.isObject() && back_off.getObjectItemCaseSensitive("offsetTime").isNull() && int(back_off.getObjectItemCaseSensitive("randomTimePeriod")) == 20,
              "one back-off parameter alone is announced alone (at least one is present)");
    }
    CHECK(securitydesc::model(securitydesc::Settings{}, domain, 7) == nullptr, "no Security Description without a key management server");
    CHECK(securitydesc::model(basic(), domain, 0) == nullptr, "no Security Description for a Key Group of zero, which is reserved");

    /* The description of a Distribution Session. */
    {
        auto method = std::make_shared<reftools::mbsf::DistributionMethod>();
        *method = reftools::mbsf::DistributionMethod::VAL_PACKET;

        DistributionSessionDesc plain(method, "session1.sdp");
        CHECK(plain.json(false).getObjectItemCaseSensitive("securityDescription").isNull(), "a Distribution Session that is not protected is announced without one");

        DistributionSessionDesc protected_session(method, "session2.sdp");
        protected_session.distributionSessionDescription()->setSecurityDescription(securitydesc::model(basic(), domain, 0x0102));
        CJson json(protected_session.json(false));
        CJson security(json.getObjectItemCaseSensitive("securityDescription"));
        CHECK(security.isObject(), "a protected Distribution Session is announced with its securityDescription");
        CHECK(string_of(security.getObjectItemCaseSensitive("mBSServiceKeyInfo"), "mBSId") == "AQIAAA==", "which holds its MSK identifier");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
