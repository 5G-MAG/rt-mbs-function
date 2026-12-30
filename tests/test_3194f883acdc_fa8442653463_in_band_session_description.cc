/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the new version of the Session Description with an extended end time, sent in-band
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Cases 3194f883acdc and fa8442653463, the Session Description of a download session when its end time is extended (the MBSF half; the MBSTF is the FLUTE sender).
 *
 * TS 26.346 V19.3.0 clause 9.3.7.3: “If this conflicts with the session end time limit of the Session Description then a new version of the Session Description shall be sent with an updated (extended) session end time.”
 *
 * TS 26.346 V19.3.0 clause 9.3.7.3: “This shall be sent in-band of that download session.”
 *
 * The Session Description that the MBSF generates already is a new version when its end time changes: the Session Description library moves the version of its origin with every
 * change that is made to the object. What was missing was the delivery in-band: nothing was sent to the sender of the download session. Where the end time was extended and the
 * Distribution Session is a download session that is ACTIVE, the MBSF now gives the new version to the MBSTF, to send in the FLUTE session: a POST to the in-band-metadata of the
 * Distribution Session at the MBSTF, with the media type as the Content-Type, the URL that identifies the file in the session as the Content-Location, and the Session Description as
 * the body.
 *
 * The specifications are silent on this: TS 26.346 clause 9.3.7.3 names neither the producer of the new Session Description nor the interface to the sender, and TS 29.581 has no
 * attribute for it. The request is the operation of the MBSTF of the 5G-MAG Reference Tools (the contract is in InBandMetadataRules.hh).
 *
 * What is run here: the rules of InBandMetadataRules.hh; Nmb2Build::buildNmb2InBandMetadata(), the request that the MBSF sends; a stand-in for the MBSTF, in this process, which
 * answers a request as the MBSTF does (204 for a complete POST of in-band metadata, 400 for one that lacks the Content-Type, the Content-Location or the body, 405 for another
 * method, 404 for a Distribution Session it does not know), and the reading of its answers; and the Session Description library, which the version relies on. The stand-in is no HTTP
 * server and the exchange is not run over a connection. Covered by the compile and by the regression of the suite only: the generation of the Session Description in
 * UserServiceAnnBundle.cc, which calls these, and the event that takes the request to the loop of the daemon (UserDataIngSession::postInBandMetadata()), as no test runs them with a live MBSTF. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <format>
#include <string>
#include <thread>

#include <sys/socket.h>

#include "Nmb2Build.hh"
#include "AnnouncementBundleUrl.hh"
#include "InBandMetadataRules.hh"

#include <rtsdp/ConnectionInformation.hh>
#include <rtsdp/SDP.hh>
#include <rtsdp/Originator.hh>
#include <rtsdp/TimingInformation.hh>

namespace sd = com::fiveg_mag::ref_tools::mbsf::inbandmetadata;
namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace bundleurl = com::fiveg_mag::ref_tools::mbsf::bundleurl;
LIBRTSDP_NAMESPACE_USING(ConnectionInformation);
LIBRTSDP_NAMESPACE_USING(SDP);
LIBRTSDP_NAMESPACE_USING(Originator);
LIBRTSDP_NAMESPACE_USING(TimingInformation);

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

/* The path of a request that the client has not sent yet: the service, the version and the components of the resource. */
static std::string path_of(const ogs_sbi_request_t *request)
{
    std::string path;
    if (request->h.uri) return request->h.uri;
    path = std::string("/") + (request->h.service.name ? request->h.service.name : "") + "/" + (request->h.api.version ? request->h.api.version : "");
    for (int i = 0; i < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT && request->h.resource.component[i]; i++) path += std::string("/") + request->h.resource.component[i];
    return path;
}

