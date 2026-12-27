/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: checking the TLS files before a server is started, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers checkTlsFiles() and caFileProblem(), which decide at start whether the TLS settings of a server of the co-located MBS AF, and the CA file
 * of the MBSF, can be used (TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces", and the clause says nothing of start-up; refusing to start is
 * this implementation's choice). The files are: usable, missing, empty, a directory, not PEM, a key that is not the certificate's, an encrypted key
 * with, without and with the wrong password, and a password for a key that is not encrypted. The certificates and keys exist for this test alone. */

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <fstream>
#include <optional>
#include <string>

#include "TlsCheck.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::common::httpxpp::HTTPServer;

static const char *const CERTIFICATE_PEM =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIBqjCCAU+gAwIBAgIUFoq7ucN4XqP7atYHRp+NU6Jsk2wwCgYIKoZIzj0EAwIw\n"
    "GzEZMBcGA1UEAwwQdGxzLXN0YXJ0dXAtdGVzdDAgFw0yNjEyMDQxNTIxNTJaGA8y\n"
    "MTI2MTExMDE1MjE1MlowGzEZMBcGA1UEAwwQdGxzLXN0YXJ0dXAtdGVzdDBZMBMG\n"
    "ByqGSM49AgEGCCqGSM49AwEHA0IABI/Hxv9++Iu+578DOfzcZerbTD+p62pWo+3G\n"
    "+b+fa37r+P4t4xGtIjjhEG7cq/yD2Ty9SQSMrjqmyYR+EVtRoz+jbzBtMB0GA1Ud\n"
    "DgQWBBR75pffo7rV92z8tpTIMXsauhRsZjAfBgNVHSMEGDAWgBR75pffo7rV92z8\n"
    "tpTIMXsauhRsZjAPBgNVHRMBAf8EBTADAQH/MBoGA1UdEQQTMBGCCWxvY2FsaG9z\n"
    "dIcEfwAAATAKBggqhkjOPQQDAgNJADBGAiEAvM8WJrw2NDHUAZSSR/fEN+KEYQvS\n"
    "zTRylqfRKRnDFjQCIQDMMlGHYvHnaSQn8haCp6Oir1E9B4clfH9pzxPgqC9WGQ==\n"
    "-----END CERTIFICATE-----\n";

static const char *const KEY_PEM =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgRpBX6BgS2v9cHN6R\n"
    "je1h7kIyUPF4M6I3IIzLGcHcWvyhRANCAASPx8b/fviLvue/Azn83GXq20w/qetq\n"
    "VqPtxvm/n2t+6/j+LeMRrSI44RBu3Kv8g9k8vUkEjK46psmEfhFbUaM/\n"
    "-----END PRIVATE KEY-----\n";

/* The same key, encrypted with the password ENCRYPTED_KEY_PASSWORD. */
static const char *const ENCRYPTED_KEY_PEM =
    "-----BEGIN ENCRYPTED PRIVATE KEY-----\n"
    "MIH0MF8GCSqGSIb3DQEFDTBSMDEGCSqGSIb3DQEFDDAkBBDJUOGnaGHyhzG2ImyD\n"
    "UwkHAgIIADAMBggqhkiG9w0CCQUAMB0GCWCGSAFlAwQBKgQQ8eRqCdAd0Dq2FCVe\n"
    "3FSD5gSBkF9v1TqTg/ZRBDMNN3vxRHu+MKL6PMYh63y71FZz2egCmboq/2MAUZcy\n"
    "3tjRFVyoXwyxOZxsm5cY0mCFB3XAP6NS2bFPkD/S5AlsxGt9lEBbwtAzXoAV+g1R\n"
    "V9imzhRn44qEVkRG/gVu222Iu7QiKDlV70CszoB9+f10R3twZE3rvNdbrpVMAr7A\n"
    "ikqNzmq5Cg==\n"
    "-----END ENCRYPTED PRIVATE KEY-----\n";
static const char *const ENCRYPTED_KEY_PASSWORD = "startup-test-password";

/* The key of another certificate. */
static const char *const OTHER_KEY_PEM =
    "-----BEGIN EC PRIVATE KEY-----\n"
    "MHcCAQEEIEkjUjqTVK9BzjZp1vSFBd6MzpnCMtKEQvdnBMERCE5ToAoGCCqGSM49\n"
    "AwEHoUQDQgAErh55nSa8BYQnisS65A/ac7teItpUUojb+GEMLHoDlblJicIJPYyn\n"
    "8UOSPtmlUILdcwygGvgrSJwD1ac7KDs7eg==\n"
    "-----END EC PRIVATE KEY-----\n";

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

static std::string writeFile(const std::string &dir, const std::string &name, const std::string &text)
{
    const std::string path = dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

static HTTPServer::TlsConfig tls(const std::string &certificate, const std::string &key, const std::optional<std::string> &password = std::nullopt)
{
    HTTPServer::TlsConfig config;
    config.certificateFile = certificate;
    config.privateKeyFile = key;
    config.privateKeyPassword = password;
    return config;
}

int main()
{
    char dir_template[] = "/tmp/mbsf-tlscheck-XXXXXX";
    const std::string dir(mkdtemp(dir_template));
    const std::string cert = writeFile(dir, "cert.pem", CERTIFICATE_PEM);
    const std::string key = writeFile(dir, "key.pem", KEY_PEM);
    const std::string enc_key = writeFile(dir, "enc-key.pem", ENCRYPTED_KEY_PEM);
    const std::string other_key = writeFile(dir, "other-key.pem", OTHER_KEY_PEM);
    const std::string empty = writeFile(dir, "empty.pem", "");
    const std::string garbage = writeFile(dir, "garbage.pem", "this is not a PEM file\n");
    const std::string subdir = dir + "/a-directory";
    ::mkdir(subdir.c_str(), 0700);

    /* checkTlsFiles(): can a server start with these files? */
    {
        std::string err, warn;
        auto refusedWith = [&](const HTTPServer::TlsConfig &config, const std::string &word) {
            err.clear();
            return !checkTlsFiles(config, err, warn) && err.find(word) != std::string::npos;
        };
        check(checkTlsFiles(tls(cert, key), err, warn) && warn.empty(), "usable files, no password: accepted, no warning");
        check(refusedWith(tls(dir + "/absent.pem", key), "absent.pem"), "a missing certificate file is refused and named");
        check(refusedWith(tls(cert, dir + "/absent.pem"), "absent.pem"), "a missing key file is refused and named");
        check(refusedWith(tls("", key), "TLS certificate file \"\""), "a tls block without a certificate file is refused");
        check(refusedWith(tls(empty, key), "is empty"), "an empty certificate file is refused");
        check(refusedWith(tls(cert, empty), "is empty"), "an empty key file is refused");
        check(refusedWith(tls(subdir, key), "is a directory"), "a certificate file that is a directory is refused as such");
        check(refusedWith(tls(cert, subdir), "is a directory"), "a key file that is a directory is refused as such");
        check(refusedWith(tls(garbage, key), "the TLS library refused"), "a certificate file that is not PEM is refused by the TLS library");
        check(refusedWith(tls(cert, garbage), "the TLS library refused"), "a key file that is not PEM is refused by the TLS library");
        check(refusedWith(tls(cert, other_key), "other-key.pem"), "a key that is not the certificate's is refused and named");
        check(checkTlsFiles(tls(cert, enc_key, std::string(ENCRYPTED_KEY_PASSWORD)), err, warn) && warn.empty(),
              "an encrypted key with its password: accepted, no warning");
        check(refusedWith(tls(cert, enc_key, std::string("wrong")), "configured password"), "an encrypted key with the wrong password is refused");
        check(refusedWith(tls(cert, enc_key), "enc-key.pem"), "an encrypted key without a password is refused");
        check(checkTlsFiles(tls(cert, key, std::string("not-needed")), err, warn) && warn.find("not encrypted") != std::string::npos,
              "a password for a key that is not encrypted: accepted, with a warning");
        check(checkTlsFiles(tls(cert, key), err, warn) && warn.empty(), "the warning does not stay from one call to the next");
    }

    /* caFileProblem(): can this file hold a CA certificate? */
    {
        const std::string no_body = writeFile(dir, "no-body.pem", "-----BEGIN CERTIFICATE-----\n-----END CERTIFICATE-----\n");
        const std::string unterminated = writeFile(dir, "unterminated.pem", std::string(CERTIFICATE_PEM).substr(0, 200));
        const std::string request = writeFile(dir, "request.pem", "-----BEGIN CERTIFICATE REQUEST-----\nMIIBAAAA\n-----END CERTIFICATE REQUEST-----\n");
        const std::string two = writeFile(dir, "two.pem", std::string(CERTIFICATE_PEM) + CERTIFICATE_PEM);
        const std::string text_first = writeFile(dir, "text-first.pem", "Certificate:\n    Data:\n        Version: 3 (0x2)\n" + std::string(CERTIFICATE_PEM));
        std::string crlf_text = CERTIFICATE_PEM;
        for (std::size_t at = crlf_text.find('\n'); at != std::string::npos; at = crlf_text.find('\n', at + 2)) crlf_text.replace(at, 1, "\r\n");
        const std::string crlf = writeFile(dir, "crlf.pem", crlf_text);
        check(caFileProblem(cert).empty(), "a PEM certificate can be a CA file");
        check(caFileProblem(two).empty(), "a file of two certificates can be a CA file");
        check(caFileProblem(text_first).empty(), "text before the certificate does not matter");
        check(caFileProblem(crlf).empty(), "a certificate with CRLF line ends can be a CA file");
        check(caFileProblem(dir + "/absent.pem") == "cannot be read", "a missing file cannot be read");
        check(caFileProblem(subdir) == "is a directory", "a directory is a directory");
        check(caFileProblem(empty) == "holds no certificate in PEM form", "an empty file holds no certificate");
        check(caFileProblem(garbage) == "holds no certificate in PEM form", "text that is not PEM holds no certificate");
        check(caFileProblem(no_body) == "holds no certificate in PEM form", "a certificate block with no body holds no certificate");
        check(caFileProblem(unterminated) == "holds no certificate in PEM form", "a certificate without its end line holds no certificate");
        check(caFileProblem(request) == "holds no certificate in PEM form", "a certificate request is not a certificate");
        check(caFileProblem(key) == "holds no certificate in PEM form", "a private key is not a certificate");
    }

    for (const auto &name : {"cert.pem", "key.pem", "enc-key.pem", "other-key.pem", "empty.pem", "garbage.pem", "no-body.pem", "unterminated.pem",
                             "request.pem", "two.pem", "text-first.pem", "crlf.pem"}) ::unlink((dir + "/" + name).c_str());
    ::rmdir(subdir.c_str());
    ::rmdir(dir.c_str());

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
