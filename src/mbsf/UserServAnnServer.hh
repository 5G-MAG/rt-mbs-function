#ifndef _MBSF_USER_SERV_ANN_SERVER_HH_
#define _MBSF_USER_SERV_ANN_SERVER_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: starting a server of the co-located MBS AF
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <HTTPServer.hh>

#include <exception>
#include <memory>
#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** Start one server of the co-located MBS AF, serving HTTPS when \p tls is given.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces". A server that was given a certificate never falls
 * back to cleartext: when it cannot start, nothing is returned and \p error says why. Without \p tls the server is the plain HTTP server.
 *
 * \return the running server, or null with \p error set.
 */
inline std::shared_ptr<reftools::common::httpxpp::HTTPServer> startUserServAnnServer(
        const reftools::common::httpxpp::SockAddr &address,
        const std::shared_ptr<reftools::common::httpxpp::HTTPRequestHandler> &handler,
        const std::optional<reftools::common::httpxpp::HTTPServer::TlsConfig> &tls,
        std::string &error)
{
    try {
        if (tls) return std::make_shared<reftools::common::httpxpp::HTTPServer>(address, handler, *tls);
        return std::make_shared<reftools::common::httpxpp::HTTPServer>(address, handler);
    } catch (const std::exception &ex) {
        error = ex.what();
        return nullptr;
    }
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_USER_SERV_ANN_SERVER_HH_ */
