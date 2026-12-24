#ifndef _MBSSF_MIKEY_DISTRIBUTOR_HH_
#define _MBSSF_MIKEY_DISTRIBUTOR_HH_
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

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "common.hh"
#include "Mbssf.hh"
#include "Mikey.hh"

MBSSF_NAMESPACE_START

/** Where the MIKEY datagrams go: the transport of the key distribution function. */
class DatagramSender {
public:
    virtual ~DatagramSender() = default;
    virtual bool send(const std::string &address, std::uint16_t port, crypto::ByteView data) = 0;
};

struct MikeyConfig {
    std::uint16_t uePort = 2269;                          //!< the UDP port of MIKEY (TS 33.246 clause 6.4.1)
    bool requestAck = true;                               //!< set the V bit in the MSK messages that follow a registration, a request or a new MSK
    std::chrono::seconds retransmitInterval{5};
    unsigned maxAttempts = 4;                             //!< the first transmission and the retransmissions
};

/** The key distribution function of the BM-SC for the MSK: it builds the MIKEY message of a delivery, sends it, keeps the counter of each UE,
 *  and sends it again when the verification message of the UE does not come. Not safe for use by two threads at once, except onDatagram() and
 *  tick(), which take the same lock as deliver(). */
class MikeyDistributor : public KeyDistributor {
public:
    MikeyDistributor(MikeyConfig config, DatagramSender &sender, std::function<TimePoint()> clock = [] { return std::chrono::system_clock::now(); });

    void deliver(const Delivery &delivery) override;

    /** A datagram that came from a UE: the verification message of an MSK message. Returns whether it acknowledged a delivery. */
    bool onDatagram(const std::string &peer_address, crypto::ByteView datagram);

    /** Send again what has not been acknowledged in time, and give up on what has been tried enough. */
    void tick(TimePoint now);

    std::size_t pendingCount() const;
    std::size_t gaveUpCount() const;

private:
    struct Attempt {
        std::uint32_t csbId = 0;
        std::uint32_t counter = 0;
    };
    struct Pending {
        Delivery delivery;
        std::vector<Attempt> attempts;
        TimePoint nextAttempt;
    };
    struct Counter {
        std::string identity;
        std::uint32_t value = 0;
    };

    /** Build and send the message of the delivery with the next counter of its UE. */
    bool transmit(const Delivery &delivery, bool ack, Attempt &attempt);
    std::uint32_t nextCounter(const Delivery &delivery);
    std::uint32_t freshCsbId(const std::string &ue_key) const;

    MikeyConfig m_config;
    DatagramSender &m_sender;
    std::function<TimePoint()> m_clock;
    mutable std::mutex m_mutex;
    std::map<std::string, Counter> m_counters;
    std::vector<Pending> m_pending;
    std::size_t m_gaveUp = 0;
};

/** A datagram socket for the MIKEY messages of a MikeyDistributor: it sends them, and reads the verification messages that come back on the
 *  same socket, on a thread of its own that also calls tick() of the distributor. */
class UdpMikeyService : public DatagramSender {
public:
    UdpMikeyService();
    ~UdpMikeyService() override;

    /** Open the socket (\p bind_address numeric, empty for any, port 0 for one that the system chooses) and start the thread. */
    bool start(MikeyDistributor &distributor, const std::string &bind_address, std::uint16_t bind_port);
    void stop();
    std::uint16_t port() const { return m_port; }

    bool send(const std::string &address, std::uint16_t port, crypto::ByteView data) override;

private:
    void run(MikeyDistributor *distributor);

    int m_fd = -1;
    int m_family = 0;
    std::uint16_t m_port = 0;
    std::atomic<bool> m_stop{false};
    std::thread m_thread;
};

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_MIKEY_DISTRIBUTOR_HH_ */
