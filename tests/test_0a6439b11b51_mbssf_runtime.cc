/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the running key management server, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 0a6439b11b51 and 3303a6f542ba: the MBSSF as a unit that runs. The MBSF has it protect a Distribution Session, a UE registers over HTTP with Digest and gets
 * the MSK in a MIKEY message over UDP, the keys are rotated when they are due and the MBSTF gets the MIKEY message of the MTK.
 *
 * TS 33.501 V19.7.0 clause W.4.1.2: “If security protection to be applied, then the MBSF shall create the multicast session security context by generating the MSK and its key ID for a MBS session.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.3.1: “When the BM-SC Key Distribution function decides that it is time to update the MSK, the BM-SC Key Distribution function sends MIKEY message over UDP transporting the requested MSK to the UE.”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “Once the MSK is in place in the UE, the UE can make use of the MTK messages sent by the BM-SC over MBMS bearer. The MTK is carried in messages conforming to the structure defined by MIKEY and use the MSK as the pre-shared secret.”
 *
 * The interface that gives the MBSTF its keys is not defined by 3GPP (TS 26.502 clause 4.3.4A: interactions between the MBSSF, the MBSF and the MBSTF are not defined),
 * so mtkMessage(), currentMtk() and the key listener of MbssfRuntime are this implementation's own. The test is the MBSF (protect and release), the UE (libcurl for the
 * Digest, a UDP socket for MIKEY) and the MBSTF (the MTK message). */

#include <curl/curl.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Crypto.hh"
#include "KeyManagementXml.hh"
#include "Mikey.hh"
#include "Runtime.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using std::chrono::seconds;
using Clock = std::chrono::system_clock;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

struct StubCredentials : CredentialProvider {
    std::string btid;
    UeCredentials credentials;
    CredentialLookup find(const std::string &username) override
    {
        CredentialLookup l;
        if (username != btid) return l;
        l.status = CredentialLookup::Status::Found;
        l.credentials = credentials;
        return l;
    }
};

static std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

struct Reply {
    long status = 0;
    std::string body;
};

static Reply post(const std::string &url, const std::string &type, const std::string &body, const std::string &user, const std::string &password)
{
    Reply reply;
    CURL *curl = curl_easy_init();
    curl_slist *list = curl_slist_append(nullptr, ("Content-Type: " + type).c_str());
    list = curl_slist_append(list, "Expect:");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    curl_easy_setopt(curl, CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_DIGEST));
    curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (curl_easy_perform(curl) == CURLE_OK) curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &reply.status);
    curl_slist_free_all(list);
    curl_easy_cleanup(curl);
    return reply;
}

static std::string registerBody(const std::string &id)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?><mbmsSecurityRegister xmlns=\"urn:3GPP:metadata:2005:MBMS:securityRegistration\"><serviceID>" + id +
           "</serviceID></mbmsSecurityRegister>";
}

/* A UE's MIKEY socket: it gets the messages of the MBSSF and answers a verification message to where they came from. */
struct UeSocket {
    int fd = -1;
    std::uint16_t port = 0;
    UeSocket()
    {
        fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        ::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
        socklen_t len = sizeof(addr);
        ::getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &len);
        port = ntohs(addr.sin_port);
        timeval tv{5, 0};
        ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    }
    ~UeSocket() { if (fd >= 0) ::close(fd); }
    /** The next MSK message under \p muk, and the verification message sent back. */
    std::optional<mikey::MskMessage> receive(const Bytes &muk, bool answer)
    {
        std::uint8_t buffer[2048];
        sockaddr_in from{};
        socklen_t from_len = sizeof(from);
        const ssize_t n = ::recvfrom(fd, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr *>(&from), &from_len);
        if (n <= 0) return std::nullopt;
        auto message = mikey::openMskMessage(crypto::ByteView(buffer, static_cast<std::size_t>(n)), muk);
        if (message && answer && message->ackRequested) {
            const auto reply = mikey::buildVerificationMessage(*message, muk);
            if (reply) ::sendto(fd, reply->data(), reply->size(), 0, reinterpret_cast<sockaddr *>(&from), from_len);
        }
        return message;
    }
};

