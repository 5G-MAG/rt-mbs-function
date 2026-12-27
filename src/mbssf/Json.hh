#ifndef _MBSSF_JSON_HH_
#define _MBSSF_JSON_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: a small JSON reader for the bodies of the BSF and AAnF service operations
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
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common.hh"

MBSSF_NAMESPACE_START

/** A JSON value (RFC 8259). */
struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;

    /** The member of an object, or null. */
    const JsonValue *find(const std::string &key) const
    {
        if (type != Type::Object) return nullptr;
        const auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
    /** The string value of a member, or nothing when it is absent or not a string. */
    std::optional<std::string> stringAt(const std::string &key) const
    {
        const JsonValue *v = find(key);
        if (!v || v->type != Type::String) return std::nullopt;
        return v->string;
    }
};

/** Read a JSON text: one value and nothing after it, nesting up to 32 levels, text up to 1 MiB. \p why says what is wrong when nothing is returned. */
std::optional<JsonValue> parseJson(std::string_view text, std::string *why = nullptr);

/** A string as a JSON string literal, with the quotes. */
std::string jsonQuote(std::string_view text);

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_JSON_HH_ */
