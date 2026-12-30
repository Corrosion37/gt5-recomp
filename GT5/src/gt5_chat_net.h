// gt5_chat_net.h - [chat] one encrypted connection to a server (TLS 1.2 or later, its certificate checked), for gt5_chat.cpp.
// Windows: its own TLS (Schannel, secur32.dll). Linux: the system's OpenSSL (libssl 3 or 1.1), looked for when it is wanted.
// GT5_CHAT_TEST (linux/test_chat_link.cpp only): takes a certificate nobody has signed when asked to. GT5_CHAT_OPENSSL: OpenSSL on Windows too.
#pragma once

#if defined(_WIN32) && !defined(GT5_CHAT_OPENSSL)
#define GT5_CHAT_SCHANNEL 1
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#ifdef GT5_CHAT_SCHANNEL
#define SECURITY_WIN32
#include <security.h>
#include <schannel.h>
#endif
#else
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <string>
#include <vector>

#ifdef GT5_CHAT_TEST
extern int chat_test_port;
extern std::atomic<double> chat_test_ahead;                             // seconds the clock is ahead
extern bool chat_test_any;
extern const char* chat_test_libssl;
#endif

namespace chat {

class Link {
public:
    ~Link() { close(); }
    bool any_certificate = false;                                         // GT5_CHAT_TEST only
    const char* why() const { return why_; }                              // what went wrong, for the log

    // Connects and says hello; at most about 10 seconds a step.
    bool open(const char* host, int port)
    {
        close();
        if (!dial(host, port)) { close(); return false; }
        if (!hello(host)) { close(); return false; }
        return true;
    }

