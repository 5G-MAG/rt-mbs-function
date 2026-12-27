#ifndef _MBSSF_DIGEST_HH_
#define _MBSSF_DIGEST_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: HTTP Digest authentication of the UE with the bootstrapped security association
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common.hh"
#include "KeyStore.hh"

MBSSF_NAMESPACE_START

/** The NAF side of HTTP Digest (RFC 7616) as TS 24.109 clause 5.2 and TS 33.246 clause 6.2.1.3 use it: the username is the B-TID (or the A-KID of
 *  AKMA), the password is the Base64 of the key (the MRK, TS 33.246 clause 6.2.1.3), and the realm is the constant string 3GPP-bootstrapping, an
 *  at sign and the FQDN of the NAF, which tells the UE to bootstrap (TS 33.246 annex H.2.1). */
namespace digest {

enum class Algorithm { MD5, SHA256 };

/** The name of the algorithm in a challenge: "MD5" and "SHA-256" (RFC 7616 clause 3.3). */
const char *name(Algorithm algorithm);

/** The fields of an Authorization header field with the Digest scheme (the names in lower case); nothing for another scheme. */
std::optional<std::map<std::string, std::string>> parseAuthorization(std::string_view header);

/** What the verification of a request made of the credentials. */
struct Verdict {
    enum Outcome { Accepted, Rejected, Stale } outcome = Rejected;
    std::string why;
};

class Server {
public:
    /** \param realm_prefix  "3GPP-bootstrapping" for the keys that live in the ME, TS 24.109 clause 5.2.2.1
     *  \param naf_fqdn      the FQDN of the NAF, the second part of the realm */
    Server(std::string realm_prefix, std::string naf_fqdn, std::vector<Algorithm> offered, std::chrono::seconds nonce_lifetime);

    const std::string &realm() const { return m_realm; }

    /** Another realm that the server challenges with and accepts, with the same FQDN of the NAF (the realm of AKMA has another prefix than that of GBA). The
     *  realms are numbered from zero in the order they were added, the one of the constructor is zero. Not to be called while requests are handled. */
    std::size_t addRealmPrefix(const std::string &realm_prefix);
    /** The index of the realm of the \p fields (the realm attribute of the credentials), or nothing when it is none of those of this server. */
    std::optional<std::size_t> realmIndex(const std::map<std::string, std::string> &fields) const;

    /** The WWW-Authenticate field values of a 401 response, one for each algorithm that is offered, the first the one that is preferred. */
    std::vector<std::string> challenges(TimePoint now, bool stale = false, std::size_t realm_index = 0);

    /** The username of the credentials, to look up the key before verifying. */
    static std::optional<std::string> username(const std::map<std::string, std::string> &fields);

    /** Verify the credentials of a request. \p password is the Base64 of the key, \p target the request target as it was received. */
    Verdict verify(const std::map<std::string, std::string> &fields, std::string_view method, std::string_view target, std::string_view request_body,
                   std::string_view password, TimePoint now);

    /** The Authentication-Info field of the response to a request that verify() accepted (RFC 7616 clause 3.5): the proof of the NAF that it knows
     *  the password. */
    std::string authenticationInfo(const std::map<std::string, std::string> &fields, std::string_view response_body, std::string_view password) const;

private:
    std::string makeNonce(TimePoint now) const;
    bool nonceValid(const std::string &nonce, TimePoint now, bool &expired) const;
    void forgetExpired(TimePoint now);

    std::string m_realm;
    std::string m_fqdn;
    std::vector<std::string> m_realms;               //!< all the realms, the first is m_realm
    std::vector<Algorithm> m_offered;
    std::chrono::seconds m_lifetime;
    Bytes m_secret;
    std::map<std::string, std::pair<std::uint32_t, TimePoint>> m_counts;   //!< the highest nonce count seen for a nonce, and when the nonce expires
};

} /* namespace digest */

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_DIGEST_HH_ */
