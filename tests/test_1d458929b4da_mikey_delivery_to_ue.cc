/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the delivery of the MSK to the UE in MIKEY messages over UDP, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 1d458929b4da and 12c76a2b22c6, the MBS Security Function takes the role of the BM-SC: after the registration, the MSK request or the update of the MSK, it sends the
 * MSK to the UE in a MIKEY message over UDP, and sends it again when the UE does not acknowledge it.
 *
 * TS 33.246 V19.0.0 clause 6.4.1: “The UDP port number for MIKEY is 2269 (see Port Numbers at IANA [17]).”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.3.1: “When the BM-SC Key Distribution function decides that it is time to update the MSK, the BM-SC Key Distribution function sends MIKEY message over UDP transporting the requested MSK to the UE.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.3.1: “If requested by the BM-SC Key Distribution function, the UE sends a MIKEY acknowledgement message to the BM-SC.”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “If the BM-SC requires an ACK for an MSK key update message this is indicated by setting the V-bit in the MIKEY common header.”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “In the case the server does not receive an ACK, normal reliability constructions can be used, e.g., start a timer when the message is sent and then resend the message if no ACK is received before the timer expires.”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “There is one counter per UE for MSK delivery, and one counter common to all UEs for MTK delivery.”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “The counter shall be increased by one for each MSK message sent from the BM-SC to the UE even in case BM-SC retransmits a previously sent MSK message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “The counter in the TS field shall be reset for MSK transport messages when the MUK is updated.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.2: “The verification message shall not be sent as a response to MIKEY messages delivering MTK.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.4: “The BM-SC shall not set the V-bit in the common header when initiating the BM-SC solicited pull procedure.”
 *
 * There was no delivery of the MSK to a UE (git grep of mikey gave nothing). The UE is the test: it opens the datagrams with the MUK and answers with the verification message. */

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "Crypto.hh"
#include "MikeyDistributor.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using namespace com::fiveg_mag::ref_tools::mbssf::mikey;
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

struct Sent {
    std::string address;
    std::uint16_t port;
    Bytes data;
};

struct StubSender : DatagramSender {
    std::vector<Sent> sent;
    bool fail = false;
    bool send(const std::string &address, std::uint16_t port, crypto::ByteView data) override
    {
        sent.push_back({address, port, Bytes(data.begin(), data.end())});
        return !fail;
    }
};

static const Bytes kMuk = Bytes(32, 0x42);

static Delivery delivery(const std::string &ue, const std::string &identity, Delivery::Reason reason, bool streaming = true)
{
    Delivery d;
    d.reason = reason;
    d.ueKey = ue;
    d.peerAddress = "192.0.2.10";
    d.muk = kMuk;
    MskMessage &m = d.message;
    m.domain = KeyDomainId::fromPlmn("001", "01").value();
    m.mskId = MskId{0x1234, 3};
    m.rand = Bytes(16, 0x5a);
    m.idInitiator = "bmsc.example.org";
    m.idResponder = identity;
    m.msk = Bytes(16, 0x33);
    m.seqLower = 0;
    m.seqUpper = 0xFFFE;
    if (streaming) {
        m.streaming = SrtpSession{0, 0x11223344, 0};
        m.policy = SrtpPolicy::streamingDefault();
    }
    if (reason == Delivery::Reason::SolicitedPull) {
        m.mskId = MskId{0x1234, 0};
        m.msk.clear();
        m.policy.reset();
    }
    if (reason == Delivery::Reason::Invalidation) {
        m.seqLower = 1;
        m.seqUpper = 0;
    }
    return d;
}

