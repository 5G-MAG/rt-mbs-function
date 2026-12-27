/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Associated Delivery Procedure Description of a download session, sent in-band when its parameters change
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Case de8633785b8c, the object repair parameters of an MBS Distribution Session as the Associated Delivery Procedure Description (ADPD).
 *
 * TS 26.346 V19.3.0 clause 9.2: “In XML, each associated delivery procedure entry shall be configured using an "associatedProcedureDescription" element.”
 *
 * TS 26.346 V19.3.0 clause 9.2: “The most recently delivered configuration file (i.e. the one with the highest version number - as given from the envelope, see clause 11.1.3) shall take priority, such that configuration parameters received prior to, and out-of-band of, the download session they apply to are regarded as "initial defaults", and configuration parameters received during, and in-band with the download session, overwrite the earlier received parameters.”
 *
 * TS 26.346 V19.3.0 clause 9.5.1: “In this version of the present document, the network shall set the content of the schemaVersion element, defined as a child of the associatedProcedureDescription element, to the value 3.”
 *
 * TS 26.502 V19.6.0 clause 4.5.6: “Random time period: The maximum time window after Offset time over which an MBSTF Client randomly picks a time to initiate the repair procedure in order to support load balancing of requests. Assumed to be 0 if omitted.”
 *
 * The MBSF announced the parameters of the object repair of a Distribution Session as JSON in its Distribution Session Description and never as an ADPD, so a client that is
 * receiving the download session was not told when they changed. The MBSF now makes the ADPD from the same parameters (AssociatedProcedureRules.hh): the file repair after the
 * session from the object repair base URL and its back-off parameters, the file repair during the session from the in-session parameters (the Release 19 extension). There is no
 * element for the reception reporting or the consumption reporting, because the parameters of the MBS Distribution Session have none (reception reporting for MBS User Services is
 * for future study, and the Nmbsf API has no attribute for a consumption reporting configuration). When the parameters of a download session whose replica is ACTIVE change, the
 * ADPD is sent through the in-band carrier of the MBSTF, as the Session Description is (see test_3194f883acdc_fa8442653463_in_band_session_description.cc).
 *
 * What is run here: the XML that is made (read back with the XML reader of the MBSSF module), the rule of when it is sent, and the request that carries it, answered by a stand-in
 * for the MBSTF in this process. Covered by the compile and by the regression of the suite only: the making of the ADPD from the repair parameters of a live Distribution Session and
 * its sending at the report of an ACTIVE replica and at the answer to an update (UserDataIngSession.cc), as no test runs them with a live MBSTF. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "AssociatedProcedureRules.hh"
#include "InBandMetadataRules.hh"
#include "Nmb2Build.hh"
#include "Xml.hh"

namespace mbsf = com::fiveg_mag::ref_tools::mbsf;
namespace ap = com::fiveg_mag::ref_tools::mbsf::adpd;
namespace mbssf = com::fiveg_mag::ref_tools::mbssf;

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

