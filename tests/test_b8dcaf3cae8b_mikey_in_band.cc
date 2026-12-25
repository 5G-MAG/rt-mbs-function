/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MIKEY message of the MTK of a download session, sent in-band
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Case b8dcaf3cae8b (and 6f87dc23df51, 67b7f660e156, cc36ab23664c, adec7cc5f1e2 on its side), the MBSF half of the delivery of the MTK of a download session.
 *
 * TS 33.246 V19.0.0 clause 6.3.3.2.1: “In the download case the MIKEY message carrying the MTK shall be delivered over the same FLUTE stream as the object to be downloaded to the UE (see TS 26.346 [13]).”
 *
 * TS 33.246 V19.0.0 clause 6.3.3.2.1: “The mime-type of the object carrying the MIKEY message shall be the IANA-registered type for MIKEY.”
 *
 * The MBS Security Function module of the MBSF makes the MSK and the MTK of a user service and builds the MIKEY message of the current MTK (the MTK protected by the MSK), which the
 * MBSTF, the sender of the FLUTE session, was never given. The MBSF now gives it the message through the in-band carrier of the MBSTF (a POST to the in-band-metadata of the
 * Distribution Session, as for the Session Description and the ADPD): the media type is application/mikey, the Content-Location is the URL of the object in the FLUTE session (its own
 * object, as the clause says), and the body is the message, which is binary. It is sent when the replica of a download session starts sending and each time the MTK or the MSK changes.
 * The specifications do not define the interface between the MBSF and the MBSTF for it (TS 23.247 clause 6.13 leaves it to TS 33.501 and TS 26.502): this is the contract of the MBSTF
 * of the 5G-MAG Reference Tools, and it is an assumption of the MBSF.
 *
 * What is run here: the rules (InBandMetadataRules.hh) and the request as it is built, with a body that has zero octets in it, which a string would cut short, and the
 * stand-in for the MBSTF. Covered by the compile and by the regression of the suite only: the sending at the report of an ACTIVE replica and at the refresh of the keys
 * (UserDataIngSession.cc), as no test runs them with a live MBSTF. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>

#include "InBandMetadataRules.hh"
#include "Nmb2Build.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace ib = com::fiveg_mag::ref_tools::mbsf::inbandmetadata;

#include "App.hh"
MBSF_NAMESPACE_START
const App &App::self() { std::fprintf(stderr, "App::self() reached\n"); std::abort(); }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { std::abort(); }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::abort(); }
MBSF_NAMESPACE_STOP

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    CHECK(std::string(ib::mikeyMediaType()) == "application/mikey", "the media type is the IANA-registered one for MIKEY");
    CHECK(ib::mikeyLocation("ds1") == "ds1.mikey", "the message is an object of its own in the FLUTE session, named after the Distribution Session");

    const std::array<std::uint8_t, 4> msk_id{0x00, 0x01, 0x00, 0x02};
    const std::array<std::uint8_t, 2> mtk_id{0x00, 0x05};
    const std::string identity = ib::keyIdentity(msk_id, mtk_id);
    CHECK(identity == "00010002-0005", "the keys of a message are named by the MSK ID and the MTK ID");
    CHECK(ib::keyIdentity(msk_id, std::nullopt) == "00010002-", "and by the MSK ID alone where there is no MTK");
    CHECK(ib::keyIdentity(msk_id, std::array<std::uint8_t, 2>{0x00, 0x06}) != identity, "another MTK is another name");

    CHECK(ib::mikeyToSend(true, true, "", identity), "the first message goes when the replica is ACTIVE");
    CHECK(!ib::mikeyToSend(true, true, identity, identity), "the message of the keys that were sent is not sent again");
    CHECK(ib::mikeyToSend(true, true, identity, ib::keyIdentity(msk_id, std::array<std::uint8_t, 2>{0x00, 0x06})), "the message of a new MTK is sent");
    CHECK(!ib::mikeyToSend(true, false, "", identity), "not before the replica is ACTIVE, as the MBSTF refuses it then");
    CHECK(!ib::mikeyToSend(false, true, "", identity), "not for a Distribution Session that is not one of download (the streaming one has the message over UDP)");
    CHECK(!ib::mikeyToSend(true, true, "", ""), "and not without keys");

    /* The request, with a binary body */
    const std::string message("\x01\x02\x00\x03\x00\x00\xFF\xFE end", 11);
    mbsf::Nmb2Build::AsideArgs args;
    args.distSessionId = "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11";
    args.contentType = ib::mikeyMediaType();
    args.contentLocation = ib::mikeyLocation("ds1");
    args.content = message;
    ogs_sbi_request_t *request = mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &args);
    CHECK(request != nullptr, "the request of the in-band metadata is built for the MIKEY message");
    if (request) {
        const char *type = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Type"));
        const char *location = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Location"));
        CHECK(type && std::strcmp(type, "application/mikey") == 0, "with the media type of MIKEY as the Content-Type");
        CHECK(location && std::strcmp(location, "ds1.mikey") == 0, "and the URL of the object in the FLUTE session as the Content-Location");
        CHECK(request->http.content_length == message.size() && request->http.content && std::memcmp(request->http.content, message.data(), message.size()) == 0,
              "the body is the message to its last octet, with the zero octets in it");
        const bool complete = type && *type && location && *location && request->http.content && request->http.content_length > 0;
        CHECK(complete && ib::readAnswer(204).accepted, "the stand-in for the MBSTF takes a complete request (204)");
        ogs_sbi_request_free(request);
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
