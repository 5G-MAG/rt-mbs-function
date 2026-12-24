#ifndef _MBSSF_CREDENTIAL_CACHE_HH_
#define _MBSSF_CREDENTIAL_CACHE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the keys of the UEs that the BSF or the AAnF gave, for as long as they are valid
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <map>
#include <mutex>
#include <optional>
#include <string>

#include "common.hh"
#include "KeyStore.hh"
#include "Mbssf.hh"

MBSSF_NAMESPACE_START

/** The credentials of the B-TIDs or the A-KIDs that were asked for, each until its time. The cache is kept small: what has expired goes first, and when it is still
 *  full a key is simply not kept. May be used by several threads. */
class CredentialCache {
public:
    explicit CredentialCache(std::size_t max_entries = 4096) : m_max(max_entries) {}

    std::optional<UeCredentials> get(const std::string &key, TimePoint now)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto it = m_entries.find(key);
        if (it == m_entries.end()) return std::nullopt;
        if (now >= it->second.expires) {
            m_entries.erase(it);
            return std::nullopt;
        }
        return it->second.credentials;
    }

    void put(const std::string &key, const UeCredentials &credentials, TimePoint expires, TimePoint now)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_entries.size() >= m_max) {
            for (auto it = m_entries.begin(); it != m_entries.end();) it = it->second.expires <= now ? m_entries.erase(it) : std::next(it);
        }
        if (m_entries.size() < m_max) m_entries[key] = Entry{credentials, expires};
    }

private:
    struct Entry {
        UeCredentials credentials;
        TimePoint expires;
    };
    std::mutex m_mutex;
    std::map<std::string, Entry> m_entries;
    std::size_t m_max;
};

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_CREDENTIAL_CACHE_HH_ */
