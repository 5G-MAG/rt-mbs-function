/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the response of the MBS AF to a retrieval of User Service Descriptions at MBS-5 conveys the Bundle Entity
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

/* Cases 3df443010c17 and fce3faab51cd (the headers of the Bundle Entity are the headers of the response), 4c2a9d03efed and bcb125e2fd38 (a strong entity tag
 * in the headers) and 6ff90c6a43f6 and ca538629d09f (the dependent resources are additional body parts), for the Discover (9.2.3.1) and the Retrieve (9.2.3.2)
 * of the User Service Description retrieval API. UserServiceDiscoveryHandler::buildBundleResponse() makes the bundle of the root part, a User Service
 * Descriptions document, and the Session Description files, and answers with respond(), which is what this test runs on a bundle made the same way. The
 * handler itself needs a provisioned User Service in the MBSF application context.
 *
 * TS 26.517 V19.3.0 clause 9.2.3.1: "- The User Service Descriptions Bundle Entity shall include any dependent resources as additional body parts per clause 5.3.1A."
 * TS 26.517 V19.3.0 clause 9.2.3.1: "- The headers of the User Service Descriptions Bundle Entity shall be conveyed in the headers of the HTTP response message."
 * TS 26.517 V19.3.0 clause 9.2.3.1: "- A strong entity tag shall additionally be conveyed in the headers of the HTTP response per clause 8.2.3.4."
 * TS 26.517 V19.3.0 clause 9.2.3.2: "- The User Service Descriptions Bundle Entity shall include any dependent resources as additional body parts per clause 5.3.1A."
 * TS 26.517 V19.3.0 clause 9.2.3.2: "- The headers of the User Service Descriptions Bundle Entity shall be conveyed in the headers of the HTTP response message."
 * TS 26.517 V19.3.0 clause 9.2.3.2: "- A strong entity tag shall additionally be conveyed in the headers of the HTTP response per clause 8.2.3.4."
 * TS 26.517 V19.3.0 clause 8.2.3.4: "a strong entity tag for the resource, conveyed in an ETag response header per clause 8.8.3 of RFC 9110 [19],"
 *
 * A strong entity tag is a quoted opaque tag without the W/ prefix. It is computed over the content of the parts, so a bundle that is made again with a new
 * random boundary has the same tag, and a bundle whose dependent part changed has another. */

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <regex>
#include <string>
#include <vector>

#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "AnnouncementBundleCoding.hh"
#include "MultipartMime.hh"
#include "ServiceAnnouncementMediaTypes.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
HTTPXPP_USING_NAMESPACE;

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

static const std::optional<std::string> NONE;

/* What buildBundleResponse() does: the root part first, then the dependent files; the entity tag input is the content of the parts in that order. */
struct Made {
    std::unique_ptr<MultipartMime> bundle;
    std::vector<char> tag_input;
};

static Made make_bundle(const std::filesystem::path &dir, const std::string &root, const std::string &sdp_name)
{
    Made made;
    made.bundle.reset(new MultipartMime(MultipartMime::RELATED, USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE));
    std::vector<char> root_body(root.begin(), root.end());
    made.bundle->addPart(root_body, {{"Content-Type", USER_SERVICE_DESCRIPTIONS_MIME_TYPE}});
    made.tag_input = root_body;
    made.bundle->addFile(dir, sdp_name);
    std::ifstream part(dir / sdp_name, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(part)), std::istreambuf_iterator<char>());
    made.tag_input.insert(made.tag_input.end(), sdp_name.begin(), sdp_name.end());
    made.tag_input.insert(made.tag_input.end(), bytes.begin(), bytes.end());
    return made;
}

