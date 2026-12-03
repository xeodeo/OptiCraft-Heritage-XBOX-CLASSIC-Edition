#pragma once

#include <cstddef>

// Shared console TLS 1.2 client over Mbed TLS 3.6.2 (Original Xbox + PS2).
//
// Two verification modes:
//   - VerifyMode::Relaxed: encrypted + SNI, no CA chain (0 KB CA RAM), for
//     public asset downloads (Modrinth texture packs, player skins).
//   - VerifyMode::StrictCa: encrypted + SNI + MBEDTLS_SSL_VERIFY_REQUIRED against
//     a caller-provided PEM CA bundle (parsed lazily and freed on shutdown()),
//     for account/auth channels carrying tokens.
//
// Blocking calls: run from a worker thread, never the render thread.
namespace ConsoleTls
{
struct Session;

enum class VerifyMode
{
    Relaxed,
    StrictCa
};

struct BioOps
{
    void *ctx = nullptr;
    // > 0 bytes sent, <= 0 error or timeout.
    int (*send)(void *ctx, const char *data, int length, int timeoutMs) = nullptr;
    // > 0 bytes read, 0 peer closed, < 0 error or timeout.
    int (*recv)(void *ctx, char *buffer, int length, int timeoutMs) = nullptr;
};

// Runs the TLS 1.2 handshake. Returns nullptr on failure (`error` gets a short reason).
// The underlying socket/BIO remains owned by the caller.
Session *open(const BioOps &bio, const char *host, int timeoutMs,
              char *error, int errorSize,
              VerifyMode verify = VerifyMode::Relaxed,
              const char *caPem = nullptr, std::size_t caPemLen = 0);

// > 0 bytes written, < 0 error. Sends until everything is written or it fails.
int send(Session *session, const char *data, int length, int timeoutMs);

// > 0 bytes read, 0 peer closed, < 0 error or timeout.
int recv(Session *session, char *buffer, int length, int timeoutMs);

void close(Session *session);

// Frees all shared TLS state (DRBG, entropy, configs, cached CA chain) so it
// costs 0 bytes of heap during gameplay. If a session is still active, frees
// automatically when the last session closes.
void shutdown();

// Monotonic counter incremented on every shutdown() call so late workers that
// started before shutdown() can release TLS state again when they unwind.
unsigned int shutdownEpoch();
}
