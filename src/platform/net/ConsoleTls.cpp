#include "platform/net/ConsoleTls.h"

#include <cstdio>
#include <cstring>

#ifndef PLATFORM_CONSOLE_TLS
#define PLATFORM_CONSOLE_TLS 0
#endif

#if PLATFORM_CONSOLE_TLS

#include "java/System.h"
#include "platform/Mutex.h"
#include "platform/Log.h"

#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/error.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"

#include <atomic>
#include <mutex>
#include <vector>

namespace
{
PlatformMutex &stateLock()
{
    static PlatformMutex mutex;
    return mutex;
}

PlatformMutex &rngLock()
{
    static PlatformMutex mutex;
    return mutex;
}

bool s_ready = false;
int s_sessions = 0;
int s_strictSessions = 0;
bool s_shutdownPending = false;
std::atomic<unsigned int> s_shutdownEpoch{0};
mbedtls_entropy_context s_entropy;
mbedtls_ctr_drbg_context s_drbg;
mbedtls_ssl_config s_relaxedConfig;

bool s_strictReady = false;
const char *s_cachedCaPem = nullptr;
std::size_t s_cachedCaPemLen = 0;
mbedtls_x509_crt s_caChain;
mbedtls_ssl_config s_strictConfig;

int lockedRandom(void *context, unsigned char *output, size_t length)
{
    std::lock_guard<PlatformMutex> guard(rngLock());
    return mbedtls_ctr_drbg_random(context, output, length);
}

void writeError(char *error, int errorSize, const char *prefix, int mbedCode)
{
    if (error == nullptr || errorSize <= 0)
        return;
    char text[96];
    mbedtls_strerror(mbedCode, text, sizeof(text));
    std::snprintf(error, static_cast<std::size_t>(errorSize), "%s: %s", prefix, text);
    error[errorSize - 1] = '\0';
}

// Caller holds stateLock().
void freeStrictLocked()
{
    if (!s_strictReady)
        return;
    mbedtls_ssl_config_free(&s_strictConfig);
    mbedtls_x509_crt_free(&s_caChain);
    s_strictReady = false;
    s_cachedCaPem = nullptr;
    s_cachedCaPemLen = 0;
}

// Caller holds stateLock().
void freeSharedLocked()
{
    freeStrictLocked();
    if (!s_ready)
        return;
    mbedtls_ssl_config_free(&s_relaxedConfig);
    mbedtls_ctr_drbg_free(&s_drbg);
    mbedtls_entropy_free(&s_entropy);
    s_ready = false;
    s_shutdownPending = false;
}

bool acquireConfig(ConsoleTls::VerifyMode verify,
                   const char *caPem, std::size_t caPemLen,
                   mbedtls_ssl_config *&outConfig,
                   char *error, int errorSize)
{
    outConfig = nullptr;
    std::lock_guard<PlatformMutex> guard(stateLock());

    if (!s_ready)
    {
        mbedtls_entropy_init(&s_entropy);
        mbedtls_ctr_drbg_init(&s_drbg);
        mbedtls_ssl_config_init(&s_relaxedConfig);
        static const unsigned char kPersonal[] = "OptiCraftConsoleTls";
        int ret = mbedtls_ctr_drbg_seed(&s_drbg, mbedtls_entropy_func, &s_entropy,
                                        kPersonal, sizeof(kPersonal));
        if (ret == 0)
        {
            ret = mbedtls_ssl_config_defaults(&s_relaxedConfig,
                                              MBEDTLS_SSL_IS_CLIENT,
                                              MBEDTLS_SSL_TRANSPORT_STREAM,
                                              MBEDTLS_SSL_PRESET_DEFAULT);
        }
        if (ret == 0)
        {
            mbedtls_ssl_conf_authmode(&s_relaxedConfig, MBEDTLS_SSL_VERIFY_NONE);
            mbedtls_ssl_conf_rng(&s_relaxedConfig, lockedRandom, &s_drbg);
            s_ready = true;
        }
        else
        {
            writeError(error, errorSize, "tls init", ret);
            mbedtls_ssl_config_free(&s_relaxedConfig);
            mbedtls_ctr_drbg_free(&s_drbg);
            mbedtls_entropy_free(&s_entropy);
            return false;
        }
    }

    if (verify == ConsoleTls::VerifyMode::StrictCa)
    {
        constexpr std::size_t kMaxCaPemBytes = 512 * 1024;
        if (caPem == nullptr || caPemLen == 0 || caPemLen > kMaxCaPemBytes)
        {
            if (error != nullptr && errorSize > 0)
            {
                std::snprintf(error, static_cast<std::size_t>(errorSize), "tls ca: invalid bundle");
                error[errorSize - 1] = '\0';
            }
            return false;
        }
        if (!s_strictReady || s_cachedCaPem != caPem || s_cachedCaPemLen != caPemLen)
        {
            if (s_strictSessions > 0)
            {
                if (error != nullptr && errorSize > 0)
                {
                    std::snprintf(error, static_cast<std::size_t>(errorSize), "tls ca: strict session active");
                    error[errorSize - 1] = '\0';
                }
                return false;
            }
            freeStrictLocked();
            mbedtls_x509_crt_init(&s_caChain);
            mbedtls_ssl_config_init(&s_strictConfig);
            // Copy PEM into a NUL-terminated buffer so mbedtls_x509_crt_parse never
            // reads past caPem[caPemLen - 1] if the caller passed a non-terminated slice.
            const bool hasNul = caPem[caPemLen - 1] == '\0';
            std::vector<unsigned char> pemCopy(hasNul ? caPemLen : caPemLen + 1, 0);
            std::memcpy(pemCopy.data(), caPem, caPemLen);
            int ret = mbedtls_x509_crt_parse(&s_caChain, pemCopy.data(), pemCopy.size());
            if (ret >= 0)
            {
                ret = mbedtls_ssl_config_defaults(&s_strictConfig,
                                                  MBEDTLS_SSL_IS_CLIENT,
                                                  MBEDTLS_SSL_TRANSPORT_STREAM,
                                                  MBEDTLS_SSL_PRESET_DEFAULT);
            }
            if (ret == 0)
            {
                mbedtls_ssl_conf_authmode(&s_strictConfig, MBEDTLS_SSL_VERIFY_REQUIRED);
                mbedtls_ssl_conf_ca_chain(&s_strictConfig, &s_caChain, nullptr);
                mbedtls_ssl_conf_rng(&s_strictConfig, lockedRandom, &s_drbg);
                s_strictReady = true;
                s_cachedCaPem = caPem;
                s_cachedCaPemLen = caPemLen;
            }
            else
            {
                writeError(error, errorSize, "tls ca", ret);
                mbedtls_ssl_config_free(&s_strictConfig);
                mbedtls_x509_crt_free(&s_caChain);
                return false;
            }
        }
        outConfig = &s_strictConfig;
        ++s_strictSessions;
    }
    else
    {
        outConfig = &s_relaxedConfig;
    }

    ++s_sessions;
    return true;
}

void sessionEnded(bool isStrict)
{
    std::lock_guard<PlatformMutex> guard(stateLock());
    if (isStrict && s_strictSessions > 0)
        --s_strictSessions;
    if (s_sessions > 0)
        --s_sessions;
    if (s_sessions == 0 && s_shutdownPending)
        freeSharedLocked();
}
} // namespace

