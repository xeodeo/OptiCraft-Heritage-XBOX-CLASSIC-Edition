#ifdef XBOX_PLATFORM
#include "xbox/system/XboxTls.h"

#ifndef NO_NETWORK

#include "platform/net/ConsoleTls.h"
#include "xbox/XboxXtl.h"
#include "xbox/system/XboxNetwork.h"

#include <intrin.h>

// Entropy for mbedTLS (MBEDTLS_ENTROPY_HARDWARE_ALT): XNet hardware random
// mixed with the Pentium III cycle counter, kept inside the XDK TU so
// ConsoleTls.cpp stays free of XDK headers.
extern "C" int mbedtls_hardware_poll(void *, unsigned char *output, size_t length, size_t *produced)
{
    XNetRandom(output, static_cast<UINT>(length));
    for (size_t i = 0; i < length; ++i)
        output[i] ^= static_cast<unsigned char>(__rdtsc() >> ((i & 3) * 2));
    *produced = length;
    return 0;
}

namespace XboxTls
{
struct Session
{
    intptr_t socket;
    ConsoleTls::Session *inner;
};

namespace
{
int xboxBioSend(void *ctx, const char *data, int length, int timeoutMs)
{
    Session *s = static_cast<Session *>(ctx);
    return XboxNetwork::tcpSendTimeout(s->socket, data, length, timeoutMs);
}

int xboxBioRecv(void *ctx, char *buffer, int length, int timeoutMs)
{
    Session *s = static_cast<Session *>(ctx);
    return XboxNetwork::tcpRecvTimeout(s->socket, buffer, length, timeoutMs);
}
} // namespace

Session *open(intptr_t socket, const char *host, int timeoutMs, char *error, int errorSize)
{
    Session *s = new Session{ socket, nullptr };
    ConsoleTls::BioOps bio{};
    bio.ctx = s;
    bio.send = xboxBioSend;
    bio.recv = xboxBioRecv;
    s->inner = ConsoleTls::open(bio, host, timeoutMs, error, errorSize, ConsoleTls::VerifyMode::Relaxed);
    if (s->inner == nullptr)
    {
        delete s;
        return nullptr;
    }
    return s;
}

int send(Session *session, const char *data, int length, int timeoutMs)
{
    return session != nullptr ? ConsoleTls::send(session->inner, data, length, timeoutMs) : -1;
}

int recv(Session *session, char *buffer, int length, int timeoutMs)
{
    return session != nullptr ? ConsoleTls::recv(session->inner, buffer, length, timeoutMs) : -1;
}

void close(Session *session)
{
    if (session == nullptr)
        return;
    ConsoleTls::close(session->inner);
    delete session;
}

void shutdown()
{
    ConsoleTls::shutdown();
}
} // namespace XboxTls

#else // NO_NETWORK

namespace XboxTls
{
struct Session {};
Session *open(intptr_t, const char *, int, char *error, int errorSize)
{
    if (error != nullptr && errorSize > 0)
        error[0] = 0;
    return nullptr;
}
int send(Session *, const char *, int, int) { return -1; }
int recv(Session *, char *, int, int) { return -1; }
void close(Session *) {}
void shutdown() {}
}

#endif // NO_NETWORK
#endif // XBOX_PLATFORM
