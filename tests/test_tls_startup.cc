/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: start-up with unusable TLS settings, test of the daemon
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Starts the real open5gs-mbsfd (its path is the first argument) with a configuration read by the real start-up path, and watches whether it
 * stays up. TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces", and the clause says nothing of what a server does when its TLS settings
 * cannot be used; that the MBSF is refused at start whenever one of them cannot (a tls block of mbsaf.server, mbsf.tlsCaFile) is this
 * implementation's choice, the one the MBSTF makes for its servers too. It holds also when another server of mbsaf.server has no tls block and
 * could run: a server whose files are unusable is a mistake of the configuration, not an address to leave unserved. A configuration without a tls
 * block, and one whose files are usable, keep the daemon running. A password for a private key that is not encrypted is warned about and does not
 * stop it. The certificates and keys exist for this test alone. */

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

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

static std::string g_dir;

static std::string writeFile(const std::string &name, const std::string &text)
{
    const std::string path = g_dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

static std::string readFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

/* A port that nothing listens on at the moment. */
static unsigned freePort()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a{};
    a.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    bind(fd, reinterpret_cast<struct sockaddr *>(&a), sizeof(a));
    socklen_t len = sizeof(a);
    getsockname(fd, reinterpret_cast<struct sockaddr *>(&a), &len);
    close(fd);
    return ntohs(a.sin_port);
}

struct Tls { std::string pem, key, password; };

static std::string tlsBlock(const Tls &tls)
{
    if (tls.pem.empty() && tls.key.empty() && tls.password.empty()) return "      tls: {}\n";
    std::string text = "      tls:\n";
    if (!tls.pem.empty()) text += "        pem: " + tls.pem + "\n";
    if (!tls.key.empty()) text += "        key: " + tls.key + "\n";
    if (!tls.password.empty()) text += "        password: " + tls.password + "\n";
    return text;
}

struct Settings {
    const Tls *first = nullptr;        /* mbsaf.server at 127.0.0.1, with this tls block; cleartext when null */
    const Tls *second = nullptr;       /* mbsaf.server at 127.0.0.2, the same */
    std::string caFile;                /* mbsf.tlsCaFile when not empty */
};

static std::string configuration(const Settings &s)
{
    const std::string sbi_port = std::to_string(freePort());
    std::string y =
        "logger:\n  level: info\n"
        "global:\n  max:\n    ue: 128\n"
        "mbsf:\n"
        "  sbi:\n    server:\n      - address: 127.0.0.1\n        port: " + sbi_port + "\n"
        "    client:\n      nrf:\n        - uri: http://127.0.0.1:" + std::to_string(freePort()) + "\n"
        "  mbsUserServices:\n    - addr: 127.0.0.1\n      port: " + sbi_port + "\n"
        "  mbsUserDataIngestSession:\n    - addr: 127.0.0.1\n      port: " + sbi_port + "\n";
    y += "  userServiceAnnouncement:\n    docRoot: " + g_dir + "/docroot\n";
    if (!s.caFile.empty()) y += "  tlsCaFile: " + s.caFile + "\n";
    y += "mbsaf:\n  server:\n";
    y += "    - addr: 127.0.0.1\n      port: " + std::to_string(freePort()) + "\n" + (s.first ? tlsBlock(*s.first) : std::string());
    y += "    - addr: 127.0.0.2\n      port: " + std::to_string(freePort()) + "\n" + (s.second ? tlsBlock(*s.second) : std::string());
    return y;
}

struct Outcome {
    bool stopped;        /* the daemon ended by itself within the deadline */
    int status;          /* its exit status when it did; -1 when it was killed by a signal */
    std::string log;
};