namespace ConsoleTls
{
struct Session
{
    BioOps bio;
    int timeoutMs;
    bool isStrict = false;
    mbedtls_ssl_context ssl;
};

namespace
{
int bioSend(void *context, const unsigned char *data, size_t length)
{
    Session *s = static_cast<Session *>(context);
    if (s == nullptr || s->bio.send == nullptr)
        return MBEDTLS_ERR_NET_SEND_FAILED;
    const int sent = s->bio.send(s->bio.ctx, reinterpret_cast<const char *>(data),
                                 static_cast<int>(length), s->timeoutMs);
    return sent <= 0 ? MBEDTLS_ERR_NET_SEND_FAILED : sent;
}

int bioRecv(void *context, unsigned char *data, size_t length)
{
    Session *s = static_cast<Session *>(context);
    if (s == nullptr || s->bio.recv == nullptr)
        return MBEDTLS_ERR_NET_RECV_FAILED;
    const int got = s->bio.recv(s->bio.ctx, reinterpret_cast<char *>(data),
                                static_cast<int>(length), s->timeoutMs);
    if (got == 0)
        return MBEDTLS_ERR_NET_CONN_RESET;
    return got < 0 ? MBEDTLS_ERR_NET_RECV_FAILED : got;
}
} // namespace

Session *open(const BioOps &bio, const char *host, int timeoutMs,
              char *error, int errorSize,
              VerifyMode verify, const char *caPem, std::size_t caPemLen)
{
    if (error != nullptr && errorSize > 0)
        error[0] = '\0';
    if (bio.send == nullptr || bio.recv == nullptr || host == nullptr || host[0] == '\0')
        return nullptr;

    mbedtls_ssl_config *config = nullptr;
    if (!acquireConfig(verify, caPem, caPemLen, config, error, errorSize))
        return nullptr;

    Session *s = new Session();
    s->bio = bio;
    s->timeoutMs = timeoutMs > 0 ? timeoutMs : 8000;
    s->isStrict = (verify == VerifyMode::StrictCa);
    mbedtls_ssl_init(&s->ssl);

    int ret = mbedtls_ssl_setup(&s->ssl, config);
    if (ret == 0)
        ret = mbedtls_ssl_set_hostname(&s->ssl, host);
    if (ret == 0)
    {
        mbedtls_ssl_set_bio(&s->ssl, s, bioSend, bioRecv, nullptr);
        const long_t startMs = System::currentTimeMillis();
        do
        {
            ret = mbedtls_ssl_handshake(&s->ssl);
            if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE)
                break;
        } while ((System::currentTimeMillis() - startMs) < static_cast<long_t>(s->timeoutMs));
    }