int main()
{
    auto now = Clock::time_point(seconds(1'800'000'000));
    auto clock = [&now]() { return now; };

    StubSender sender;
    MikeyConfig config;
    MikeyDistributor distributor(config, sender, clock);

    /* The registration: an MSK message to the address of the UE, at the port of MIKEY, with the V bit and the counter one. */
    distributor.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::Registration));
    check(sender.sent.size() == 1 && sender.sent[0].address == "192.0.2.10" && sender.sent[0].port == 2269, "the MSK message is sent to the address of the UE at UDP port 2269");
    const auto first = sender.sent.empty() ? std::nullopt : openMskMessage(sender.sent[0].data, kMuk);
    check(first.has_value(), "the UE can open it with the MUK");
    check(first && first->ackRequested && first->counter == 1, "with the V bit set, and the counter of the first message to this UE");
    check(first && first->msk == Bytes(16, 0x33) && first->mskId.keyNumber == 3 && first->streaming && first->policy, "the MSK, its identifier, the crypto session and the policy");
    check(first && first->idInitiator == "bmsc.example.org" && first->idResponder == "btid-1@bsf.example.org", "IDi and IDr");
    check(distributor.pendingCount() == 1, "the delivery waits for the verification message");

    /* One counter for each UE, one more for each message. */
    distributor.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::Update));
    const auto second = openMskMessage(sender.sent.back().data, kMuk);
    check(second && second->counter == 2, "the next message to the UE has the next counter");
    distributor.deliver(delivery("ue-2", "btid-2@bsf.example.org", Delivery::Reason::Update));
    const auto other = openMskMessage(sender.sent.back().data, kMuk);
    check(other && other->counter == 1, "another UE has a counter of its own");
    distributor.deliver(delivery("ue-1", "btid-1b@bsf.example.org", Delivery::Reason::Update));
    const auto renewed = openMskMessage(sender.sent.back().data, kMuk);
    check(renewed && renewed->counter == 1, "the counter starts again when the UE has a new MUK (a new B-TID)");
    check(first && second && first->csbId != second->csbId, "the CSB ID is chosen for each message");

    /* The verification message of the UE ends the wait; one that is wrong does not. */
    {
        const auto reply = buildVerificationMessage(*first, kMuk);
        check(reply.has_value(), "the UE answers with the verification message");
        const std::size_t before = distributor.pendingCount();
        check(!distributor.onDatagram("192.0.2.10", Bytes{1, 2, 3}), "a datagram that is no MIKEY message is ignored");
        check(reply && !distributor.onDatagram("192.0.2.10", [&] { Bytes bad = *reply; bad[bad.size() - 1] ^= 1; return bad; }()), "a verification message with a wrong MAC is ignored");
        check(reply && !distributor.onDatagram("192.0.2.10", *buildVerificationMessage(*first, Bytes(32, 0x43))), "so is one under another MUK");
        check(distributor.pendingCount() == before, "and the delivery still waits");
        check(reply && distributor.onDatagram("192.0.2.10", *reply), "the right one is accepted");
        check(distributor.pendingCount() == before - 1, "and the delivery no longer waits");
        check(reply && !distributor.onDatagram("192.0.2.10", *reply), "once");
    }

    /* The message is sent again when the verification message does not come, with the next counter. */
    {
        StubSender s2;
        MikeyDistributor d2(config, s2, clock);
        d2.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::MskRequest));
        const auto m1 = openMskMessage(s2.sent[0].data, kMuk);
        d2.tick(now + seconds(4));
        check(s2.sent.size() == 1, "nothing is sent again before the timer expires");
        d2.tick(now + seconds(5));
        check(s2.sent.size() == 2, "the message is sent again when the timer expires");
        const auto m2 = openMskMessage(s2.sent[1].data, kMuk);
        check(m1 && m2 && m2->counter == m1->counter + 1 && m2->msk == m1->msk, "the same MSK, and the counter goes up by one for the retransmission too");
        /* An answer to the first transmission still counts. */
        const auto late = buildVerificationMessage(*m1, kMuk);
        check(late && d2.onDatagram("192.0.2.10", *late) && d2.pendingCount() == 0, "the verification message of the first transmission is accepted after the second was sent");

        StubSender s3;
        MikeyDistributor d3(config, s3, clock);
        d3.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::MskRequest));
        for (int i = 1; i <= 10; i++) d3.tick(now + seconds(5 * i));
        check(s3.sent.size() == 4, "the message is sent four times in all: the first and three retransmissions");
        check(d3.pendingCount() == 0 && d3.gaveUpCount() == 1, "and then given up");
    }

    /* No acknowledgement for the solicited pull message and for the invalidation, and none when it is not wanted. */
    {
        StubSender s;
        MikeyDistributor d(config, s, clock);
        d.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::SolicitedPull, false));
        const auto pull = openMskMessage(s.sent[0].data, kMuk);
        check(pull && !pull->ackRequested && pull->mskId.isCurrent() && pull->msk.empty(), "the solicited pull message has the Key Number zero, no key and no V bit");
        d.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::Invalidation));
        const auto invalid = openMskMessage(s.sent[1].data, kMuk);
        check(invalid && !invalid->ackRequested && invalid->seqLower > invalid->seqUpper, "the invalidation has SEQl above SEQu");
        check(d.pendingCount() == 0, "neither waits for an answer");

        MikeyConfig quiet = config;
        quiet.requestAck = false;
        StubSender sq;
        MikeyDistributor dq(quiet, sq, clock);
        dq.deliver(delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::Registration));
        const auto unasked = openMskMessage(sq.sent[0].data, kMuk);
        check(unasked && !unasked->ackRequested && dq.pendingCount() == 0, "without the wish for an answer the V bit is not set and nothing waits");
    }

    /* The datagram socket: the UE is a socket on the loopback interface. */
    {
        const int ue = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        check(ue >= 0 && ::bind(ue, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0, "the socket of the UE is open");
        socklen_t len = sizeof(addr);
        ::getsockname(ue, reinterpret_cast<sockaddr *>(&addr), &len);
        timeval tv{2, 0};
        ::setsockopt(ue, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

        UdpMikeyService service;
        MikeyConfig real = config;
        real.uePort = ntohs(addr.sin_port);
        MikeyDistributor d(real, service, [] { return Clock::now(); });
        check(service.start(d, "127.0.0.1", 0) && service.port() != 0, "the MIKEY service is started");

        Delivery del = delivery("ue-1", "btid-1@bsf.example.org", Delivery::Reason::Registration);
        del.peerAddress = "127.0.0.1";
        d.deliver(del);
        std::uint8_t buffer[2048];
        sockaddr_in from{};
        socklen_t from_len = sizeof(from);
        const ssize_t n = ::recvfrom(ue, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr *>(&from), &from_len);
        check(n > 0, "the UE receives the MSK message on its socket");
        if (n > 0) {
            const auto got = openMskMessage(crypto::ByteView(buffer, static_cast<std::size_t>(n)), kMuk);
            check(got && got->msk == Bytes(16, 0x33), "and opens it");
            const auto reply = got ? buildVerificationMessage(*got, kMuk) : std::nullopt;
            if (reply) ::sendto(ue, reply->data(), reply->size(), 0, reinterpret_cast<sockaddr *>(&from), from_len);
            for (int i = 0; i < 100 && d.pendingCount() != 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            check(d.pendingCount() == 0, "the verification message that the UE sends back to the source of the message is accepted");
        }
        service.stop();
        ::close(ue);
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