int main()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    const std::string service1 = "urn:3gpp:mbms:example:service:1";
    const std::string service2 = "urn:3gpp:mbms:example:service:2";

    StubCredentials credentials;
    credentials.btid = "btid-0001@bsf.example.org";
    credentials.credentials.mrk = crypto::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff").value();
    credentials.credentials.muk = crypto::fromHex("ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100").value();
    credentials.credentials.userId = "impi-0001@ims.example.org";
    const std::string password = crypto::base64Encode(credentials.credentials.mrk);

    UeSocket ue;

    RuntimeConfig config;
    config.mbssf.nafFqdn = "mbssf.test";
    config.http.address = "127.0.0.1";
    config.mikeyBindAddress = "127.0.0.1";
    config.mikeyBindPort = 0;
    config.mikey.uePort = ue.port;
    config.mikey.retransmitInterval = seconds(1);
    config.allowedUsers = {{"impi-0001@ims.example.org", service1}, {"impi-0001@ims.example.org", service2}};
    config.keyDomain = KeyDomainId::fromPlmn("001", "01").value();
    config.keyPolicy.mskLifetime = seconds(3600);
    config.keyPolicy.mtkLifetime = seconds(600);
    config.tickInterval = std::chrono::milliseconds(100);

    /* Without a Key Domain nothing is protected. */
    {
        RuntimeConfig none = config;
        none.keyDomain.reset();
        MbssfRuntime runtime(none, credentials);
        check(!runtime.protect("s0", {service1}, false), "no session is protected without a Key Domain");
    }

    MbssfRuntime runtime(config, credentials);
    std::mutex listened_mutex;
    std::vector<std::pair<std::string, bool>> listened;
    runtime.setKeyListener([&](const std::string &session, bool msk_changed) {
        std::lock_guard<std::mutex> lock(listened_mutex);
        listened.push_back({session, msk_changed});
    });

    const auto p1 = runtime.protect("session-1", {service1}, false);
    check(p1 && p1->keyGroup != 0 && p1->domain.bytes() == config.keyDomain->bytes(), "a session is protected: its Key Domain and a Key Group that is not zero");
    const auto again = runtime.protect("session-1", {service1, service2}, false);
    check(again && again->keyGroup == p1->keyGroup, "protecting it again keeps its keys and adds the service identifiers that it lacks");
    check(runtime.isProtected("session-1") && !runtime.isProtected("session-9"), "which sessions are protected");
    check(!runtime.protect("session-2", {service1}, false) && !runtime.isProtected("session-2") && !runtime.currentMsk("session-2"),
          "a service identifier belongs to one session, and the session that cannot have it is left with no keys");
    check(runtime.protection("session-1") && runtime.protection("session-1")->keyGroup == p1->keyGroup, "the Key Group is read back for the announcement");
    check(!runtime.mtkMessage("session-9"), "no MTK message for a session that is not protected");

    check(runtime.start() && runtime.running() && runtime.httpPort() != 0 && runtime.mikeyPort() != 0, "the server starts");
    const std::string url = "http://127.0.0.1:" + std::to_string(runtime.httpPort()) + "/keymanagement?requesttype=register";

    /* The UE registers, gets the MSK in MIKEY, and answers. */
    Reply r = post(url, keyxml::kRegisterType, registerBody(service1), credentials.btid, password);
    check(r.status == 200, "the registration of the UE is answered 200");
    const auto msk_message = ue.receive(credentials.credentials.muk, true);
    check(msk_message.has_value(), "the UE gets the MSK message on the MIKEY port, and opens it under its MUK");
    const auto msk = runtime.currentMsk("session-1");
    check(msk && msk_message && msk_message->msk == msk->key && msk_message->mskId == msk->id, "it carries the current MSK of the session");
    for (int i = 0; i < 100 && runtime.mikey().pendingCount() != 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    check(runtime.mikey().pendingCount() == 0, "the verification message of the UE is accepted");

    /* The MBSTF gets the MIKEY message of the MTK. */
    const auto mtk_bytes = runtime.mtkMessage("session-1");
    check(mtk_bytes.has_value(), "the MBSTF gets the MIKEY message of the current MTK");
    const auto mtk = runtime.currentMtk("session-1");
    if (mtk_bytes && msk && mtk) {
        const auto opened = mikey::openMtkMessage(*mtk_bytes, msk->key, msk->rand);
        check(opened && opened->mtk == mtk->key && opened->mtkId == mtk->id && opened->mskId == msk->id, "which the UE opens with the MSK, and finds the MTK and its identifier");
        check(opened && !opened->salt, "a download service has no salt with the MTK");
        const auto second = runtime.mtkMessage("session-1");
        check(second && *second != *mtk_bytes, "each call gives a message of its own (a CSB ID of its own)");
    }

    /* Keys that are due are rotated, by the thread (the listener is told) and the new MSK reaches the registered UE. */
    runtime.tick(Clock::now() + seconds(601));
    {
        std::lock_guard<std::mutex> lock(listened_mutex);
        check(!listened.empty() && listened.back().first == "session-1" && !listened.back().second, "an MTK that is due is rotated and the listener is told, the MSK stays");
    }
    const auto mtk2 = runtime.currentMtk("session-1");
    check(mtk && mtk2 && mtk2->id > mtk->id && mtk2->key != mtk->key, "with a new MTK ID and a new key");
    check(mtk && mtk2 && mtk2->counter == mtk->counter + 1, "and the counter of its MIKEY message one up");
    runtime.tick(Clock::now() + seconds(3601));
    {
        std::lock_guard<std::mutex> lock(listened_mutex);
        check(!listened.empty() && listened.back().second, "an MSK that is due is rotated, the listener is told that the MSK changed");
    }
    const auto msk2 = runtime.currentMsk("session-1");
    check(msk && msk2 && msk2->id.keyNumber == msk->id.keyNumber + 1 && msk2->key != msk->key, "with the next Key Number and a new key");
    const auto update = ue.receive(credentials.credentials.muk, true);
    check(update && msk2 && update->msk == msk2->key, "the registered UE gets the new MSK in a MIKEY message");

    /* The thread does it by itself. */
    {
        RuntimeConfig fast = config;
        fast.keyPolicy.mtkLifetime = seconds(1);
        fast.keyPolicy.mskLifetime.reset();
        fast.http.port = 0;
        MbssfRuntime other(fast, credentials);
        std::atomic<int> told{0};
        other.setKeyListener([&](const std::string &, bool) { told++; });
        other.protect("session-t", {"urn:3gpp:mbms:example:service:t"}, true);
        check(other.start(), "a second server with an MTK lifetime of a second starts");
        for (int i = 0; i < 100 && told == 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        check(told > 0, "its thread rotates the MTK when it is due, without being called");
        const auto streaming = other.mtkMessage("session-t");
        const auto k = other.currentMsk("session-t");
        const auto opened = streaming && k ? mikey::openMtkMessage(*streaming, k->key, k->rand) : std::nullopt;
        check(opened && opened->salt && opened->salt->size() == 14, "the MTK message of a streaming service has the 112 bit salt");
        other.stop();
        check(!other.running(), "and stops");
    }

    /* The session is deleted: its keys and its services go. */
    check(runtime.release("session-1") && !runtime.isProtected("session-1") && !runtime.release("session-1"), "a session is released once");
    r = post(url, keyxml::kRegisterType, registerBody(service1), credentials.btid, password);
    const auto statuses = keyxml::parseRegistrationResponse(r.body);
    check(r.status == 200 && statuses && statuses->size() == 1 && (*statuses)[0].second == "403 Forbidden", "a service of a released session is no longer one to register to");
    check(!runtime.currentMsk("session-1") && !runtime.mtkMessage("session-1"), "and its keys are gone");

    runtime.stop();
    check(!runtime.running(), "the server stops");

    curl_global_cleanup();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
