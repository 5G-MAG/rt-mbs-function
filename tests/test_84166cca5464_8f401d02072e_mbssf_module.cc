/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBSSF module inside the MBSF, its configuration and its announcement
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

/* Cases 84166cca5464, 038c663edb59, 58b08a7d4262, 8f401d02072e, 6ab7ab06af8e and f8fd62ef4131: the MBSF has the MBSSF protect a Distribution Session, advertises it with the SecurityDescription
 * that the MBSSF's key management gives, the key management server of MBS-10 names itself MBSSF, and it gets the keys of the UEs from the BSF (GBA) and the AAnF (AKMA)
 * that the configuration names.
 *
 * TS 23.247 V19.3.0 clause 6.13: “Security function may be used to protect MBS related signalling/data.”
 *
 * TS 26.502 V19.6.0 clause 4.5.2: “The MBSF is responsible for obtaining the Service protection description (if any) from the MBSSF in order to advertise this to the MBS Client in the MBS User Service Description.”
 *
 * TS 26.502 V19.6.0 clause 4.5.2: “When the flag is set, the MBSSF chooses between the control plane or user plane security procedure and populates a Service protection description accordingly.”
 *
 * TS 33.501 V19.7.0 clause W.4.2: “If the support for user-plane procedure is indicated then the description should include also an indication of whether GBA or/and AKMA is supported.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.6: “The MBSSF shall identify itself to the MBSF Client at reference point MBS 10 using a Server response header field that complies with the general provisions specified in clause 8.2.3.3.1.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.6: “The product identifier token shall be set to the value MBSSF.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.1: “The server type and host name shall be separated by a single hyphen ('-') character.”
 *
 * TS 33.246 V19.0.0 clause 6.1: “The BM-SC will act as a NAF (Network Application Function) according to TS 33.220 [6].”
 *
 * TS 33.535 V19.0.0 clause B.1.2.2: “At step 3, if the AF selects AKMA for deriving the key, then the AF shall include the "3GPP-bootstrapping-akma" within the WWW-Authenticate header field.”
 *
 * The flag that the Application Provider sets has no attribute in the Nmbsf_MBSUserDataIngestSession OpenAPI (TS 29.580 V19.6.0), so the operator says in the configuration (the
 * mbssf root key, this implementation's own) whether the Distribution Sessions are protected. The tree of the root key is read from YAML as the daemon reads it, here with libyaml. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <curl/curl.h>
#include <yaml.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "DistributionSessionDesc.hh"
#include "standin_json_server.hh"
#include "MbssfService.hh"
#include "MbssfSettings.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSYamlIter.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistributionMethod.h"

using fiveg_mag_reftools::CJson;
namespace mbssfconfig = com::fiveg_mag::ref_tools::mbsf::mbssfconfig;
namespace securitydesc = com::fiveg_mag::ref_tools::mbsf::securitydesc;
using com::fiveg_mag::ref_tools::mbsf::DistributionSessionDesc;
using com::fiveg_mag::ref_tools::mbsf::MbssfService;
using com::fiveg_mag::ref_tools::mbsf::Open5GSYamlDocument;
using com::fiveg_mag::ref_tools::mbsf::Open5GSYamlIter;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/** The tree under the mbssf key of a YAML text. */
static std::optional<mbssfconfig::Node> load(const std::string &yaml_text)
{
    yaml_parser_t parser;
    yaml_document_t document;
    yaml_parser_initialize(&parser);
    yaml_parser_set_input_string(&parser, reinterpret_cast<const unsigned char *>(yaml_text.data()), yaml_text.size());
    if (!yaml_parser_load(&parser, &document)) {
        yaml_parser_delete(&parser);
        return std::nullopt;
    }
    std::optional<mbssfconfig::Node> result;
    {
        Open5GSYamlDocument doc(&document);
        Open5GSYamlIter root(doc);
        while (root.next()) {
            if (std::string(root.key()) == "mbssf") result = mbssfconfig::readNode(root);
        }
    }
    yaml_document_delete(&document);
    yaml_parser_delete(&parser);
    return result;
}