    // Everything of s is on its way: true.
    bool write(const std::string& s);
    // More text into out, waiting for ms at most. 1 there is some, 0 none yet, -1 the connection is over.
    int read(std::string& out, int ms);
    void close();

private:
#ifdef _WIN32
    using sock = SOCKET;
    static constexpr sock kNone = INVALID_SOCKET;
    static bool busy() { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
    using sock = int;
    static constexpr sock kNone = -1;
    static bool busy() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
#endif
    sock s_ = kNone;
    char why_[120] = "";

    bool fail(const char* what, long code = 0)
    {
        if (code) snprintf(why_, sizeof why_, "%s (0x%lX)", what, (unsigned long)code);
        else snprintf(why_, sizeof why_, "%s", what);
        return false;
    }

    // Is there something to read (or room to write) within ms? The socket never waits by itself.
    bool wait(bool to_write, int ms)
    {
#ifdef _WIN32
        WSAPOLLFD p = {s_, (SHORT)(to_write ? POLLOUT : POLLIN), 0};
        return WSAPoll(&p, 1, ms) > 0;
#else
        pollfd p = {s_, (short)(to_write ? POLLOUT : POLLIN), 0};
        return poll(&p, 1, ms) > 0;
#endif
    }

    bool dial(const char* host, int port)
    {
#ifdef _WIN32
        static const bool up = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
        if (!up) return fail("no network");
#endif
        addrinfo want, *list = nullptr;
        memset(&want, 0, sizeof want);
        want.ai_family = AF_UNSPEC;
        want.ai_socktype = SOCK_STREAM;
        char service[16];
        snprintf(service, sizeof service, "%d", port);
        if (getaddrinfo(host, service, &want, &list) != 0 || !list) return fail("the server's address wasn't found");
        for (addrinfo* a = list; a && s_ == kNone; a = a->ai_next) {
            s_ = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (s_ == kNone) continue;
#ifdef _WIN32
            u_long on = 1;
            ioctlsocket(s_, FIONBIO, &on);
            const bool going = ::connect(s_, a->ai_addr, (int)a->ai_addrlen) == 0 || busy();
#else
            fcntl(s_, F_SETFL, fcntl(s_, F_GETFL, 0) | O_NONBLOCK);
            fcntl(s_, F_SETFD, FD_CLOEXEC);
            const bool going = ::connect(s_, a->ai_addr, a->ai_addrlen) == 0 || errno == EINPROGRESS;
#endif
            int err = 1;
#ifdef _WIN32
            int n = sizeof err;
#else
            socklen_t n = sizeof err;
#endif
            if (!going || !wait(true, 8000) || getsockopt(s_, SOL_SOCKET, SO_ERROR, (char*)&err, &n) != 0 || err) shut();
        }
        freeaddrinfo(list);
        return s_ != kNone || fail("the server doesn't answer");
    }

    void shut()
    {
        if (s_ == kNone) return;
#ifdef _WIN32
        closesocket(s_);
#else
        ::close(s_);
#endif
        s_ = kNone;
    }

    // All of it, plain, within ten seconds.
    bool put(const char* p, size_t n)
    {
        while (n) {
#ifdef _WIN32
            const int k = ::send(s_, p, (int)n, 0);
#else
            const int k = (int)::send(s_, p, n, MSG_NOSIGNAL);
#endif
            if (k > 0) { p += k; n -= (size_t)k; continue; }
            if (!busy() || !wait(true, 10000)) return false;
        }
        return true;
    }

    // What has come, plain, at the end of in_. 1, 0 (nothing within ms), -1.
    int take(int ms)
    {
        if (!wait(false, ms)) return 0;
        const size_t was = in_.size();
        in_.resize(was + 16384);
        const int k = (int)::recv(s_, in_.data() + was, 16384, 0);
        in_.resize(was + (k > 0 ? (size_t)k : 0));
        return k > 0 ? 1 : k < 0 && busy() ? 0 : -1;
    }

    std::vector<char> in_;                                                // come and not yet looked at (still encrypted)
    bool hello(const char* host);

#ifdef GT5_CHAT_SCHANNEL
    CredHandle cred_{};
    CtxtHandle ctx_{};
    bool have_cred_ = false, have_ctx_ = false;
    SecPkgContext_StreamSizes size_{};
    static SecurityFunctionTableW* sec()
    {
        static SecurityFunctionTableW* const t = [] {
            const HMODULE m = LoadLibraryExW(L"secur32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            const auto f = m ? (INIT_SECURITY_INTERFACE_W)(void*)GetProcAddress(m, "InitSecurityInterfaceW") : nullptr;
            return f ? f() : nullptr;
        }();
        return t;
    }
#else
    // OpenSSL's own functions, as much of them as this needs. The types are opaque.
    struct Ssl {
        void* (*TLS_client_method)();
        void* (*SSL_CTX_new)(const void*);
        void (*SSL_CTX_free)(void*);
        long (*SSL_CTX_ctrl)(void*, int, long, void*);
        int (*SSL_CTX_set_default_verify_paths)(void*);
        void (*SSL_CTX_set_verify)(void*, int, void*);
        void* (*SSL_new)(void*);
        void (*SSL_free)(void*);
        long (*SSL_ctrl)(void*, int, long, void*);
        int (*SSL_set1_host)(void*, const char*);
        int (*SSL_set_fd)(void*, int);
        int (*SSL_connect)(void*);
        int (*SSL_read)(void*, void*, int);
        int (*SSL_write)(void*, const void*, int);
        int (*SSL_get_error)(const void*, int);
        int (*SSL_shutdown)(void*);
        long (*SSL_get_verify_result)(const void*);
        bool ok;
    };
    static const Ssl& lib()
    {
        static const Ssl s = [] {
            Ssl f{};
#ifdef _WIN32
            const HMODULE m = LoadLibraryA(chat_test_libssl);             // tests only
            const auto get = [m](const char* n) { return m ? (void*)GetProcAddress(m, n) : nullptr; };
#else
            void* m = nullptr;
            for (const char* n : {"libssl.so.3", "libssl.so.1.1", "libssl.so"}) if (!m) m = dlopen(n, RTLD_NOW | RTLD_LOCAL);
            const auto get = [m](const char* n) { return m ? dlsym(m, n) : nullptr; };
#endif
            f.ok = true;
#define GT5_CHAT_GET(x) { void* const p = get(#x); f.ok = f.ok && p; memcpy((void*)&f.x, &p, sizeof p); }
            GT5_CHAT_GET(TLS_client_method) GT5_CHAT_GET(SSL_CTX_new) GT5_CHAT_GET(SSL_CTX_free) GT5_CHAT_GET(SSL_CTX_ctrl)
            GT5_CHAT_GET(SSL_CTX_set_default_verify_paths) GT5_CHAT_GET(SSL_CTX_set_verify) GT5_CHAT_GET(SSL_new) GT5_CHAT_GET(SSL_free)
            GT5_CHAT_GET(SSL_ctrl) GT5_CHAT_GET(SSL_set1_host) GT5_CHAT_GET(SSL_set_fd) GT5_CHAT_GET(SSL_connect) GT5_CHAT_GET(SSL_read)
            GT5_CHAT_GET(SSL_write) GT5_CHAT_GET(SSL_get_error) GT5_CHAT_GET(SSL_shutdown) GT5_CHAT_GET(SSL_get_verify_result)
#undef GT5_CHAT_GET
            return f;
        }();
        return s;
    }
    void *ctx_ = nullptr, *ssl_ = nullptr;
    // 1: go on; 0: nothing within ms; -1: over. r: what the call gave.
    int again(int r, int ms)
    {
        const int e = lib().SSL_get_error(ssl_, r);
        if (e == 2) return wait(false, ms) ? 1 : 0;                       // SSL_ERROR_WANT_READ
        if (e == 3) return wait(true, ms) ? 1 : 0;                        // SSL_ERROR_WANT_WRITE
        return -1;
    }
#endif
};

#ifdef GT5_CHAT_SCHANNEL

inline bool Link::hello(const char* host)
{
    SecurityFunctionTableW* const f = sec();
    if (!f) return fail("no secur32.dll");
    SCHANNEL_CRED c;
    memset(&c, 0, sizeof c);
    c.dwVersion = SCHANNEL_CRED_VERSION;
    c.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
    c.dwFlags = SCH_USE_STRONG_CRYPTO | SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_AUTO_CRED_VALIDATION;
#ifdef GT5_CHAT_TEST
    if (any_certificate) c.dwFlags = SCH_USE_STRONG_CRYPTO | SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_SERVERNAME_CHECK;
#endif
    wchar_t pack[] = UNISP_NAME_W;
    TimeStamp ts;
    SECURITY_STATUS r = f->AcquireCredentialsHandleW(nullptr, pack, SECPKG_CRED_OUTBOUND, nullptr, &c, nullptr, nullptr, &cred_, &ts);
    if (r != SEC_E_OK) return fail("no TLS 1.2", r);
    have_cred_ = true;
    std::wstring name;
    for (const char* p = host; *p; p++) name += (wchar_t)(unsigned char)*p;
    const ULONG ask = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
    bool first = true, more = false;
    for (int turn = 0; turn < 40; turn++) {
        if (!first && (in_.empty() || more)) {
            const int k = take(10000);
            if (k <= 0) return fail(k ? "the server hung up" : "the server went silent");
            more = false;
        }
        SecBuffer ib[2] = {{(ULONG)in_.size(), SECBUFFER_TOKEN, in_.data()}, {0, SECBUFFER_EMPTY, nullptr}};
        SecBuffer ob[1] = {{0, SECBUFFER_TOKEN, nullptr}};
        SecBufferDesc id = {SECBUFFER_VERSION, 2, ib}, od = {SECBUFFER_VERSION, 1, ob};
        ULONG got = 0;
        r = f->InitializeSecurityContextW(&cred_, first ? nullptr : &ctx_, name.data(), ask, 0, 0, first ? nullptr : &id, 0, &ctx_, &od, &got, &ts);
        if (r == SEC_E_OK || r == SEC_I_CONTINUE_NEEDED) have_ctx_ = true;
        if (ob[0].pvBuffer) {
            const bool sent = !ob[0].cbBuffer || r < 0 || put((const char*)ob[0].pvBuffer, ob[0].cbBuffer);
            f->FreeContextBuffer(ob[0].pvBuffer);
            if (!sent) return fail("the server hung up");
        }
        if (r == SEC_E_INCOMPLETE_MESSAGE) { more = true; continue; }
        if (r != SEC_E_OK && r != SEC_I_CONTINUE_NEEDED)
            return fail(r == SEC_E_UNTRUSTED_ROOT || r == SEC_E_WRONG_PRINCIPAL || r == SEC_E_CERT_EXPIRED || r == SEC_E_CERT_UNKNOWN
                            ? "the server's certificate isn't a good one" : "no encrypted connection", r);
        if (!first) {                                                     // what it didn't use stays
            const size_t rest = ib[1].BufferType == SECBUFFER_EXTRA ? ib[1].cbBuffer : 0;
            in_.erase(in_.begin(), in_.end() - (ptrdiff_t)rest);
        }
        first = false;
        if (r == SEC_E_OK) {
            r = f->QueryContextAttributesW(&ctx_, SECPKG_ATTR_STREAM_SIZES, &size_);
            return r == SEC_E_OK || fail("no encrypted connection", r);
        }
    }
    return fail("no end to the server's hello");
}

inline bool Link::write(const std::string& s)
{
    if (s_ == kNone || !have_ctx_) return false;
    for (size_t at = 0; at < s.size();) {
        const size_t n = s.size() - at < size_.cbMaximumMessage ? s.size() - at : size_.cbMaximumMessage;
        std::vector<char> b(size_.cbHeader + n + size_.cbTrailer);
        memcpy(b.data() + size_.cbHeader, s.data() + at, n);
        SecBuffer v[4] = {{size_.cbHeader, SECBUFFER_STREAM_HEADER, b.data()}, {(ULONG)n, SECBUFFER_DATA, b.data() + size_.cbHeader},
                          {size_.cbTrailer, SECBUFFER_STREAM_TRAILER, b.data() + size_.cbHeader + n}, {0, SECBUFFER_EMPTY, nullptr}};
        SecBufferDesc d = {SECBUFFER_VERSION, 4, v};
        if (sec()->EncryptMessage(&ctx_, 0, &d, 0) != SEC_E_OK) return false;
        if (!put(b.data(), v[0].cbBuffer + v[1].cbBuffer + v[2].cbBuffer)) return false;
        at += n;
    }
    return true;
}

inline int Link::read(std::string& out, int ms)
{
    if (s_ == kNone || !have_ctx_) return -1;
    bool some = false;
    for (;;) {
        if (!in_.empty()) {
            SecBuffer v[4] = {{(ULONG)in_.size(), SECBUFFER_DATA, in_.data()}, {0, SECBUFFER_EMPTY, nullptr}, {0, SECBUFFER_EMPTY, nullptr},
                              {0, SECBUFFER_EMPTY, nullptr}};
            SecBufferDesc d = {SECBUFFER_VERSION, 4, v};
            const SECURITY_STATUS r = sec()->DecryptMessage(&ctx_, &d, 0, nullptr);
            if (r == SEC_E_OK) {
                size_t rest = 0;
                for (const SecBuffer& b : v) {
                    if (b.BufferType == SECBUFFER_DATA && b.cbBuffer) { out.append((const char*)b.pvBuffer, b.cbBuffer); some = true; }
                    if (b.BufferType == SECBUFFER_EXTRA) rest = b.cbBuffer;
                }
                in_.erase(in_.begin(), in_.end() - (ptrdiff_t)rest);
                continue;
            }
            if (r != SEC_E_INCOMPLETE_MESSAGE) {
                fail(r == SEC_I_CONTEXT_EXPIRED ? "the server hung up" : "the encrypted connection broke", r == SEC_I_CONTEXT_EXPIRED ? 0 : r);
                return some ? 1 : -1;
            }
        }
        if (some) return 1;
        const int k = take(ms);
        if (k < 0) fail("the server hung up");
        if (k <= 0) return k;
        ms = 1000;                                                        // the rest of a piece that has begun
    }
}

inline void Link::close()
{
    if (have_ctx_) sec()->DeleteSecurityContext(&ctx_);
    if (have_cred_) sec()->FreeCredentialsHandle(&cred_);
    have_ctx_ = have_cred_ = false;
    in_.clear();
    shut();
}

#else

inline bool Link::hello(const char* host)
{
    const Ssl& f = lib();
    if (!f.ok) return fail("no OpenSSL (libssl) on this system");
    ctx_ = f.SSL_CTX_new(f.TLS_client_method());
    if (!ctx_) return fail("no TLS");
    f.SSL_CTX_ctrl(ctx_, 123, 0x0303, nullptr);                           // SSL_CTRL_SET_MIN_PROTO_VERSION: TLS 1.2
    f.SSL_CTX_set_default_verify_paths(ctx_);
    int verify = 1;                                                       // SSL_VERIFY_PEER
#ifdef GT5_CHAT_TEST
    if (any_certificate) verify = 0;
#endif
    f.SSL_CTX_set_verify(ctx_, verify, nullptr);
    ssl_ = f.SSL_new(ctx_);
    if (!ssl_) return fail("no TLS");
    f.SSL_ctrl(ssl_, 55, 0, (void*)host);                                 // SSL_CTRL_SET_TLSEXT_HOSTNAME
    if (!f.SSL_set1_host(ssl_, host) || !f.SSL_set_fd(ssl_, (int)s_)) return fail("no TLS");
    for (int turn = 0; turn < 40; turn++) {
        const int r = f.SSL_connect(ssl_);
        if (r == 1) return true;
        const int k = again(r, 10000);
        if (k > 0) continue;
        const long v = verify ? f.SSL_get_verify_result(ssl_) : 0;
        return v ? fail("the server's certificate isn't a good one", v) : fail(k ? "no encrypted connection" : "the server went silent");
    }
    return fail("no end to the server's hello");
}

inline bool Link::write(const std::string& s)
{
    if (!ssl_) return false;
    for (size_t at = 0; at < s.size();) {
        const int r = lib().SSL_write(ssl_, s.data() + at, (int)(s.size() - at));
        if (r > 0) { at += (size_t)r; continue; }
        if (again(r, 10000) <= 0) return false;
    }
    return true;
}

inline int Link::read(std::string& out, int ms)
{
    if (!ssl_) return -1;
    char b[4096];
    for (;;) {
        const int r = lib().SSL_read(ssl_, b, sizeof b);
        if (r > 0) { out.append(b, (size_t)r); return 1; }
        const int k = again(r, ms);
        if (k < 0) fail("the server hung up");
        if (k <= 0) return k;
    }
}

inline void Link::close()
{
    if (ssl_) lib().SSL_free(ssl_);
    if (ctx_) lib().SSL_CTX_free(ctx_);
    ssl_ = ctx_ = nullptr;
    in_.clear();
    shut();
}

#endif

}  // namespace chat