/* The stand-in for the MBSTF: what it answers to a request at its in-band-metadata. */
static int fake_mbstf(const ogs_sbi_request_t *request, const std::string &known_session)
{
    const std::string path(path_of(request));
    const std::string wanted("/nmbstf-distsession/v1/dist-sessions/" + known_session + "/in-band-metadata");
    if (path.find("/in-band-metadata") == std::string::npos) return 404;
    if (path.find(wanted) == std::string::npos) return 404;
    if (!request->h.method || std::strcmp(request->h.method, "POST") != 0) return 405;
    const char *type = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Type"));
    const char *location = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Location"));
    if (!type || !*type || !location || !*location || !request->http.content || request->http.content_length == 0) return 400;
    return 204;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    /* The rules */
    const auto none = TimingInformation::NO_TIMESTAMP;
    const auto t0 = std::chrono::system_clock::time_point(std::chrono::seconds(1767225600));
    const auto t1 = t0 + std::chrono::hours(1);
    const auto t2 = t0 + std::chrono::hours(2);

    CHECK(sd::endExtended(t1, t2, none), "a later end time is an extension");
    CHECK(!sd::endExtended(t2, t1, none), "an earlier end time is not");
    CHECK(!sd::endExtended(t1, t1, none), "the same end time is not");
    CHECK(sd::endExtended(t1, none, none), "an end that is taken away is one");
    CHECK(!sd::endExtended(none, t1, none), "a session that had no end is not extended by one that has");
    CHECK(!sd::endExtended(none, none, none), "nor with no end both times");

    CHECK(!sd::newVersion("", "v=0"), "the first Session Description is no new version");
    CHECK(!sd::newVersion("v=0\r\no=- 1 1 IN IP4 10.0.0.1\r\ns=a", "v=0\r\no=- 1 2 IN IP4 10.0.0.1\r\ns=a"), "a Session Description that says the same with another version of its origin is not a new one");
    CHECK(sd::newVersion("v=0\r\no=- 1 1 IN IP4 10.0.0.1\r\ns=a", "v=0\r\no=- 1 1 IN IP4 10.0.0.1\r\ns=b"), "one that says something else is");
    CHECK(sd::withoutOrigin("v=0\r\no=- 1 2 IN IP4 10.0.0.1\r\ns=a\r\n") == "v=0\r\ns=a\r\n", "the origin line is left out of the comparison");

    CHECK(sd::toSend(true, true, true), "an extended end time of a download session that is ACTIVE is sent");
    CHECK(!sd::toSend(false, true, true), "an end time that was not extended is not");
    CHECK(!sd::toSend(true, false, true), "a packet session has no download session to send it in");
    CHECK(!sd::toSend(true, true, false), "a session that is not ACTIVE is not sending");

    CHECK(sd::resource("abc") == (std::vector<std::string>{"dist-sessions", "abc", "in-band-metadata"}), "the in-band metadata is below the Distribution Session at the MBSTF");
    CHECK(bundleurl::sessionDescriptionLocator("127.0.0.1:7777", "ing", "ds1") == "http://127.0.0.1:7777/x-5gmag-service-announcements/v1/mbs-1/user-data-ingest-session/ing/ds1.sdp", "the Session Description is identified in the FLUTE session by the locator that the announcement gives it");
    CHECK(std::string(sd::sdpMediaType()) == "application/sdp", "the media type is that of a Session Description");

    CHECK(sd::readAnswer(204).accepted, "204 accepts the file");
    CHECK(!sd::readAnswer(409).accepted && sd::readAnswer(409).problem.find("not ACTIVE") != std::string::npos, "409 is a session that is not ACTIVE, a packet session or a carousel");
    CHECK(!sd::readAnswer(400).accepted && !sd::readAnswer(404).accepted && !sd::readAnswer(405).accepted && !sd::readAnswer(500).accepted, "the other answers do not");

    /* The request that the MBSF sends, and the MBSTF that answers it */
    const std::string sdp_text("v=0\r\no=- 1 2 IN IP4 10.0.0.1\r\ns=service\r\nt=3 4\r\n");
    mbsf::Nmb2Build::AsideArgs args;
    args.distSessionId = "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11";
    args.contentType = sd::sdpMediaType();
    args.contentLocation = bundleurl::sessionDescriptionLocator("", "", "ds1");
    args.content = sdp_text;

    ogs_sbi_request_t *request = mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &args);
    CHECK(request != nullptr, "the request of the in-band metadata is built");
    if (request) {
        CHECK(request->h.method && std::strcmp(request->h.method, "POST") == 0, "it is a POST");
        CHECK(path_of(request) == "/nmbstf-distsession/v1/dist-sessions/5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11/in-band-metadata", "to the in-band-metadata of the Distribution Session at the MBSTF");
        const char *type = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Type"));
        const char *location = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Location"));
        CHECK(type && std::strcmp(type, "application/sdp") == 0, "with the media type of the file as the Content-Type");
        CHECK(location && std::strcmp(location, "ds1.sdp") == 0, "and the URL that identifies the file in the FLUTE session as the Content-Location");
        CHECK(request->http.content && sdp_text == request->http.content && request->http.content_length == sdp_text.size(), "and the file as the body");
        CHECK(fake_mbstf(request, "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11") == 204, "the MBSTF takes it: 204");
        CHECK(sd::readAnswer(fake_mbstf(request, "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11")).accepted, "and the MBSF reads that as accepted");
        CHECK(fake_mbstf(request, "another-session") == 404, "a Distribution Session that the MBSTF does not know is 404");

        /* The stand-in answers what the contract says for what is wrong with a request */
        ogs_sbi_header_set(request->http.headers, "Content-Location", "");
        CHECK(fake_mbstf(request, "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11") == 400, "a request without the Content-Location is 400");
        ogs_sbi_header_set(request->http.headers, "Content-Location", "ds1.sdp");
        const char *method = request->h.method;
        request->h.method = const_cast<char*>("GET");
        CHECK(fake_mbstf(request, "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11") == 405, "another method is 405");
        request->h.method = const_cast<char*>(method);
        ogs_sbi_request_free(request);
    }

    mbsf::Nmb2Build::AsideArgs incomplete = args;
    incomplete.content.clear();
    CHECK(mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &incomplete) == nullptr, "a request without the file is not built");
    incomplete = args;
    incomplete.contentLocation.clear();
    CHECK(mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &incomplete) == nullptr, "nor one without the Content-Location");
    incomplete = args;
    incomplete.distSessionId.clear();
    CHECK(mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &incomplete) == nullptr, "nor one without the Distribution Session");

    /* The Session Description library, on which the version relies: a change of the end time moves the version of the origin and changes what a receiver sees */
    auto origin = Originator::makeOriginator("10.0.0.1");
    auto sdp = SDP::makeSDP(origin, "service", TimingInformation::makeTimingInformation(t0, t1));
    /* A Session Description that can be serialised has the connection information of the session, as the one of a multicast Distribution Session has. */
    sdp->connectionInformation(ConnectionInformation::makeConnectionInformation("232.1.1.1", AF_INET));
    const std::string first = std::format("{}", *sdp);
    const auto version = sdp->sessionVersion();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    sdp->timingInformationsClear();
    sdp->timingInformationAdd(TimingInformation::makeTimingInformation(t0, t2));
    const std::string second = std::format("{}", *sdp);
    CHECK(sd::newVersion(first, second), "the extended end time makes a Session Description that says something else than the first");
    CHECK(sdp->sessionVersion() > version, "and the version of its origin is higher, which the library moves with the change");
    CHECK(first != second, "so that what a receiver sees differs");
    sdp->timingInformationsClear();
    sdp->timingInformationAdd(TimingInformation::makeTimingInformation(t0, t2));
    CHECK(!sd::newVersion(second, std::format("{}", *sdp)), "a regeneration that gives the same end time says the same, though its version moves again");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
