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

/* Cases 84166cca5464, 038c663edb59, 58b08a7d4262 and 8f401d02072e: the MBSF has the MBSSF protect a Distribution Session, advertises it with the SecurityDescription
 * that the MBSSF's key management gives, and the key management server of MBS-10 names itself MBSSF.
 *
 * TS 26.502 V19.6.0 clause 4.5.2: “The MBSF is responsible for obtaining the Service protection description (if any) from the MBSSF in order to advertise this to the MBS Client in the MBS User Service Description.”
 *
 * TS 26.502 V19.6.0 clause 4.5.2: “When the flag is set, the MBSSF chooses between the control plane or user plane security procedure and populates a Service protection description accordingly.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.6: “The MBSSF shall identify itself to the MBSF Client at reference point MBS 10 using a Server response header field that complies with the general provisions specified in clause 8.2.3.3.1.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.6: “The product identifier token shall be set to the value MBSSF.”
 *
 * TS 26.517 V19.3.0 clause 8.2.3.3.1: “The server type and host name shall be separated by a single hyphen ('-') character.”
 *
 * The flag that the Application Provider sets has no attribute in the Nmbsf_MBSUserDataIngestSession OpenAPI (TS 29.580 V19.6.0), so the operator says in the configuration (the
 * mbssf root key, this implementation's own) whether the Distribution Sessions are protected. The tree of the root key is read from YAML as the daemon reads it, here with libyaml. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <curl/curl.h>
#include <yaml.h>

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "DistributionSessionDesc.hh"
#include "MbssfService.hh"
#include "MbssfSettings.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSYamlIter.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistributionMethod.h"

using fiveg_mag_reftools::CJson;
namespace mbssfconfig = com::fiveg_mag::ref_tools::mbsf::mbssfconfig;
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
        CHECK(description != nullptr, "a Distribution Session is protected and given its SecurityDescription");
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

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