static void write(const std::filesystem::path &path, const std::string &text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

int main(int argc, char *argv[])
{
    SockAddr addr(sockaddr_in{.sin_family = AF_INET, .sin_port = 0, .sin_addr = {htonl(INADDR_LOOPBACK)}});
    auto handler = std::shared_ptr<HTTPRequestHandler>();
    HTTPServer server(addr, handler);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("discovery-bundle-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    write(dir / "A.sdp", "v=0\r\ns=session\r\n");

    const std::string root("{\"userServiceDescriptions\":[]}");
    const std::string cache_control("max-age=60");

    const Made first = make_bundle(dir, root, "A.sdp");
    const HTTPResponse response = bundleresponse::respond(server, *first.bundle, first.tag_input, std::nullopt, cache_control, NONE, NONE, NONE);

    check(response.statusCode() == 200, "3df443010c17 the bundle is answered 200");
    const std::string content_type = response.getHeader("Content-Type").value_or("");
    check(content_type == first.bundle->headers().at("Content-Type"),
          "3df443010c17 fce3faab51cd the Content-Type header of the response is the one of the Bundle Entity, with its boundary");
    check(content_type.starts_with("multipart/related; boundary="), "3df443010c17 fce3faab51cd the Bundle Entity is a multipart/related entity");
    check(content_type.find("type=") != std::string::npos && content_type.find(USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE) != std::string::npos,
          "3df443010c17 fce3faab51cd the header gives the media type of the root part");

    const std::string etag = response.getHeader("ETag").value_or("");
    check(std::regex_match(etag, std::regex("\"[\\x21\\x23-\\x7e]+\"")), "4c2a9d03efed bcb125e2fd38 the ETag header is a quoted opaque tag");
    check(!etag.starts_with("W/"), "4c2a9d03efed bcb125e2fd38 the entity tag is strong, it has no weakness indicator");

    /* The same content in a bundle with another random boundary has the same tag. */
    const Made second = make_bundle(dir, root, "A.sdp");
    const HTTPResponse again = bundleresponse::respond(server, *second.bundle, second.tag_input, std::nullopt, cache_control, NONE, NONE, NONE);
    check(again.getHeader("Content-Type") != response.getHeader("Content-Type"), "4c2a9d03efed bcb125e2fd38 the two bundles have a boundary each");
    check(again.getHeader("ETag") == response.getHeader("ETag"), "4c2a9d03efed bcb125e2fd38 the entity tag is the same for the same content");

    /* A dependent part that changed gives another tag. */
    write(dir / "A.sdp", "v=0\r\ns=another session\r\n");
    const Made changed = make_bundle(dir, root, "A.sdp");
    check(bundleresponse::respond(server, *changed.bundle, changed.tag_input, std::nullopt, cache_control, NONE, NONE, NONE).getHeader("ETag") != response.getHeader("ETag"),
          "4c2a9d03efed bcb125e2fd38 a changed dependent part changes the entity tag");

    /* The tag is the validator of the answer: a request with it is answered 304 and the tag is repeated. */
    const HTTPResponse not_modified = bundleresponse::respond(server, *second.bundle, second.tag_input, std::nullopt, cache_control, std::optional<std::string>(etag), NONE, NONE);
    check(not_modified.statusCode() == 304 && not_modified.getHeader("ETag") == response.getHeader("ETag"), "4c2a9d03efed bcb125e2fd38 the entity tag is the validator of a conditional request");

    /* The dependent resource is an additional body part, after the root part. */
    write(dir / "A.sdp", "v=0\r\ns=session\r\n");
    const Made third = make_bundle(dir, root, "A.sdp");
    const std::string body(third.bundle->body().begin(), third.bundle->body().end());
    const auto root_pos = body.find(root);
    const auto sdp_pos = body.find("s=session");
    check(root_pos != std::string::npos && sdp_pos != std::string::npos && root_pos < sdp_pos,
          "6ff90c6a43f6 ca538629d09f the Session Description file is an additional body part, after the root part");
    check(body.find("Content-Location: A.sdp") != std::string::npos, "6ff90c6a43f6 ca538629d09f the additional part names its resource in Content-Location");
    check(body.find(USER_SERVICE_DESCRIPTIONS_MIME_TYPE) != std::string::npos && body.find(USER_SERVICE_DESCRIPTIONS_MIME_TYPE) < sdp_pos,
          "6ff90c6a43f6 ca538629d09f the root part is the User Service Descriptions document");

    std::filesystem::remove_all(dir);
    std::printf("Test: DiscoveryBundleResponse Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
