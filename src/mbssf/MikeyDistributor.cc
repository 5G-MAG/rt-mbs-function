/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the delivery of the MSK to the UE in MIKEY messages over UDP
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "MikeyDistributor.hh"

#include <algorithm>
#include <cerrno>
#include <cstring>

#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

MBSSF_NAMESPACE_START

MikeyDistributor::MikeyDistributor(MikeyConfig config, DatagramSender &sender, std::function<TimePoint()> clock)
    : m_config(config), m_sender(sender), m_clock(std::move(clock))
{
}

std::uint32_t MikeyDistributor::nextCounter(const Delivery &delivery)
{
    Counter &c = m_counters[delivery.ueKey];
    /* The counter of a UE starts again when its MUK is a new one, which the B-TID tells.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.3. */
    if (c.identity != delivery.message.idResponder) {
        c.identity = delivery.message.idResponder;
        c.value = 0;
    }
    return ++c.value;
}

std::uint32_t MikeyDistributor::freshCsbId(const std::string &ue_key) const
{
    /* The CSB ID is random, and not one that another message to the same UE still waits under. */
    for (;;) {
        const Bytes r = crypto::randomBytes(4);
        const std::uint32_t id = static_cast<std::uint32_t>(r[0]) << 24 | static_cast<std::uint32_t>(r[1]) << 16 | static_cast<std::uint32_t>(r[2]) << 8 | r[3];
        bool used = false;
        for (const Pending &p : m_pending) {
            if (p.delivery.ueKey != ue_key) continue;
            for (const Attempt &a : p.attempts) used = used || a.csbId == id;
        }
        if (!used) return id;
    }
}

bool MikeyDistributor::transmit(const Delivery &delivery, bool ack, Attempt &attempt)
{
    MskMessage message = delivery.message;
    message.ackRequested = ack;
    message.counter = nextCounter(delivery);
    message.csbId = freshCsbId(delivery.ueKey);
    attempt.csbId = message.csbId;
    attempt.counter = message.counter;
    const auto bytes = mikey::buildMskMessage(message, delivery.muk);
    if (!bytes) return false;
    return m_sender.send(delivery.peerAddress, m_config.uePort, *bytes);
}

void MikeyDistributor::deliver(const Delivery &delivery)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    /* The solicited pull message is sent without the V bit, and a message that makes the key invalid is not worth waiting for. */
    const bool ack = m_config.requestAck && delivery.reason != Delivery::Reason::SolicitedPull && delivery.reason != Delivery::Reason::Invalidation;
    Attempt attempt;
    transmit(delivery, ack, attempt);
    if (!ack) return;
    Pending pending;
    pending.delivery = delivery;
    pending.attempts.push_back(attempt);
    pending.nextAttempt = m_clock() + m_config.retransmitInterval;
    m_pending.push_back(std::move(pending));
}

bool MikeyDistributor::onDatagram(const std::string &peer_address, crypto::ByteView datagram)
{
    (void)peer_address;
    const auto seen = mikey::peek(datagram);
    if (!seen || seen->dataType != mikey::DATA_PSK_VERIFICATION) return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
        for (const Attempt &a : it->attempts) {
            if (a.csbId != seen->csbId) continue;
            MskMessage sent = it->delivery.message;
            sent.csbId = a.csbId;
            sent.counter = a.counter;
            if (!mikey::checkVerification(datagram, sent, it->delivery.muk)) return false;
            m_pending.erase(it);
            return true;
        }
    }
    return false;
}

void MikeyDistributor::tick(TimePoint now)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (now < it->nextAttempt) { ++it; continue; }
        if (it->attempts.size() >= m_config.maxAttempts) {
            m_gaveUp++;
            it = m_pending.erase(it);
            continue;
        }
        /* The message is built again, so its counter is the next one of the UE even though the content is the same.
           Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.3. */
        Attempt attempt;
        transmit(it->delivery, true, attempt);
        it->attempts.push_back(attempt);
        it->nextAttempt = now + m_config.retransmitInterval;
        ++it;
    }
    /* The ones that have used their last attempt are dropped when its timer has run out as well, which the loop above does on the next tick. */
}

std::size_t MikeyDistributor::pendingCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_pending.size();
}

std::size_t MikeyDistributor::gaveUpCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_gaveUp;
}

UdpMikeyService::UdpMikeyService() = default;

UdpMikeyService::~UdpMikeyService() { stop(); }

bool UdpMikeyService::start(MikeyDistributor &distributor, const std::string &bind_address, std::uint16_t bind_port)
{
    stop();
    addrinfo hints{};
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_NUMERICHOST | AI_PASSIVE;
    hints.ai_family = AF_UNSPEC;
    addrinfo *res = nullptr;
    const std::string port_text = std::to_string(bind_port);
    if (::getaddrinfo(bind_address.empty() ? nullptr : bind_address.c_str(), port_text.c_str(), &hints, &res) != 0 || !res) return false;
    m_fd = ::socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    m_family = res->ai_family;
    bool ok = m_fd >= 0 && ::bind(m_fd, res->ai_addr, res->ai_addrlen) == 0;
    ::freeaddrinfo(res);
    if (!ok) {
        if (m_fd >= 0) ::close(m_fd);
        m_fd = -1;
        return false;
    }
    sockaddr_storage local{};
    socklen_t len = sizeof(local);
    ::getsockname(m_fd, reinterpret_cast<sockaddr *>(&local), &len);
    m_port = ntohs(local.ss_family == AF_INET6 ? reinterpret_cast<sockaddr_in6 *>(&local)->sin6_port : reinterpret_cast<sockaddr_in *>(&local)->sin_port);
    m_stop = false;
    m_thread = std::thread([this, &distributor]() { run(&distributor); });
    return true;
}

void UdpMikeyService::stop()
{
    m_stop = true;
    if (m_thread.joinable()) m_thread.join();
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
}

bool UdpMikeyService::send(const std::string &address, std::uint16_t port, crypto::ByteView data)
{
    if (m_fd < 0) return false;
    addrinfo hints{};
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_NUMERICHOST;
    hints.ai_family = m_family;
    addrinfo *res = nullptr;
    const std::string port_text = std::to_string(port);
    if (::getaddrinfo(address.c_str(), port_text.c_str(), &hints, &res) != 0 || !res) return false;
    const ssize_t n = ::sendto(m_fd, data.data(), data.size(), 0, res->ai_addr, res->ai_addrlen);
    ::freeaddrinfo(res);
    return n == static_cast<ssize_t>(data.size());
}

void UdpMikeyService::run(MikeyDistributor *distributor)
{
    std::uint8_t buffer[4096];
    while (!m_stop) {
        pollfd pfd{m_fd, POLLIN, 0};
        const int ready = ::poll(&pfd, 1, 100);
        if (ready > 0 && (pfd.revents & POLLIN)) {
            sockaddr_storage from{};
            socklen_t from_len = sizeof(from);
            const ssize_t n = ::recvfrom(m_fd, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr *>(&from), &from_len);
            if (n > 0) {
                char host[NI_MAXHOST] = {0};
                ::getnameinfo(reinterpret_cast<sockaddr *>(&from), from_len, host, sizeof(host), nullptr, 0, NI_NUMERICHOST);
                distributor->onDatagram(host, crypto::ByteView(buffer, static_cast<std::size_t>(n)));
            }
        }
        distributor->tick(std::chrono::system_clock::now());
    }
}

MBSSF_NAMESPACE_STOP
