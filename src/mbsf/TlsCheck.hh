#ifndef _MBSF_TLS_CHECK_HH_
#define _MBSF_TLS_CHECK_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: checking the TLS files before a server is started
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
#include <microhttpd.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** Whether the TLS library takes the certificate and the private key, and if not, in its own words. libmicrohttpd gives the PEM text to the
 * library when it starts a daemon and does not start one that the library refuses (a key that is not the certificate's, a key that does not
 * open with the password, text that is not PEM). A daemon without a listen socket, started and stopped again, asks that question and binds
 * nothing. \p with_password leaves out the password that is configured, to find out whether the key needs one. */
inline bool tlsLibraryTakes(const std::string &certificate_pem, const std::string &private_key_pem, const std::optional<std::string> &password,
                            bool with_password, std::string &reason)
{
    struct Log {
        static void collect(void *cls, const char *format, va_list args)
        {
            auto *text = static_cast<std::string *>(cls);
            if (!text->empty()) return;
            char line[512];
            std::vsnprintf(line, sizeof(line), format, args);
            *text = line;
            while (!text->empty() && (text->back() == '\n' || text->back() == '\r')) text->pop_back();
        }
        static MHD_Result refuse(void *, struct MHD_Connection *, const char *, const char *, const char *, const char *, size_t *, void **)
        {
            return MHD_NO;
        }
    };
    reason.clear();
    std::vector<MHD_OptionItem> options;
    options.push_back({MHD_OPTION_EXTERNAL_LOGGER, reinterpret_cast<intptr_t>(&Log::collect), &reason});
    options.push_back({MHD_OPTION_HTTPS_MEM_KEY, 0, const_cast<char *>(private_key_pem.c_str())});
    options.push_back({MHD_OPTION_HTTPS_MEM_CERT, 0, const_cast<char *>(certificate_pem.c_str())});
    if (with_password && password) {
        options.push_back({MHD_OPTION_HTTPS_KEY_PASSWORD, 0, const_cast<char *>(password->c_str())});
    }
    options.push_back({MHD_OPTION_END, 0, nullptr});
    struct MHD_Daemon *daemon = MHD_start_daemon(MHD_USE_TLS | MHD_USE_NO_LISTEN_SOCKET | MHD_USE_ERROR_LOG, 0, nullptr, nullptr, &Log::refuse, nullptr,
                                                 MHD_OPTION_ARRAY, options.data(), MHD_OPTION_END);
    if (!daemon) return false;
    MHD_stop_daemon(daemon);
    reason.clear();
    return true;
}

/** Check, before the server is started, that a server given \p tls can start with it: both files are readable, regular, not empty and accepted
 * by the TLS library together (tlsLibraryTakes()). \p error says what is wrong when it returns false. \p warning is set when the server starts
 * all the same but a setting is without effect: a password for a private key that is not encrypted. */
inline bool checkTlsFiles(const reftools::common::httpxpp::HTTPServer::TlsConfig &tls, std::string &error, std::string &warning)
{
    warning.clear();
    std::string certificate, key;
    const struct { const std::string &path; const char *what; std::string &text; } files[] = {
        {tls.certificateFile, "certificate", certificate}, {tls.privateKeyFile, "private key", key}};
    for (const auto &file : files) {
        std::error_code ignored;
        if (std::filesystem::is_directory(file.path, ignored)) {
            error = std::string("the TLS ") + file.what + " file \"" + file.path + "\" is a directory";
            return false;
        }
        std::ifstream in(file.path, std::ios::binary);
        if (!in) {
            error = std::string("cannot read the TLS ") + file.what + " file \"" + file.path + "\"";
            return false;
        }
        std::ostringstream contents;
        contents << in.rdbuf();
        if (contents.str().empty()) {
            error = std::string("the TLS ") + file.what + " file \"" + file.path + "\" is empty";
            return false;
        }
        file.text = contents.str();
    }
    std::string reason;
    if (!tlsLibraryTakes(certificate, key, tls.privateKeyPassword, true, reason)) {
        error = "the TLS library refused the certificate \"" + tls.certificateFile + "\" with the private key \"" + tls.privateKeyFile + "\"" +
                (tls.privateKeyPassword ? " and the configured password" : "") + (reason.empty() ? "" : ": " + reason);
        return false;
    }
    std::string ignored;
    if (tls.privateKeyPassword && tlsLibraryTakes(certificate, key, tls.privateKeyPassword, false, ignored)) {
        warning = "a password is configured for the TLS private key \"" + tls.privateKeyFile + "\", which is not encrypted; the password is not used";
    }
    return true;
}

/** What is wrong with \p path as a file of CA certificates, or an empty string when nothing is: "cannot be read", "is a directory" or
 * "holds no certificate in PEM form" (no block "-----BEGIN CERTIFICATE-----" to "-----END CERTIFICATE-----" with base64 text between). The
 * certificates themselves are the TLS library's to read; this finds a file that cannot hold any. */
inline std::string caFileProblem(const std::string &path)
{
    std::error_code ignored;
    if (std::filesystem::is_directory(path, ignored)) return "is a directory";
    std::ifstream in(path, std::ios::binary);
    if (!in) return "cannot be read";
    auto trimmed = [](std::string line) {
        const auto first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return std::string();
        return line.substr(first, line.find_last_not_of(" \t\r\n") - first + 1);
    };
    auto is_label = [](const std::string &line, const char *edge) {
        const std::string head(std::string("-----") + edge + " ");
        const std::string tail("CERTIFICATE-----");
        return line.size() >= head.size() + tail.size() && line.compare(0, head.size(), head) == 0 &&
               line.compare(line.size() - tail.size(), tail.size(), tail) == 0 && line.find("REQUEST") == std::string::npos;
    };
    std::string line;
    bool inside = false;
    std::size_t body = 0;
    while (std::getline(in, line)) {
        line = trimmed(line);
        if (!inside) {
            inside = is_label(line, "BEGIN");
            body = 0;
        } else if (is_label(line, "END")) {
            if (body > 0) return std::string();
            inside = false;
        } else if (line.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=") == std::string::npos) {
            body += line.size();
        } else {
            inside = false;
        }
    }
    return "holds no certificate in PEM form";
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_TLS_CHECK_HH_ */