    if (ret != 0)
    {
        if (error != nullptr && errorSize > 0)
        {
            char text[96];
            mbedtls_strerror(ret, text, sizeof(text));
            std::snprintf(error, static_cast<std::size_t>(errorSize),
                          "tls handshake %s: %s", host, text);
            error[errorSize - 1] = '\0';
        }
        const bool wasStrict = s->isStrict;
        mbedtls_ssl_free(&s->ssl);
        delete s;
        sessionEnded(wasStrict);
        return nullptr;
    }
    // Which suite the server picked, to tie a bad-MAC failure to a cipher.
    MC_LOG_INFO("tls", "%s: %s\n", host, mbedtls_ssl_get_ciphersuite(&s->ssl));
    return s;
}

int send(Session *session, const char *data, int length, int timeoutMs)
{
    if (session == nullptr || data == nullptr || length < 0)
        return -1;
    if (timeoutMs > 0)
        session->timeoutMs = timeoutMs;
    int total = 0;
    while (total < length)
    {
        const int ret = mbedtls_ssl_write(&session->ssl,
                                          reinterpret_cast<const unsigned char *>(data + total),
                                          static_cast<size_t>(length - total));
        if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE)
            continue;
        if (ret <= 0)
            return -1;
        total += ret;
    }
    return total;
}

int recv(Session *session, char *buffer, int length, int timeoutMs)
{
    if (session == nullptr || buffer == nullptr || length <= 0)
        return -1;
    if (timeoutMs > 0)
        session->timeoutMs = timeoutMs;
    for (;;)
    {
        const int ret = mbedtls_ssl_read(&session->ssl,
                                         reinterpret_cast<unsigned char *>(buffer),
                                         static_cast<size_t>(length));
        if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE)
            continue;
        if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || ret == MBEDTLS_ERR_NET_CONN_RESET)
            return 0;
        if (ret < 0)
        {
            // Logged so a cut download says why (mbedTLS code, e.g. -0x4C = recv failed).
            MC_LOG_WARN("tls", "ssl_read failed -0x%04X\n", static_cast<unsigned>(-ret));
            return -1;
        }
        return ret;
    }
}

void close(Session *session)
{
    if (session == nullptr)
        return;
    const bool wasStrict = session->isStrict;
    mbedtls_ssl_close_notify(&session->ssl);
    mbedtls_ssl_free(&session->ssl);
    delete session;
    sessionEnded(wasStrict);
}

void shutdown()
{
    s_shutdownEpoch.fetch_add(1, std::memory_order_acq_rel);
    std::lock_guard<PlatformMutex> guard(stateLock());
    if (s_sessions == 0)
        freeSharedLocked();
    else
        s_shutdownPending = true;
}

unsigned int shutdownEpoch()
{
    return s_shutdownEpoch.load(std::memory_order_acquire);
}
} // namespace ConsoleTls

#else // !PLATFORM_CONSOLE_TLS

namespace ConsoleTls
{
struct Session {};

Session *open(const BioOps &, const char *, int, char *error, int errorSize,
              VerifyMode, const char *, std::size_t)
{
    if (error != nullptr && errorSize > 0)
        error[0] = '\0';
    return nullptr;
}

int send(Session *, const char *, int, int) { return -1; }
int recv(Session *, char *, int, int) { return -1; }
void close(Session *) {}
void shutdown() {}
unsigned int shutdownEpoch() { return 0; }
} // namespace ConsoleTls

#endif // PLATFORM_CONSOLE_TLS
