#ifndef _MBSSF_HTTP_SERVER_HH_
#define _MBSSF_HTTP_SERVER_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the HTTP server of the MBS-10 reference point
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <cstdint>
#include <memory>
#include <string>

#include "common.hh"
#include "Mbssf.hh"

struct MHD_Daemon;

MBSSF_NAMESPACE_START

struct HttpServerContext;

/** The listener of the key management endpoint. It hands each request, with the body of the POST and the address of the peer, to the MBSSF, and
 *  has the MSK deliveries that follow the response run when the response has been sent. */
class HttpServer {
public:
    struct Options {
        std::string address;                 //!< numeric, empty for any
        std::uint16_t port = 0;              //!< zero: one that the system chooses (the port() gives it)
        std::string tlsKeyPem;               //!< the private key and the certificate (PEM text); both or none. With them the server speaks HTTPS and nothing else.
        std::string tlsCertPem;
        std::size_t maxBody = 65536;
        unsigned threads = 2;
    };

    HttpServer();
    ~HttpServer();
    HttpServer(const HttpServer &) = delete;
    HttpServer &operator=(const HttpServer &) = delete;

    /** Start listening. False when it fails, as when the key and the certificate cannot be used: the server never falls back to plain HTTP then. */
    bool start(Mbssf &mbssf, const Options &options);
    void stop();
    std::uint16_t port() const { return m_port; }
    bool tls() const { return m_tls; }

private:
    MHD_Daemon *m_daemon = nullptr;
    std::uint16_t m_port = 0;
    bool m_tls = false;
    std::string m_key, m_cert;   //!< kept for as long as the daemon runs
    std::unique_ptr<HttpServerContext> m_context;
};

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_HTTP_SERVER_HH_ */