static const char *kMinimal =
    "mbssf:\n"
    "  keyDomain:\n"
    "    mcc: \"001\"\n"
    "    mnc: \"01\"\n"
    "  keyManagement:\n"
    "    addresses:\n"
    "      - http://mbssf.example.org:8080\n";

static std::optional<std::string> problemOf(const std::string &yaml_text)
{
    const auto node = load(yaml_text);
    if (!node) return std::string("not YAML");
    mbssfconfig::Settings settings;
    return mbssfconfig::parse(*node, settings);
}

static reftools::mbsf::MBSUserService::ExtServiceIdsType ids_of(std::initializer_list<const char *> ids)
{
    reftools::mbsf::MBSUserService::ExtServiceIdsType list;
    for (const char *id : ids) list.push_back(std::string(id));
    return list;
}

static std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

int main(int, char *[])
{
    /* The configuration. */
    {
        const auto node = load(kMinimal);
        CHECK(node.has_value() && node->kind == mbssfconfig::Node::Kind::Map, "the mbssf key is read from YAML into a tree");
        mbssfconfig::Settings s;
        const auto problem = node ? mbssfconfig::parse(*node, s) : std::optional<std::string>("none");
        CHECK(!problem, "the least that works: the Key Domain and one key management address");
        CHECK(s.protectAll, "every Distribution Session is protected by default");
        CHECK(s.runtime.mbssf.nafFqdn == "mbssf.example.org", "the FQDN of the NAF is the host of the first address");
        CHECK(s.runtime.keyDomain && s.runtime.keyDomain->bytes() == std::vector<uint8_t>({0x00, 0xf1, 0x10}), "the Key Domain is the PLMN of mcc and mnc");
        CHECK(s.runtime.mikeyBindPort == 2269 && s.runtime.mikey.uePort == 2269, "MIKEY is on UDP port 2269");
        CHECK(s.description.mbssfAddresses.size() == 1 && !s.description.uiccKeyManagement && !s.description.gba2gAllowed && !s.description.backOffOffsetTime,
              "the announcement has the address and no option");
    }
    {
        const auto node = load(std::string(kMinimal) +
                               "  protection: none\n"
                               "  nafFqdn: naf.example.org\n"
                               "  server:\n"
                               "    address: 127.0.0.1\n"
                               "    port: 8443\n"
                               "    tls:\n"
                               "      privateKey: /etc/mbssf/key.pem\n"
                               "      certificate: /etc/mbssf/cert.pem\n"
                               "  mikey:\n"
                               "    bindAddress: 127.0.0.1\n"
                               "    bindPort: 2270\n"
                               "    uePort: 2271\n"
                               "    retransmitInterval: 3\n"
                               "    maxAttempts: 6\n"
                               "    requestAck: false\n"
                               "  keys:\n"
                               "    mskLifetime: 86400\n"
                               "    mtkLifetime: 600\n"
                               "    firstMtkId: 5\n"
                               "    mtkIdIncrement: 2\n"
                               "  users:\n"
                               "    allowAll: false\n"
                               "    list:\n"
                               "      - user: impi-1@ims.example.org\n"
                               "        services: [urn:s:1, urn:s:2]\n");
        mbssfconfig::Settings s;
        const auto problem = node ? mbssfconfig::parse(*node, s) : std::optional<std::string>("none");
        CHECK(!problem, "all the keys together");
        if (!problem) {
            CHECK(!s.protectAll && s.runtime.mbssf.nafFqdn == "naf.example.org", "protection none, and an FQDN that is given");
            CHECK(s.runtime.http.address == "127.0.0.1" && s.runtime.http.port == 8443 && s.tlsPrivateKeyFile == "/etc/mbssf/key.pem" && s.tlsCertificateFile == "/etc/mbssf/cert.pem",
                  "the server and its TLS files");
            CHECK(s.runtime.mikeyBindPort == 2270 && s.runtime.mikey.uePort == 2271 && s.runtime.mikey.retransmitInterval.count() == 3 && s.runtime.mikey.maxAttempts == 6 &&
                  !s.runtime.mikey.requestAck && s.runtime.mikeyBindAddress == "127.0.0.1", "the MIKEY delivery");
            CHECK(s.runtime.keyPolicy.mskLifetime && s.runtime.keyPolicy.mskLifetime->count() == 86400 && s.runtime.keyPolicy.mtkLifetime && s.runtime.keyPolicy.mtkLifetime->count() == 600 &&
                  s.runtime.keyPolicy.firstMtkId == 5 && s.runtime.keyPolicy.mtkIdIncrement == 2, "the key lifetimes and MTK identifiers");
            CHECK(!s.runtime.allowAllUsers && s.runtime.allowedUsers.size() == 2 && s.runtime.allowedUsers[1].second == "urn:s:2", "the users and their services");
        }
        const auto options = load(std::string(kMinimal) + "    uiccKeyManagement: true\n    gba2gAllowed: true\n    backOff:\n      offsetTime: 10\n      randomTimePeriod: 30\n");
        mbssfconfig::Settings o;
        const auto op = options ? mbssfconfig::parse(*options, o) : std::optional<std::string>("none");
        CHECK(!op && o.description.uiccKeyManagement && o.description.gba2gAllowed && o.description.backOffOffsetTime == 10 && o.description.backOffRandomTimePeriod == 30,
              "the options of the announcement");
    }
    CHECK(problemOf("mbssf:\n  keyManagement:\n    addresses: [http://a.example.org]\n").has_value(), "the Key Domain is needed");
    CHECK(problemOf("mbssf:\n  keyDomain: {mcc: \"001\", mnc: \"01\"}\n").has_value(), "the key management addresses are needed");
    CHECK(problemOf("mbssf:\n  keyDomain: {mcc: \"1\", mnc: \"01\"}\n  keyManagement: {addresses: [http://a.example.org]}\n").has_value(), "an MCC of three digits");
    CHECK(problemOf("mbssf:\n  keyDomain: {mcc: \"001\", mnc: \"01\"}\n  keyManagement: {addresses: [a.example.org]}\n").has_value(), "an address is an absolute URL");
    CHECK(problemOf(std::string(kMinimal) + "  protection: some\n").has_value(), "protection is all or none");
    CHECK(problemOf(std::string(kMinimal) + "  colour: red\n").has_value(), "an unknown key is refused, not ignored");
    CHECK(problemOf(std::string(kMinimal) + "  server:\n    port: 70000\n").has_value(), "a port above 65535");
    CHECK(problemOf(std::string(kMinimal) + "  server:\n    tls:\n      privateKey: /k.pem\n").has_value(), "a TLS key without a certificate");
    CHECK(problemOf(std::string(kMinimal) + "  keys:\n    firstMtkId: 0\n").has_value(), "the first MTK ID is greater than zero");
    CHECK(problemOf(std::string(kMinimal) + "    backOff:\n      offsetTime: -1\n").has_value(), "a negative back-off time");
    CHECK(problemOf(std::string(kMinimal) + "    backOff: {}\n").has_value(), "a back-off with no parameter");

    /* The module: configured, started, protecting. */
    auto &service = MbssfService::self();
    CHECK(!service.configured() && !service.running(), "the module is not configured before the file is read");
    CHECK(service.securityDescription("ing-1", ids_of({"urn:s:1"}), true) == nullptr, "no SecurityDescription before it runs");
    {
        const auto node = load(std::string(kMinimal) +
                               "  server:\n    address: 127.0.0.1\n    port: 0\n"
                               "  mikey:\n    bindAddress: 127.0.0.1\n    bindPort: 0\n"
                               "  users:\n    allowAll: true\n");
        CHECK(node.has_value(), "the configuration of the module is read");
        if (node) service.configure(*node);
        CHECK(service.configured(), "the module is configured");
        service.start();
        CHECK(service.running() && service.runtime() && service.runtime()->httpPort() != 0, "the module starts, and its server listens");
    }
    if (service.running()) {
        auto ids = ids_of({"urn:s:1", "urn:s:2"});
        ids.push_back(std::nullopt);
        const auto description = service.securityDescription("ing-1", ids, true);
        CHECK(description != nullptr, "f8fd62ef4131 a Distribution Session is protected and given its SecurityDescription");
        if (description) {
            CJson json(description->toJSON(false));
            CHECK(json.getObjectItemCaseSensitive("mBSSFAddresses").arraySize() == 1, "which names the key management server");
            CJson info(json.getObjectItemCaseSensitive("mBSServiceKeyInfo"));
            const auto protection = service.runtime()->protection("ing-1");
            CHECK(protection && info.isObject() && std::string(info.getObjectItemCaseSensitive("mBSId")) ==
                                                       com::fiveg_mag::ref_tools::mbssf::crypto::base64Encode(com::fiveg_mag::ref_tools::mbssf::MskId{protection->keyGroup, 0}.bytes()),
                  "and the MSK of the keys that the key management server made");
            const auto again = service.securityDescription("ing-1", ids, false);
            CHECK(again != nullptr && std::string(CJson(again->toJSON(false)).getObjectItemCaseSensitive("mBSServiceKeyInfo").getObjectItemCaseSensitive("mBSId")) ==
                                          std::string(info.getObjectItemCaseSensitive("mBSId")),
                  "another Distribution Session of the same Ingest Session is announced with the same MSK");
        }
        {
            auto method = std::make_shared<reftools::mbsf::DistributionMethod>();
            *method = reftools::mbsf::DistributionMethod::VAL_PACKET;
            DistributionSessionDesc desc(method, "ds.sdp");
            service.announce("ing-1", ids, &desc);
            CHECK(CJson(desc.json(false)).getObjectItemCaseSensitive("securityDescription").isObject(), "announce() puts the SecurityDescription into the description of the Distribution Session");
            service.announce("ing-1", ids, nullptr);
        }
        const auto distinct = service.securityDescription("ing-2", ids_of({"urn:s:9"}), false);
        CHECK(distinct != nullptr && service.runtime()->isProtected("ing-2"), "an Ingest Session of another user service is protected on its own");

        /* The Server header of the key management server (a GET is answered 405 without credentials). */
        std::string headers, body;
        CURL *curl = curl_easy_init();
        const std::string url = "http://127.0.0.1:" + std::to_string(service.runtime()->httpPort()) + "/keymanagement?requesttype=register";
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, appendTo);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        const bool got = curl_easy_perform(curl) == CURLE_OK;
        curl_easy_cleanup(curl);
        const auto pos = headers.find("Server: MBSSF-");
        CHECK(got && pos != std::string::npos, "the Server header names the type MBSSF and a host name after a single hyphen");
        const auto end = pos == std::string::npos ? std::string::npos : headers.find("\r\n", pos);
        const std::string line = pos == std::string::npos ? std::string() : headers.substr(pos, end - pos);
        CHECK(line.find("/19 ") != std::string::npos, "with the release number as the version");

        service.release("ing-1");
        CHECK(!service.runtime()->isProtected("ing-1") && service.runtime()->isProtected("ing-2"), "the keys of an Ingest Session go when it is released, the others stay");
        service.stop();
        CHECK(!service.running(), "the module stops");
    }

    /* A configuration that protects none announces nothing. */
    {
        const auto node = load(std::string(kMinimal) + "  protection: none\n  server:\n    address: 127.0.0.1\n    port: 0\n  mikey:\n    bindAddress: 127.0.0.1\n    bindPort: 0\n");
        if (node) service.configure(*node);
        service.start();
        CHECK(service.running() && service.securityDescription("ing-3", ids_of({"urn:s:3"}), true) == nullptr, "with protection none no SecurityDescription is made");
        auto method = std::make_shared<reftools::mbsf::DistributionMethod>();
        *method = reftools::mbsf::DistributionMethod::VAL_OBJECT;
        DistributionSessionDesc desc(method, "ds.sdp");
        service.announce("ing-3", ids_of({"urn:s:3"}), &desc);
        CHECK(CJson(desc.json(false)).getObjectItemCaseSensitive("securityDescription").isNull(), "and the description of a Distribution Session has none");
        service.stop();
    }

    /* The keys of the UEs from the BSF that the configuration names (the MBSSF is the NAF). */
    {
        const std::string gba_yaml = std::string(kMinimal) + "  gba:\n    bsfUrl: http://bsf.example.org:7777/\n    uaSecurityProtocolId: \"0100000003\"\n    maxCacheAge: 60\n    timeout: 3\n"
                                                           "    http2PriorKnowledge: true\n    caFile: /etc/ca.pem\n";
        const auto node = load(gba_yaml);
        mbssfconfig::Settings s;
        const auto problem = node ? mbssfconfig::parse(*node, s) : std::optional<std::string>("none");
        CHECK(!problem && s.gba.enabled && s.gba.bsfUrl == "http://bsf.example.org:7777" && s.gba.uaSecurityProtocolId == "0100000003" && s.gba.maxCacheAge == 60 && s.gba.timeout == 3 &&
                  s.gba.http2PriorKnowledge && s.gba.caFile == "/etc/ca.pem",
              "the gba key: the BSF, the Ua security protocol identifier, the cache age and the timeout");
        mbssfconfig::Settings d;
        const auto plain = load(std::string(kMinimal) + "  gba:\n    bsfUrl: https://bsf.example.org\n");
        CHECK(plain && !mbssfconfig::parse(*plain, d) && d.gba.uaSecurityProtocolId == "0100000001" && d.gba.maxCacheAge == 30 && d.gba.timeout == 5 && !d.gba.http2PriorKnowledge,
              "the defaults: the Ua security protocol of TS 33.246, thirty seconds of cache and five of timeout");
        mbssfconfig::Settings none;
        CHECK(node && !mbssfconfig::parse(*load(kMinimal), none) && !none.gba.enabled, "without the gba key GBA is not offered");
    }
    {
        const auto node = load(std::string(kMinimal) + "  akma:\n    aanfUrl: https://aanf.example.org:7777/\n    uaSecurityProtocolId: \"0100000003\"\n    maxCacheAge: 10\n    timeout: 2\n"
                                                      "    http2PriorKnowledge: true\n    caFile: /etc/ca.pem\n");
        mbssfconfig::Settings s;
        const auto problem = node ? mbssfconfig::parse(*node, s) : std::optional<std::string>("none");
        CHECK(!problem && s.akma.enabled && s.akma.aanfUrl == "https://aanf.example.org:7777" && s.akma.uaSecurityProtocolId == "0100000003" && s.akma.maxCacheAge == 10 && s.akma.timeout == 2 &&
                  s.akma.http2PriorKnowledge && s.akma.caFile == "/etc/ca.pem" && !s.gba.enabled,
              "the akma key: the AAnF, the Ua security protocol identifier, the cache age and the timeout");
        mbssfconfig::Settings d;
        const auto plain = load(std::string(kMinimal) + "  akma:\n    aanfUrl: http://aanf.example.org\n");
        CHECK(plain && !mbssfconfig::parse(*plain, d) && d.akma.uaSecurityProtocolId == "0100000001" && d.akma.maxCacheAge == 30 && d.akma.timeout == 5, "the defaults of the akma key");
    }
    /* The indication of the authentication methods that the description of the service protection is to include (see the top of this file): the methods that are offered. The
       SecurityDescription has no property for it, so it is held as a parameter and logged, and not announced. */
    {
        mbssfconfig::Settings gba_only, akma_only, both, neither;
        CHECK(!mbssfconfig::parse(*load(std::string(kMinimal) + "  gba:\n    bsfUrl: https://bsf.example.org\n"), gba_only) && gba_only.description.authentication.gba && !gba_only.description.authentication.akma &&
                  securitydesc::authenticationIndication(gba_only.description) == "GBA", "with the gba key the indication is GBA");
        CHECK(!mbssfconfig::parse(*load(std::string(kMinimal) + "  akma:\n    aanfUrl: https://aanf.example.org\n"), akma_only) && !akma_only.description.authentication.gba && akma_only.description.authentication.akma &&
                  securitydesc::authenticationIndication(akma_only.description) == "AKMA", "with the akma key it is AKMA");
        CHECK(!mbssfconfig::parse(*load(std::string(kMinimal) + "  gba:\n    bsfUrl: https://bsf.example.org\n  akma:\n    aanfUrl: https://aanf.example.org\n"), both) &&
                  securitydesc::authenticationIndication(both.description) == "GBA and AKMA", "with both it is GBA and AKMA");
        CHECK(!mbssfconfig::parse(*load(kMinimal), neither) && securitydesc::authenticationIndication(neither.description).empty(), "with neither there is none");
    }
    /* The UDM that authorizes a UE where the local configuration has no rule for the user. */
    {
        mbssfconfig::Settings s, none;
        const auto node = load(std::string(kMinimal) + "  udm:\n    url: https://udm.example.org:7777/\n    timeout: 2\n    http2PriorKnowledge: true\n    caFile: /etc/ca.pem\n");
        CHECK(node && !mbssfconfig::parse(*node, s) && s.udm.enabled && s.udm.udmUrl == "https://udm.example.org:7777" && s.udm.timeout == 2 && s.udm.http2PriorKnowledge && s.udm.caFile == "/etc/ca.pem",
              "the udm key: the apiRoot of the UDM, the timeout, HTTP/2 without an upgrade and the certificates");
        CHECK(!mbssfconfig::parse(*load(kMinimal), none) && !none.udm.enabled, "without the udm key the local configuration decides alone");
    }
    CHECK(problemOf(std::string(kMinimal) + "  udm: {}\n").has_value(), "the udm key needs the URL of the UDM");
    CHECK(problemOf(std::string(kMinimal) + "  udm:\n    url: udm.example.org\n").has_value(), "the address of the UDM is an http or https URL");
    CHECK(problemOf(std::string(kMinimal) + "  udm:\n    url: http://udm.example.org\n    timeout: 0\n").has_value(), "a UDM timeout of zero");
    CHECK(problemOf(std::string(kMinimal) + "  akma: {}\n").has_value(), "the akma key needs the AAnF");
    CHECK(problemOf(std::string(kMinimal) + "  akma:\n    aanfUrl: aanf.example.org\n").has_value(), "the address of the AAnF is an http or https URL");
    CHECK(problemOf(std::string(kMinimal) + "  akma:\n    aanfUrl: http://aanf.example.org\n    uaSecurityProtocolId: \"0100\"\n").has_value(), "the Ua security protocol identifier of AKMA is ten characters");
    CHECK(problemOf(std::string(kMinimal) + "  akma:\n    aanfUrl: http://aanf.example.org\n    timeout: 0\n").has_value(), "an AAnF timeout of zero");
    CHECK(problemOf(std::string(kMinimal) + "  gba: {}\n").has_value(), "the gba key needs the BSF");
    CHECK(problemOf(std::string(kMinimal) + "  gba:\n    bsfUrl: bsf.example.org\n").has_value(), "the address of the BSF is an http or https URL");
    CHECK(problemOf(std::string(kMinimal) + "  gba:\n    bsfUrl: http://bsf.example.org\n    uaSecurityProtocolId: \"0100\"\n").has_value(), "the Ua security protocol identifier is ten characters");
    CHECK(problemOf(std::string(kMinimal) + "  gba:\n    bsfUrl: http://bsf.example.org\n    uaSecurityProtocolId: \"01000000zz\"\n").has_value(), "and hexadecimal");
    CHECK(problemOf(std::string(kMinimal) + "  gba:\n    bsfUrl: http://bsf.example.org\n    timeout: 0\n").has_value(), "a timeout of zero");
    {
        StandInJsonServer bsf;
        CHECK(bsf.start(), "a stand-in BSF listens");
        /* Ks_NAF and the MRK that tests/data/gba_known_answers.py makes from it. */
        const std::string key = "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
        const std::string mrk = "96404969f502440305f7da54c58d513452e111d8fdac531eaf4403ac780db495";
        bsf.answer(200, "{\"meKeyMaterial\":\"" + key + "\",\"gbaType\":\"3G_GBA\",\"impi\":\"impi-1@ims.example.org\"}");
        const auto node = load(std::string(kMinimal) +
                               "  server:\n    address: 127.0.0.1\n    port: 0\n"
                               "  mikey:\n    bindAddress: 127.0.0.1\n    bindPort: 0\n"
                               "  gba:\n    bsfUrl: " + bsf.url() + "\n"
                               "  users:\n    allowAll: true\n");
        if (node) service.configure(*node);
        service.start();
        CHECK(service.running(), "the module starts with the BSF configured");
        if (service.running()) {
            CHECK(service.securityDescription("ing-4", ids_of({"urn:s:4"}), true) != nullptr, "f8fd62ef4131 a Distribution Session is protected");
            const std::string url = "http://127.0.0.1:" + std::to_string(service.runtime()->httpPort()) + "/keymanagement?requesttype=register";
            const std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>urn:s:4</serviceID></mbmsSecurityRegister>";
            auto registerAs = [&](const std::string &user, const std::string &password, std::string &body) {
                CURL *curl = curl_easy_init();
                curl_slist *list = curl_slist_append(nullptr, "Content-Type: application/mbms-register+xml");
                list = curl_slist_append(list, "Expect:");
                curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
                curl_easy_setopt(curl, CURLOPT_POST, 1L);
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, xml.c_str());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(xml.size()));
                curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
                curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
                curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
                curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
                curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
                curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
                curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
                curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
                long status = 0;
                if (curl_easy_perform(curl) == CURLE_OK) curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
                curl_slist_free_all(list);
                curl_easy_cleanup(curl);
                return status;
            };
            auto base64 = [](const std::string &hex) {
                std::vector<std::uint8_t> bytes;
                for (std::size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
                return com::fiveg_mag::ref_tools::mbssf::crypto::base64Encode(bytes);
            };
            std::string body;
            CHECK(registerAs("bt-0001@bsf.example.org", base64(key), body) == 401, "the NAF key itself is not the password");
            body.clear();
            CHECK(registerAs("bt-0001@bsf.example.org", base64(mrk), body) == 200 && body.find("200 OK") != std::string::npos, "the MRK that the module derives from the key of the BSF is: the UE is registered");
            const auto seen = bsf.seen();
            CHECK(!seen.empty() && seen[0].url == "/nbsp-gba/v1/bootstrapping-info-retrieval" && seen[0].body.find("\"nafFqdn\":\"mbssf.example.org\"") != std::string::npos,
                  "the BSF was asked with the FQDN of the NAF of the configuration");
            bsf.answer(404, "{}");
            body.clear();
            CHECK(registerAs("bt-0002@bsf.example.org", base64(mrk), body) == 401, "a B-TID that the BSF does not know: 401");
            service.stop();
        }
    }

    /* AKMA next to GBA: the AAnF that the configuration names, for a UE that says that it supports AKMA. */
    {
        StandInJsonServer bsf, aanf;
        CHECK(bsf.start() && aanf.start(), "a stand-in BSF and a stand-in AAnF listen");
        /* KAF and the MRK that tests/data/akma_known_answers.py makes from it. */
        const std::string kaf = "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f";
        const std::string mrk = "7c3b5373aa0af6f11311a35052c58b641668e3f7429fac322e0f627bbb55c94b";
        aanf.answer(200, "{\"kaf\":\"" + kaf + "\",\"expiry\":\"2099-01-01T00:00:00Z\",\"gpsi\":\"gpsi-1\"}");
        bsf.answer(404, "{}");
        const auto node = load(std::string(kMinimal) +
                               "  server:\n    address: 127.0.0.1\n    port: 0\n"
                               "  mikey:\n    bindAddress: 127.0.0.1\n    bindPort: 0\n"
                               "  gba:\n    bsfUrl: " + bsf.url() + "\n"
                               "  akma:\n    aanfUrl: " + aanf.url() + "\n"
                               "  users:\n    allowAll: true\n");
        if (node) service.configure(*node);
        service.start();
        CHECK(service.running(), "the module starts with the BSF and the AAnF configured");
        if (service.running()) {
            CHECK(service.securityDescription("ing-5", ids_of({"urn:s:5"}), true) != nullptr, "a Distribution Session is protected");
            const std::string url = "http://127.0.0.1:" + std::to_string(service.runtime()->httpPort()) + "/keymanagement?requesttype=register";
            const std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>urn:s:5</serviceID></mbmsSecurityRegister>";
            auto post = [&](const std::string &user, const std::string &password, const std::string &user_agent, std::string &headers, std::string &body) {
                CURL *curl = curl_easy_init();
                curl_slist *list = curl_slist_append(nullptr, "Content-Type: application/mbms-register+xml");
                list = curl_slist_append(list, "Expect:");
                curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
                curl_easy_setopt(curl, CURLOPT_POST, 1L);
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, xml.c_str());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(xml.size()));
                curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
                curl_easy_setopt(curl, CURLOPT_USERAGENT, user_agent.c_str());
                if (!user.empty()) {
                    curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
                    curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
                    curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
                }
                curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
                curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
                curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, appendTo);
                curl_easy_setopt(curl, CURLOPT_HEADERDATA, &headers);
                curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
                curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
                long status = 0;
                if (curl_easy_perform(curl) == CURLE_OK) curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
                curl_slist_free_all(list);
                curl_easy_cleanup(curl);
                return status;
            };
            auto base64 = [](const std::string &hex) {
                std::vector<std::uint8_t> bytes;
                for (std::size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
                return com::fiveg_mag::ref_tools::mbssf::crypto::base64Encode(bytes);
            };
            std::string headers, body;
            CHECK(post("", "", "ue/1.0 3gpp-akma/1.0", headers, body) == 401 && headers.find("realm=\"3GPP-bootstrapping-akma@mbssf.example.org\"") != std::string::npos,
                  "a UE that supports AKMA is challenged in the realm of AKMA");
            headers.clear();
            CHECK(post("", "", "ue/1.0", headers, body) == 401 && headers.find("realm=\"3GPP-bootstrapping@mbssf.example.org\"") != std::string::npos, "any other UE in the realm of GBA");
            headers.clear();
            body.clear();
            const std::string akid = "rid012.atid019345346@5gc.mnc012.mcc345.3gppnetwork.org";
            CHECK(post(akid, base64(mrk), "ue/1.0 3gpp-akma/1.0", headers, body) == 200 && body.find("200 OK") != std::string::npos, "the MRK that the module derives from KAF is the password: the UE is registered");
            const auto seen = aanf.seen();
            CHECK(!seen.empty() && seen[0].url == "/naanf-akma/v1/retrieve-applicationkey" && seen[0].body.find("\"afId\":\"mbssf.example.org.0100000001\"") != std::string::npos &&
                      seen[0].body.find(akid) != std::string::npos,
                  "the AAnF was asked with the AfId of the configuration and the A-KID");
            CHECK(bsf.seen().empty(), "and the BSF was not");
            service.stop();
        }
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