/* Run the daemon on a configuration and watch it for \p seconds. */
static Outcome run(const std::string &daemon, const std::string &config_text, int seconds)
{
    const std::string config = writeFile("mbsf.yaml", config_text);
    const std::string log = g_dir + "/mbsf.log";
    const pid_t pid = fork();
    if (pid == 0) {
        const int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        dup2(fd, 1);
        dup2(fd, 2);
        execl(daemon.c_str(), daemon.c_str(), "-c", config.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    Outcome outcome{false, 0, std::string()};
    const auto begin = std::chrono::steady_clock::now();
    int status = 0;
    while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds)) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            outcome.stopped = true;
            outcome.status = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (!outcome.stopped) {
        kill(pid, SIGTERM);
        for (int i = 0; i < 100 && waitpid(pid, &status, WNOHANG) != pid; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (waitpid(pid, &status, WNOHANG) == 0) { kill(pid, SIGKILL); waitpid(pid, &status, 0); }
    }
    outcome.log = readFile(log);
    return outcome;
}

static const int REFUSE_SECONDS = 15;   /* a daemon that is going to refuse does so in the first seconds */
static const int STAY_SECONDS = 4;      /* a daemon that is not has been running this long */

/* The daemon has to stop by itself, with a non-zero status, and say which setting and which file it could not use. */
static void refused(const std::string &daemon, const std::string &name, const Settings &settings, const std::vector<std::string> &mentions)
{
    const Outcome o = run(daemon, configuration(settings), REFUSE_SECONDS);
    bool ok = o.stopped && o.status != 0;
    for (const auto &text : mentions) ok = ok && o.log.find(text) != std::string::npos;
    if (!ok) std::printf("      stopped=%d status=%d; log excerpt: %s\n", o.stopped, o.status,
                         o.log.substr(o.log.size() > 600 ? o.log.size() - 600 : 0).c_str());
    check(ok, name + ": the daemon stops at start and names the setting");
}

/* The daemon has to be still running after STAY_SECONDS, and say \p warning when one is given. */
static void stays(const std::string &daemon, const std::string &name, const Settings &settings, const std::string &warning = std::string())
{
    const Outcome o = run(daemon, configuration(settings), STAY_SECONDS);
    bool ok = !o.stopped;
    if (!warning.empty()) ok = ok && o.log.find(warning) != std::string::npos;
    if (!ok) std::printf("      stopped=%d status=%d; log excerpt: %s\n", o.stopped, o.status,
                         o.log.substr(o.log.size() > 600 ? o.log.size() - 600 : 0).c_str());
    check(ok, name + (warning.empty() ? ": the daemon keeps running" : ": the daemon keeps running and warns"));
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    const std::string daemon(argv[1]);
    char dir[] = "/tmp/mbsf-tls-startup-XXXXXX";
    if (!mkdtemp(dir)) { std::printf("mkdtemp failed\n"); return 2; }
    g_dir = dir;

    const std::string cert = writeFile("cert.pem", CERTIFICATE_PEM);
    const std::string key = writeFile("key.pem", KEY_PEM);
    const std::string enc_key = writeFile("enc.key", ENCRYPTED_KEY_PEM);
    const std::string other_key = writeFile("other.key", OTHER_KEY_PEM);
    const std::string garbage = writeFile("garbage.pem", "this is not a PEM file\n");
    const std::string empty = writeFile("empty.pem", "");
    const std::string missing = g_dir + "/nonexistent.pem";
    const std::string directory = g_dir + "/a-directory";
    mkdir(directory.c_str(), 0700);

    /* Controls: nothing here may stop the daemon. */
    {
        const Settings plain;
        stays(daemon, "no tls block anywhere", plain);
        const Tls good{cert, key, ""};
        Settings both; both.first = &good; both.second = &good;
        stays(daemon, "tls blocks with usable files, for both servers", both);
        Settings mixed; mixed.first = &good;
        stays(daemon, "one server with TLS and one without", mixed);
        const Tls encrypted{cert, enc_key, ENCRYPTED_KEY_PASSWORD};
        Settings enc; enc.first = &encrypted; enc.second = &encrypted;
        stays(daemon, "an encrypted key with its password", enc);
        Settings ca; ca.caFile = cert;
        stays(daemon, "mbsf.tlsCaFile with a PEM certificate", ca);
        const Tls unneeded{cert, key, "not-needed"};
        Settings pw; pw.first = &unneeded;
        stays(daemon, "a password for an unencrypted key", pw, "which is not encrypted");
    }

    /* Each fault in the tls block of the first server, with the second server cleartext and able to run, and in the tls block of both. */
    struct Bad { const char *what; Tls tls; const char *mention; };
    const Bad bad[] = {
        {"certificate file missing", {missing, key, ""}, "nonexistent.pem"},
        {"private key file missing", {cert, missing, ""}, "nonexistent.pem"},
        {"certificate file empty", {empty, key, ""}, "empty.pem"},
        {"certificate file not PEM", {garbage, key, ""}, "garbage.pem"},
        {"private key file not PEM", {cert, garbage, ""}, "garbage.pem"},
        {"certificate file is a directory", {directory, key, ""}, "is a directory"},
        {"private key file is a directory", {cert, directory, ""}, "is a directory"},
        {"private key is not the certificate's", {cert, other_key, ""}, "other.key"},
        {"encrypted key with the wrong password", {cert, enc_key, "wrong"}, "enc.key"},
        {"encrypted key without a password", {cert, enc_key, ""}, "enc.key"},
        {"tls block without files", {"", "", ""}, "TLS"},
    };
    for (const auto &b : bad) {
        Settings one; one.first = &b.tls;
        refused(daemon, std::string("mbsaf.server with ") + b.what + ", another server cleartext", one, {"mbsaf.server", b.mention});
        Settings all; all.first = &b.tls; all.second = &b.tls;
        refused(daemon, std::string("both mbsaf.server with ") + b.what, all, {"mbsaf.server", b.mention});
    }

    /* mbsf.tlsCaFile. */
    {
        const std::string truncated = writeFile("truncated.pem", std::string(CERTIFICATE_PEM).substr(0, 100));
        const std::string no_body = writeFile("no-body.pem", "-----BEGIN CERTIFICATE-----\n-----END CERTIFICATE-----\n");
        const std::string key_as_ca = writeFile("key-as-ca.pem", KEY_PEM);
        const struct { const char *what; std::string file; const char *mention; } cas[] = {
            {"a missing file", missing, "cannot be read"},
            {"a directory", directory, "is a directory"},
            {"an empty file", empty, "holds no certificate"},
            {"text that is not PEM", garbage, "holds no certificate"},
            {"a truncated certificate", truncated, "holds no certificate"},
            {"a certificate block with no body", no_body, "holds no certificate"},
            {"a private key", key_as_ca, "holds no certificate"},
        };
        for (const auto &c : cas) {
            Settings s; s.caFile = c.file;
            refused(daemon, std::string("mbsf.tlsCaFile is ") + c.what, s, {"mbsf.tlsCaFile", c.mention});
        }
    }

    std::filesystem::remove_all(g_dir);
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