static bool contains(const std::string &text, const char *part) { return text.find(part) != std::string::npos; }

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);
    ogs_sbi_nf_instance_t *self = ogs_sbi_nf_instance_add();
    ogs_sbi_nf_instance_set_type(self, OpenAPI_nf_type_MBSF);
    ogs_sbi_self()->nf_instance = self;

    CHECK(std::string(ap::mediaType()) == "application/mbms-associated-procedure-description+xml", "the media type of an associated procedure description");
    CHECK(ap::location("ds1") == "ds1.adpd.xml", "the file is identified in the FLUTE session by the key of the Distribution Session and .adpd.xml");

    /* The description of a session with repair after and during the session */
    ap::Description full;
    ap::PostSessionRepair post;
    post.offsetTime = 5;
    post.randomTimePeriod = 10;
    post.serviceUris = {"http://repair.example.com/path?a=1&b=2"};
    full.postFileRepair = post;
    ap::InSessionRepair in_session;
    in_session.objectDistributionBaseLocator = "http://dist.example.com/base/";
    in_session.objectRepairBaseLocators = {"http://repair.example.com/path"};
    in_session.offsetTime = 2;
    in_session.randomTimePeriod = 4;
    in_session.repairLimitPercentage = 50;
    full.inSessionRepair = in_session;
    const std::string xml = ap::generate(full);

    std::string why;
    const auto root = mbssf::parseXml(xml, &why);
    CHECK(root.has_value(), "the ADPD is well-formed XML");
    if (root) {
        const std::string adpd_ns = "urn:3gpp:metadata:2005:MBMS:associatedProcedure";
        const std::string sv_ns = "urn:3gpp:metadata:2009:MBMS:schemaVersion";
        const std::string r19_ns = "urn:3gpp:metadata:2005:MBMS:associatedProcedure-rel-19-extension";
        CHECK(root->name == "associatedProcedureDescription" && root->ns == adpd_ns, "its root is the associatedProcedureDescription element of the schema");
        std::vector<std::string> sequence;
        for (const auto &child : root->children) sequence.push_back(child.ns + "|" + child.name);
        const std::vector<std::string> expected{adpd_ns + "|postFileRepair", sv_ns + "|schemaVersion", sv_ns + "|delimiter", r19_ns + "|inSessionRepair", sv_ns + "|delimiter"};
        CHECK(sequence == expected, "the elements follow the sequence of the schema: postFileRepair, schemaVersion, delimiter, inSessionRepair, delimiter");
        const auto version = root->childrenNamed(sv_ns, "schemaVersion");
        CHECK(version.size() == 1 && version[0]->text == "3", "the schema version is 3");
        const auto repair = root->childrenNamed(adpd_ns, "postFileRepair");
        CHECK(repair.size() == 1 && repair[0]->childrenNamed(adpd_ns, "serviceURI").size() == 1 && repair[0]->childrenNamed(adpd_ns, "serviceURI")[0]->text == "http://repair.example.com/path?a=1&b=2",
              "the object repair base URL is the serviceURI of the repair after the session, with its characters escaped and read back as they were");
        const auto in = root->childrenNamed(r19_ns, "inSessionRepair");
        CHECK(in.size() == 1 && in[0]->childrenNamed(r19_ns, "objectDistributionBaseLocator").size() == 1 && in[0]->childrenNamed(r19_ns, "objectRepairBaseLocator").size() == 1,
              "the repair during the session has the object distribution base URL and the object repair base URL");
    }
    CHECK(contains(xml, "<postFileRepair offsetTime=\"5\" randomTimePeriod=\"10\">"), "the back-off parameters of the repair after the session are its attributes");
    CHECK(contains(xml, "<r19:inSessionRepair offsetTime=\"2\" randomTimePeriod=\"4\" repairLimitPercentage=\"50\">"), "and those of the repair during the session, with the repair limit percentage");
    CHECK(!contains(xml, "postReceptionReport") && !contains(xml, "consumptionReport"), "there is no reception reporting and no consumption reporting, as the parameters of the Distribution Session have none");

    /* An offset time that is not given is not written (it is 0 after the session), and a random time period that is omitted is 0 */
    ap::Description minimal;
    ap::PostSessionRepair bare;
    bare.serviceUris = {"http://repair.example.com/"};
    minimal.postFileRepair = bare;
    const std::string minimal_xml = ap::generate(minimal);
    CHECK(contains(minimal_xml, "<postFileRepair randomTimePeriod=\"0\">") && !contains(minimal_xml, "offsetTime"), "without back-off parameters the offset time is left out and the random time period is 0, which the schema requires");

    /* A description without repair is still a description: the clients that had parameters are told that there are none */
    const std::string none_xml = ap::generate(ap::Description{});
    const auto none_root = mbssf::parseXml(none_xml);
    CHECK(none_root && none_root->children.size() == 3 && !contains(none_xml, "postFileRepair") && !contains(none_xml, "inSessionRepair"), "with no repair it has the schema version and the two delimiters only");
    ap::Description no_uri;
    no_uri.postFileRepair = ap::PostSessionRepair{};
    CHECK(!contains(ap::generate(no_uri), "postFileRepair"), "a repair after the session without a URL to repair from is not described (the schema needs a serviceURI)");

    /* When it is sent */
    CHECK(!ap::toSend(true, true, "", xml), "the first description is what the announcement says, and is not sent");
    CHECK(!ap::toSend(true, true, xml, xml), "the same description is not sent again");
    CHECK(ap::toSend(true, true, minimal_xml, xml), "a description that differs is sent where the replica is ACTIVE");
    CHECK(!ap::toSend(true, false, minimal_xml, xml), "and not while it is not, as the MBSTF refuses it then");
    CHECK(!ap::toSend(false, true, minimal_xml, xml), "and not for a Distribution Session that is not one of download");

    /* The request that carries it, and the stand-in for the MBSTF */
    mbsf::Nmb2Build::AsideArgs args;
    args.distSessionId = "5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11";
    args.contentType = ap::mediaType();
    args.contentLocation = ap::location("ds1");
    args.content = xml;
    ogs_sbi_request_t *request = mbsf::Nmb2Build::buildNmb2InBandMetadata(nullptr, &args);
    CHECK(request != nullptr, "the request of the in-band metadata is built for the ADPD");
    if (request) {
        const char *type = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Type"));
        const char *location = static_cast<const char *>(ogs_sbi_header_get(request->http.headers, "Content-Location"));
        CHECK(type && std::strcmp(type, "application/mbms-associated-procedure-description+xml") == 0, "with the media type of the ADPD as the Content-Type");
        CHECK(location && std::strcmp(location, "ds1.adpd.xml") == 0, "the URL of the ADPD in the session as the Content-Location");
        CHECK(request->http.content && xml == request->http.content, "and the ADPD as the body");
        const bool complete = type && *type && location && *location && request->http.content && request->http.content_length > 0;
        CHECK(complete && mbsf::inbandmetadata::readAnswer(complete ? 204 : 400).accepted, "the stand-in for the MBSTF takes a complete request (204) and the MBSF reads that as accepted");
        ogs_sbi_request_free(request);
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
