#ifndef _MBSSF_XML_HH_
#define _MBSSF_XML_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: a small XML reader and writer for the MBS-10 payloads
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common.hh"

MBSSF_NAMESPACE_START

/** An XML element with its namespace, its character data and its child elements. The payloads of the key management procedures are small and
 *  have no attribute that matters, so the attributes are read (for the namespace declarations) and dropped. */
struct XmlElement {
    std::string ns;       //!< the namespace URI, empty when there is none
    std::string name;     //!< the local name
    std::string text;     //!< the character data directly inside the element, as it is (not trimmed)
    std::vector<XmlElement> children;

    /** The children of this local name, in the namespace \p ns_uri. */
    std::vector<const XmlElement *> childrenNamed(std::string_view ns_uri, std::string_view local_name) const;
};

/** Read a document of at most \p max_size octets and \p max_depth levels. A document type declaration (and with it every entity declaration) is
 *  refused, and so is an entity other than the five of XML and the character references, so a payload cannot make the reader expand or fetch
 *  anything. Returns nothing for a document that is not well formed (\p why says what is wrong). */
std::optional<XmlElement> parseXml(std::string_view document, std::string *why = nullptr, std::size_t max_size = 1 << 20, int max_depth = 16);

/** The text with the characters that XML reserves replaced by the entity of each. */
std::string xmlEscape(std::string_view text);

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_XML_HH_ */
