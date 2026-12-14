#include "java/JavaNetwork.h"
#include "java/JavaNetworkStream.h"

#if defined(PS2_PLATFORM) && defined(PS2_ENABLE_NETWORK)

#include "java/System.h"
#include "ps2/network/Ps2Network.h"
#include "platform/Log.h"
#include "platform/Mutex.h"
#ifndef PS2_REMOTE_DEBUG
#include "platform/net/ConsoleHttp.h"
#endif

#include <arpa/inet.h>
#include <fcntl.h>
// libcglue socket ioctl (ps2sdkapi.h needs kernel.h first, so declare it here).
extern "C" int _ps2sdk_ioctl(int fd, int request, void *data);
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <delaythread.h>
#include <cerrno>
#include <cstring>
#include <istream>
#include <mutex>
#include <ostream>
#include <streambuf>

#ifdef PS2_REMOTE_DEBUG
// The public ps2ips header exposes only init/deinit, but libps2ips also exports
// these low-level EE-to-IOP socket RPC entry points.
extern "C" {
int ps2ipc_socket(int domain, int type, int protocol);
int ps2ipc_bind(int s, const struct sockaddr *name, int namelen);
int ps2ipc_connect(int s, const struct sockaddr *name, int namelen);
int ps2ipc_recv(int s, void *mem, int len, unsigned int flags);
int ps2ipc_send(int s, const void *data, int len, unsigned int flags);
int ps2ipc_disconnect(int s);
int ps2ipc_ioctl(int s, long cmd, void *argp);
int ps2ipc_getsockopt(int s, int level, int optname, void *optval, socklen_t *optlen);
int ps2ipc_setsockopt(int s, int level, int optname, const void *optval, socklen_t optlen);
}
#endif

#ifdef PS2_WRAP_NETMAN
// WHY: ps2sdk builds lwIP on the EE without receive checksums (tcp_in.o never calls ip_chksum_pseudo,
// so CHECKSUM_CHECK_TCP is 0). A frame damaged on the way from smap.irx is handed to the socket as
// good data. Every Modrinth download on the real PS2 (03-12) died with ssl_read -0x7180 (bad record
// MAC) at a random offset (196 KB .. 1.3 MB), with both ChaCha and AES-GCM: TLS was the only thing
// checking. Verify IPv4 header + TCP checksums here and drop bad packets, so TCP retransmits them.
// Runs on the tcpip thread: no logging in here (the netlog itself sends through lwIP).
namespace
{
struct Ps2PbufView
{
    Ps2PbufView *next;
    void *payload;
    unsigned short tot_len;
    unsigned short len;
};

std::atomic<unsigned> s_ps2BadChecksumDrops{0};

// One's-complement sum of bytes [start, start+count) of the chain, seen as big-endian 16-bit words
// starting at 'start' (even offset from the start of the IP header).
unsigned long ps2ChainSum(const Ps2PbufView *p, unsigned start, unsigned count, unsigned long sum)
{
    unsigned pos = 0;      // offset of p's first byte in the chain
    unsigned index = 0;    // bytes summed so far
    for (; p != nullptr && index < count; pos += p->len, p = p->next)
    {
        if (start >= pos + p->len)
            continue;
        const unsigned char *b = static_cast<const unsigned char *>(p->payload);
        unsigned from = start > pos ? start - pos : 0;
        for (; from < p->len && index < count; ++from, ++index)
            sum += (index & 1u) ? b[from] : static_cast<unsigned long>(b[from]) << 8;
    }
    return index == count ? sum : ~0ul; // ~0: chain shorter than the header says
}

unsigned short ps2Fold(unsigned long sum)
{
    while (sum >> 16)
        sum = (sum & 0xFFFFu) + (sum >> 16);
    return static_cast<unsigned short>(sum);
}

bool ps2PacketChecksumsOk(const Ps2PbufView *p)
{
    if (p == nullptr || p->len < 20)
        return true; // let lwIP reject it
    const unsigned char *ip = static_cast<const unsigned char *>(p->payload);
    if ((ip[0] >> 4) != 4)
        return true;
    const unsigned ihl = (ip[0] & 0x0Fu) * 4u;
    const unsigned ipLen = (static_cast<unsigned>(ip[2]) << 8) | ip[3];
    if (ihl < 20 || ihl > p->len || ipLen < ihl || ipLen > p->tot_len)
        return true;
    if (ps2Fold(ps2ChainSum(p, 0, ihl, 0)) != 0xFFFFu)
        return false;
    const bool fragment = ((ip[6] & 0x3Fu) | ip[7]) != 0; // MF flag or offset
    if (ip[9] != 6 || fragment)
        return true;
    const unsigned tcpLen = ipLen - ihl;
    unsigned long sum = 0;
    for (int k = 12; k < 20; k += 2) // source + destination address
        sum += (static_cast<unsigned long>(ip[k]) << 8) | ip[k + 1];
    sum += 6u + tcpLen;
    sum = ps2ChainSum(p, ihl, tcpLen, sum);
    return sum != ~0ul && ps2Fold(sum) == 0xFFFFu;
}
} // namespace

extern "C" {
struct pbuf;
struct netif;
signed char __real_ip4_input(struct pbuf *p, struct netif *inp);
unsigned char pbuf_free(struct pbuf *p);

signed char __wrap_ip4_input(struct pbuf *p, struct netif *inp)
{
    if (!ps2PacketChecksumsOk(reinterpret_cast<const Ps2PbufView *>(p)))
    {
        s_ps2BadChecksumDrops.fetch_add(1, std::memory_order_relaxed);
        pbuf_free(p);
        return 0; // ERR_OK: the packet is consumed, as ip4_input does with packets it drops
    }
    return __real_ip4_input(p, inp);
}
}
#endif

#ifndef PS2_REMOTE_DEBUG
// Layout of lwIP 2.x memp_desc without MEMP_STATS: size, num, base, tab (free list head).
struct Ps2MempDesc
{
    std::uint16_t size;
    std::uint16_t num;
    std::uint8_t *base;
    void **tab;
};
extern "C" const Ps2MempDesc memp_PBUF_POOL;
extern "C" const Ps2MempDesc memp_PBUF;
extern "C" const Ps2MempDesc memp_TCP_PCB;
extern "C" const Ps2MempDesc memp_TCP_SEG;
extern "C" const Ps2MempDesc memp_NETBUF;
#endif

namespace JavaNetwork
{
namespace
{
#ifdef PS2_REMOTE_DEBUG
constexpr long kIopFionbio = 0x8004667eL; // _IOW('f', 126, unsigned long) on IOP.

// ps2ips copies sockaddr_in verbatim to the IOP. Build dotted IPv4 literals
// with the same byte layout as PS2SDK's IP4_ADDR macro; EE newlib inet_aton()
// does not produce the wire-compatible representation required by this path.
bool parseIopIpv4Literal(const std::string &text, in_addr &address)
{
    std::uint32_t octets[4]{};
    std::size_t cursor = 0;

    for (int index = 0; index < 4; ++index)
    {
        if (cursor >= text.size() || text[cursor] < '0' || text[cursor] > '9')
            return false;

        std::uint32_t value = 0;
        do
        {
            value = value * 10u + static_cast<std::uint32_t>(text[cursor] - '0');
            if (value > 255u)
                return false;
            ++cursor;
        } while (cursor < text.size() && text[cursor] >= '0' && text[cursor] <= '9');

        octets[index] = value;
        if (index < 3)
        {
            if (cursor >= text.size() || text[cursor] != '.')
                return false;
            ++cursor;
        }
    }

    if (cursor != text.size())
        return false;

    address.s_addr = octets[0]
        | (octets[1] << 8)
        | (octets[2] << 16)
        | (octets[3] << 24);
    return true;
}

#else
constexpr int kSocketDontWait = MSG_DONTWAIT;

// Both routes to lwIP's non-blocking flag. libcglue's fcntl(F_SETFL) answered 0 on the real
// console while connect() still blocked (05-12), so FIONBIO goes through the socket ioctl too.
struct Ps2NonBlock
{
    bool ioctlOk;
    bool fcntlOk;
};

Ps2NonBlock ps2SetNonBlocking(int fd, bool on)
{
    int value = on ? 1 : 0;
    Ps2NonBlock result{};
    result.ioctlOk = _ps2sdk_ioctl(fd, FIONBIO, &value) == 0;
    result.fcntlOk = fcntl(fd, F_SETFL, on ? O_NONBLOCK : 0) == 0;
    return result;
}

// 05-12 (real PS2): connect() blocks in ps2ips whatever flag the socket has -- measured 18 s
// to a port the PC firewall drops, with FIONBIO and F_SETFL both accepted. ps2ips runs one
// RPC at a time, so for those 18 s no socket in the game can send or receive: a server-list
// ping to a dead entry froze the 1.12.2 join that started right after it. Since the wait
// cannot be shortened, (1) a host:port whose connect failed slowly is skipped for 5 minutes,
// and (2) connects never overlap: a new one waits for the one in flight.
// Function-local statics: built on first use (no static-init order risk). The R5900 has no
// atomic compare-exchange, so both are kernel-semaphore mutexes.
PlatformMutex &ps2ConnectLock()
{
    static PlatformMutex lock;
    return lock;
}

PlatformMutex &ps2DeadTargetsLock()
{
    static PlatformMutex lock;
    return lock;
}

// 05-12: in MP the world stayed black because recv stopped after ~1.4 KB (one TCP segment)
// while UDP sends still worked. This counts what is left in lwIP's fixed pools (receive
// buffers, TCP connections, segments) to tell pool exhaustion from a stalled driver.

int ps2MempFree(const Ps2MempDesc &desc)
{
    if (desc.tab == nullptr)
        return -1;
    int count = 0;
    void *node = *desc.tab;
    // Bounded: the tcpip thread may change the list while we walk it.
    while (node != nullptr && count <= desc.num)
    {
        ++count;
        node = *static_cast<void **>(node);
    }
    return count;
}

void ps2LogLwipPools(const char *why)
{
    MC_LOG_WARN("network", "[PS2] lwip free (%s): pbufPool=%d/%u pbuf=%d/%u tcpPcb=%d/%u tcpSeg=%d/%u netbuf=%d/%u\n",
                why,
                ps2MempFree(memp_PBUF_POOL), (unsigned)memp_PBUF_POOL.num,
                ps2MempFree(memp_PBUF), (unsigned)memp_PBUF.num,
                ps2MempFree(memp_TCP_PCB), (unsigned)memp_TCP_PCB.num,
                ps2MempFree(memp_TCP_SEG), (unsigned)memp_TCP_SEG.num,
                ps2MempFree(memp_NETBUF), (unsigned)memp_NETBUF.num);
}

struct Ps2DeadTarget
{
    std::uint32_t addr;
    std::uint16_t port;
    long_t untilMs;
};
Ps2DeadTarget s_deadTargets[8] = {};

bool ps2TargetIsDead(const sockaddr_in &target)
{
    std::lock_guard<PlatformMutex> guard(ps2DeadTargetsLock());
    const long_t now = System::currentTimeMillis();
    for (const Ps2DeadTarget &dead : s_deadTargets)
        if (dead.untilMs > now && dead.addr == target.sin_addr.s_addr && dead.port == target.sin_port)
            return true;
    return false;
}

void ps2MarkTargetDead(const sockaddr_in &target)
{
    std::lock_guard<PlatformMutex> guard(ps2DeadTargetsLock());
    Ps2DeadTarget *slot = &s_deadTargets[0];
    for (Ps2DeadTarget &dead : s_deadTargets)
        if (dead.untilMs < slot->untilMs)
            slot = &dead;
    slot->addr = target.sin_addr.s_addr;
    slot->port = target.sin_port;
    // 30 s, not 5 min: on the real PS2 (05-12) a slow failure while the stack was choking
    // marked BOTH live servers dead and the user got "connection refused" for minutes.
    slot->untilMs = System::currentTimeMillis() + 30 * 1000;
}

int ps2GuardedConnect(int fd, const sockaddr_in &target)
{
    const unsigned port = ntohs(target.sin_port);
    if (ps2TargetIsDead(target))
    {
        MC_LOG_WARN("network", "[PS2] connect to port %u skipped: it did not answer a moment ago\n", port);
        errno = EHOSTUNREACH;
        return -1;
    }
    // One connect at a time: a join started while a ping is stuck waits here instead of
    // having its own socket starved by ps2ips.
    std::lock_guard<PlatformMutex> guard(ps2ConnectLock());
    if (ps2TargetIsDead(target))
    {
        errno = EHOSTUNREACH;
        return -1;
    }
    const long_t startMs = System::currentTimeMillis();
    const int rc = ::connect(fd, reinterpret_cast<const sockaddr *>(&target), sizeof(target));
    const int savedErrno = errno;
    const long_t tookMs = System::currentTimeMillis() - startMs;
    MC_LOG_INFO("network", "[PS2] connect() port %u rc=%d errno=%d after %ld ms\n", port, rc,
                rc == 0 ? 0 : savedErrno, (long)tookMs);
    ps2LogLwipPools("after connect");
    if (rc < 0 && savedErrno != EINPROGRESS && savedErrno != EWOULDBLOCK && tookMs > 3000)
        ps2MarkTargetDead(target);
    errno = savedErrno;
    return rc;
}
#endif
class Ps2Socket final : public Socket
{
public:
    ~Ps2Socket() override { releaseSocket(); }

    void setConnectTimeoutMs(int ms) override { connectTimeoutMs = ms > 0 ? ms : kDefaultConnectTimeoutMs; }

    bool connect(const std::string &host, int port) override
    {
        releaseSocket();
        if (port < 1 || port > 65535 || host.empty())
            return false;

        MC_LOG_INFO("network", "[PS2] socket request %s:%d\n", host.c_str(), port);
        McLog::flush();
        if (!Ps2Network::initialize())
        {
            MC_LOG_WARN("network", "[PS2] network initialization not ready\n");
            return false;
        }

        closing.store(false, std::memory_order_release);
        receivedBytes.store(0, std::memory_order_release);
        sentBytes.store(0, std::memory_order_release);
        remoteAddress = host + ":" + std::to_string(port);

        sockaddr_in target{};
#ifdef PS2_REMOTE_DEBUG
        // ps2ips copies this 16-byte sockaddr verbatim to IOP lwIP.
        target.sin_len = static_cast<unsigned char>(sizeof(target));
#endif
        target.sin_family = AF_INET;
        target.sin_port = htons(static_cast<unsigned short>(port));

#ifdef PS2_REMOTE_DEBUG
        if (!parseIopIpv4Literal(host, target.sin_addr))
        {
            hostent *resolved = gethostbyname(host.c_str());
            if (resolved == nullptr || resolved->h_addr_list == nullptr ||
                resolved->h_addr_list[0] == nullptr)
                return false;
            std::memcpy(&target.sin_addr, resolved->h_addr_list[0], sizeof(target.sin_addr));
        }

        return connectRemote(target, host, port);
#else
        if (inet_aton(host.c_str(), &target.sin_addr) == 0)
        {
            hostent *resolved = gethostbyname(host.c_str());
            if (resolved == nullptr || resolved->h_addr_list == nullptr ||
                resolved->h_addr_list[0] == nullptr)
                return false;
            std::memcpy(&target.sin_addr, resolved->h_addr_list[0], sizeof(target.sin_addr));
        }

        const int newFd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (newFd < 0)
            return false;

        // Player movement and interaction packets are small and latency-sensitive.
        // Disable Nagle so lwIP does not deliberately hold them while waiting for
        // another packet to coalesce. Failure is non-fatal on older SDK builds.
        const int noDelay = 1;
        (void)::setsockopt(newFd, IPPROTO_TCP, TCP_NODELAY, &noDelay, sizeof(noDelay));

        fd.store(newFd, std::memory_order_release);

        MC_LOG_INFO("network", "[PS2] TCP connect() fd=%d -> %s:%d\n", newFd, host.c_str(), port);
        McLog::flush();
        if (!connectWithTimeout(newFd, target))
        {
            releaseSocket();
            return false;
        }
        MC_LOG_INFO("network", "[PS2] TCP connected to %s:%d\n", host.c_str(), port);
        McLog::flush();
        return true;
#endif
    }

    int read(char *buffer, int length) override
    {
        if (buffer == nullptr || length <= 0)
            return -1;

        // 05-12 diagnostic (1.12.2 join froze reading a 3-byte frame): says once per
        // wait whether recv keeps answering "would block" while the server has already
        // sent the login burst, i.e. the bytes never reach the EE.
        const long_t waitStartMs = System::currentTimeMillis();
        bool loggedLongWait = false;
        while (!closing.load(std::memory_order_acquire))
        {
            const int socketFd = fd.load(std::memory_order_acquire);
            if (socketFd < 0)
                return -1;
            if (!loggedLongWait && System::currentTimeMillis() - waitStartMs > 3000)
            {
                loggedLongWait = true;
                MC_LOG_WARN("network", "[PS2] recv waiting >3s fd=%d errno=%d received=%u\n", socketFd,
                            errno, (unsigned)receivedBytes.load(std::memory_order_relaxed));
#ifndef PS2_REMOTE_DEBUG
                ps2LogLwipPools("recv waiting");
#endif
            }

#ifdef PS2_REMOTE_DEBUG
            const int count = ps2ipc_recv(socketFd, buffer, length, 0);
#else
            const int count = static_cast<int>(::recv(socketFd, buffer,
                                                      static_cast<std::size_t>(length),
                                                      kSocketDontWait));
#endif
            if (count > 0)
            {
                receivedBytes.fetch_add(static_cast<std::size_t>(count), std::memory_order_relaxed);
                return count;
            }
            if (count == 0)
                return 0;
#ifdef PS2_REMOTE_DEBUG
            // ps2ips does not transport IOP errno for recv(). On a nonblocking
            // socket, a negative result with no pending SO_ERROR is the normal
            // would-block case. A pending asynchronous socket error is fatal.
            const int socketError = remoteSocketError(socketFd);
            if (socketError > 0)
            {
                MC_LOG_WARN("network", "[PS2] ps2ips recv failed fd=%d so_error=%d\n",
                            socketFd, socketError);
                closing.store(true, std::memory_order_release);
                return -1;
            }
#else
            if (errno != EAGAIN && errno != EWOULDBLOCK)
            {
                MC_LOG_WARN("network", "[PS2] recv failed fd=%d count=%d errno=%d received=%u\n", socketFd,
                            count, errno, (unsigned)receivedBytes.load(std::memory_order_relaxed));
                return count;
            }
#endif

            // Keep recv cooperative on real hardware. A blocking recv() otherwise
            // has to be interrupted with shutdown(), which can stall the PS2
            // network stack during disconnect.
            DelayThread(2000);
        }

        return -1;
    }

    bool write(const char *buffer, int length) override
    {
        if (buffer == nullptr)
            return false;
        if (length <= 0)
            return true;

        std::lock_guard<PlatformMutex> guard(writeLock);
        int offset = 0;
        while (offset < length)
        {
            const int socketFd = fd.load(std::memory_order_acquire);
            if (socketFd < 0 || closing.load(std::memory_order_acquire))
                return false;
#ifdef PS2_REMOTE_DEBUG
            const int count = ps2ipc_send(socketFd, buffer + offset, length - offset, 0);
#else
            const int count = static_cast<int>(::send(socketFd, buffer + offset,
                                                      static_cast<std::size_t>(length - offset),
                                                      kSocketDontWait));
#endif
            if (count > 0)
            {
                sentBytes.fetch_add(static_cast<std::size_t>(count), std::memory_order_relaxed);
                offset += count;
                continue;
            }
#ifdef PS2_REMOTE_DEBUG
            if (count < 0)
            {
                const int socketError = remoteSocketError(socketFd);
                if (socketError > 0)
                {
                    MC_LOG_WARN("network", "[PS2] ps2ips send failed fd=%d so_error=%d\n",
                                socketFd, socketError);
                    closing.store(true, std::memory_order_release);
                    return false;
                }
                DelayThread(2000);
                continue;
            }
#else
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            {
                DelayThread(2000);
                continue;
            }
#endif
            return false;
        }
        return true;
    }

    bool flush() override
    {
        return fd.load(std::memory_order_acquire) >= 0 &&
               !closing.load(std::memory_order_acquire);
    }

    void interruptRead() override
    {
        // read() polls cooperatively, so marking the socket as closing is enough
        // to wake the reader without a synchronous lwIP shutdown() call.
        closing.store(true, std::memory_order_release);
    }

    void close() override
    {
        // The NetworkManager joins the read/write threads before destroying this
        // socket. Avoid shutdown() here: on real PS2 hardware it can stall the
        // EE/IOP networking path at the exact moment the user disconnects.
        closing.store(true, std::memory_order_release);
    }

    std::string getRemoteSocketAddress() const override { return remoteAddress; }
    std::size_t getReceivedByteCount() const override { return receivedBytes.load(std::memory_order_relaxed); }
    std::size_t getSentByteCount() const override { return sentBytes.load(std::memory_order_relaxed); }

private:
    // WHY: a blocking lwIP connect to a dead host (PC firewall drops the SYN) waits for every SYN
    // retry, ~20 s. The server-list ping runs on the main thread on PS2, so pressing Refresh with a
    // dead server froze the game (real PS2, 03-12). Non-blocking connect + select caps the wait.
    static constexpr int kDefaultConnectTimeoutMs = 5000;
    int connectTimeoutMs = kDefaultConnectTimeoutMs;

#ifndef PS2_REMOTE_DEBUG
    bool connectWithTimeout(int socketFd, const sockaddr_in &target)
    {
        // Real PS2 03-12: fcntl(F_GETFL) failed on libcglue sockets, so this fell back to the blocking
        // connect (19 s per try, measured). 05-12: F_SETFL "succeeded" but the connect still blocked
        // (a server-list ping to a dead port stayed in connect() for minutes and then returned
        // errno 113, starving the 1.12.2 join behind it). F_SETFL returning 0 does not mean lwIP on
        // the IOP got the flag, so send FIONBIO through the socket ioctl as well.
        const Ps2NonBlock mode = ps2SetNonBlocking(socketFd, true);
        const bool nonBlocking = mode.ioctlOk || mode.fcntlOk;
        static bool s_loggedMode = false;
        if (!s_loggedMode)
        {
            s_loggedMode = true;
            MC_LOG_INFO("network", "[PS2] non-blocking connect ioctl=%d fcntl=%d\n", mode.ioctlOk ? 1 : 0,
                        mode.fcntlOk ? 1 : 0);
        }
        if (!nonBlocking)
        {
            // Old behaviour if the stack refuses non-blocking mode.
            if (ps2GuardedConnect(socketFd, target) < 0)
            {
                MC_LOG_WARN("network", "[PS2] TCP blocking connect failed errno=%d\n", errno);
                return false;
            }
            return true;
        }

        bool ok = false;
        const int connectRc = ps2GuardedConnect(socketFd, target);
        if (connectRc == 0)
            ok = true;
        else if (errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EALREADY)
        {
            const long_t deadline = System::currentTimeMillis() + connectTimeoutMs;
            for (;;)
            {
                fd_set writeSet;
                FD_ZERO(&writeSet);
                FD_SET(socketFd, &writeSet);
                timeval tv{};
                tv.tv_usec = 100 * 1000;
                const int ready = select(socketFd + 1, nullptr, &writeSet, nullptr, &tv);
                if (ready > 0)
                {
                    int socketError = 0;
                    socklen_t length = sizeof(socketError);
                    if (getsockopt(socketFd, SOL_SOCKET, SO_ERROR, &socketError, &length) == 0 && socketError == 0)
                        ok = true;
                    else
                        MC_LOG_WARN("network", "[PS2] TCP connect failed so_error=%d\n", socketError);
                    break;
                }
                if (ready < 0 && errno != EINTR)
                {
                    MC_LOG_WARN("network", "[PS2] TCP connect select failed errno=%d\n", errno);
                    break;
                }
                if (System::currentTimeMillis() >= deadline)
                {
                    MC_LOG_WARN("network", "[PS2] TCP connect timed out after %d ms\n", connectTimeoutMs);
                    break;
                }
            }
        }
        else
            MC_LOG_WARN("network", "[PS2] TCP connect failed errno=%d\n", errno);

        // Back to blocking: the rest of the socket code already passes MSG_DONTWAIT where it needs to.
        (void)ps2SetNonBlocking(socketFd, false);
        return ok;
    }
#endif

#ifdef PS2_REMOTE_DEBUG
    static int remoteSocketError(int socketFd)
    {
        int socketError = 0;
        socklen_t length = sizeof(socketError);
        return ps2ipc_getsockopt(socketFd, SOL_SOCKET, SO_ERROR, &socketError, &length) < 0
            ? -1
            : socketError;
    }

    bool connectRemote(const sockaddr_in &target, const std::string &host, int port)
    {
        // Keep the IOP descriptor itself. libcglue wraps it in a separate EE fd
        // and collapses negative ps2ips results to ENFILE, losing the socket's
        // actual RPC state and error information.
        const int newFd = ps2ipc_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (newFd < 0)
        {
            MC_LOG_WARN("network", "[PS2] ps2ips socket RPC failed\n");
            return false;
        }

        fd.store(newFd, std::memory_order_release);

        // The ps2link-owned PS2IP-NM stack is already configured on sm0. Bind
        // this fresh client PCB to that known local address before connect() so
        // lwIP does not have to infer the source interface from an unbound PCB.
        // This is intentionally remote-debug-only; normal builds keep the
        // application-owned ps2ip stack and its ordinary auto-bind behavior.
        std::uint32_t localAddressNetworkOrder = 0;
        if (!Ps2Network::localAddressNetworkOrder(localAddressNetworkOrder))
        {
            MC_LOG_WARN("network", "[PS2] ps2ips shared local address unavailable; cannot bind fd=%d\n",
                        newFd);
            releaseSocket();
            return false;
        }

        sockaddr_in local{};
        local.sin_len = static_cast<unsigned char>(sizeof(local));
        local.sin_family = AF_INET;
        local.sin_port = 0; // Let lwIP choose an ephemeral source port.
        local.sin_addr.s_addr = localAddressNetworkOrder;

        const int bindResult = ps2ipc_bind(
            newFd, reinterpret_cast<const sockaddr *>(&local), sizeof(local));
        if (bindResult < 0)
        {
            MC_LOG_WARN("network", "[PS2] ps2ips bind failed fd=%d result=%d\n",
                        newFd, bindResult);
            releaseSocket();
            return false;
        }

        // The ps2link-owned PS2IP-NM stack requires the handshake while the
        // socket is blocking. Enabling FIONBIO before connect() returns without
        // emitting a SYN on hardware, so switch only established sockets to
        // nonblocking mode for the Java stream implementation.
        const int connectResult = ps2ipc_connect(
            newFd, reinterpret_cast<const sockaddr *>(&target), sizeof(target));
        if (connectResult < 0)
        {
            const int socketError = remoteSocketError(newFd);
            MC_LOG_WARN("network",
                        "[PS2] ps2ips blocking connect failed fd=%d result=%d so_error=%d\n",
                        newFd, connectResult, socketError);
            releaseSocket();
            return false;
        }

        int nonBlocking = 1;
        if (ps2ipc_ioctl(newFd, kIopFionbio, &nonBlocking) < 0)
        {
            MC_LOG_WARN("network",
                        "[PS2] ps2ips FIONBIO failed after connect fd=%d\n", newFd);
            releaseSocket();
            return false;
        }

        return finishRemoteConnect(newFd, host, port);
    }

    bool finishRemoteConnect(int socketFd, const std::string &host, int port)
    {
        const int noDelay = 1;
        if (ps2ipc_setsockopt(socketFd, IPPROTO_TCP, TCP_NODELAY,
                              &noDelay, sizeof(noDelay)) < 0)
            MC_LOG_DEBUG("network", "[PS2] ps2ips TCP_NODELAY unavailable fd=%d\n", socketFd);

        MC_LOG_INFO("network", "[PS2] TCP connected to %s:%d via ps2ips fd=%d\n",
                    host.c_str(), port, socketFd);
        McLog::flush();
        return true;
    }
#endif

    void releaseSocket()
    {
        closing.store(true, std::memory_order_release);
        const int socketFd = fd.exchange(-1, std::memory_order_acq_rel);
        if (socketFd < 0)
            return;
#ifdef PS2_REMOTE_DEBUG
        (void)ps2ipc_disconnect(socketFd);
#else
        ::close(socketFd);
#endif
    }

    std::atomic<int> fd{-1};
    std::atomic_bool closing{true};
    std::atomic<std::size_t> receivedBytes{0};
    std::atomic<std::size_t> sentBytes{0};
    PlatformMutex writeLock;
    std::string remoteAddress;
};

class SocketInputBuffer final : public std::streambuf
{
public:
    explicit SocketInputBuffer(Socket &value) : socket(value) { setg(buffer, buffer, buffer); }

protected:
    int_type underflow() override
    {
        if (gptr() < egptr())
            return traits_type::to_int_type(*gptr());
        const int count = socket.read(buffer, sizeof(buffer));
        if (count <= 0)
            return traits_type::eof();
        setg(buffer, buffer, buffer + count);
        return traits_type::to_int_type(*gptr());
    }

private:
    Socket &socket;
    char buffer[1024];
};

class SocketOutputBuffer final : public std::streambuf
{
public:
    explicit SocketOutputBuffer(Socket &value) : socket(value) { setp(buffer, buffer + sizeof(buffer)); }
    ~SocketOutputBuffer() override { sync(); }

protected:
    std::streamsize xsputn(const char *data, std::streamsize length) override
    {
        std::streamsize written = 0;
        while (written < length)
        {
            std::streamsize space = epptr() - pptr();
            if (space == 0)
            {
                if (!flushBuffer())
                    return written;
                space = epptr() - pptr();
            }
            const std::streamsize remaining = length - written;
            const std::streamsize count = remaining < space ? remaining : space;
            std::memcpy(pptr(), data + written, static_cast<std::size_t>(count));
            pbump(static_cast<int>(count));
            written += count;
        }
        return written;
    }

    int_type overflow(int_type value) override
    {
        if (traits_type::eq_int_type(value, traits_type::eof()))
            return traits_type::not_eof(value);
        if (!flushBuffer())
            return traits_type::eof();
        *pptr() = traits_type::to_char_type(value);
        pbump(1);
        return value;
    }

    int sync() override
    {
        return flushBuffer() && socket.flush() ? 0 : -1;
    }

private:
    bool flushBuffer()
    {
        const std::streamsize count = pptr() - pbase();
        if (count > 0 && !socket.write(pbase(), static_cast<int>(count)))
            return false;
        pbump(-static_cast<int>(count));
        return true;
    }

    Socket &socket;
    // Large enough to coalesce packet headers/body writes, small enough to keep
    // two network streams cheap in the PS2's 32 MB main RAM.
    char buffer[4096];
};

class SocketInputStream final : public std::istream
{
public:
    explicit SocketInputStream(Socket &socket) : std::istream(nullptr), buffer(socket) { rdbuf(&buffer); }
private:
    SocketInputBuffer buffer;
};

class SocketOutputStream final : public std::ostream
{
public:
    explicit SocketOutputStream(Socket &socket) : std::ostream(nullptr), buffer(socket) { rdbuf(&buffer); }
private:
    SocketOutputBuffer buffer;
};
}

std::unique_ptr<Socket> createSocket() { return std::make_unique<Ps2Socket>(); }
std::unique_ptr<UdpSocket> createUdpSocket() { return nullptr; }
std::unique_ptr<std::istream> createInputStream(Socket &socket) { return std::make_unique<SocketInputStream>(socket); }
std::unique_ptr<std::ostream> createOutputStream(Socket &socket) { return std::make_unique<SocketOutputStream>(socket); }

#ifdef PS2_REMOTE_DEBUG
// Under PS2_REMOTE_DEBUG (ps2ips RPC sockets), keep HTTP/HTTPS disabled so we
// never add another RPC workload next to ps2link.
HttpResult httpGetUrl(const std::string &, std::vector<unsigned char> &outData,
                      int *outStatusCode, std::size_t, int)
{
    outData.clear();
    if (outStatusCode != nullptr)
        *outStatusCode = 0;
    return HttpResult::NoConnection;
}
HttpResult httpGetStream(const std::string &, HttpStreamSink &, int *outStatusCode, const HttpStreamOptions &)
{
    if (outStatusCode != nullptr)
        *outStatusCode = -1;
    return HttpResult::NoConnection;
}
HttpResult httpGetToMemory(const std::string &, std::vector<unsigned char> &out, std::size_t,
                           int *outStatusCode, const HttpStreamOptions &)
{
    out.clear();
    if (outStatusCode != nullptr)
        *outStatusCode = -1;
    return HttpResult::NoConnection;
}
bool readUrl(const std::string &, std::vector<unsigned char> &) { return false; }
int getResponseCode(const std::string &) { return -1; }
bool postUrl(const std::string &, const std::string &, const std::string &,
             std::vector<unsigned char> &) { return false; }
#else
namespace
{
// Non-blocking EE lwIP/ps2ip TCP ops for ConsoleHttp + ConsoleTls.
// Mirrors erluza AuthBackend_PS2.cpp & Ps2Socket: gethostbyname_r for
// thread-safe DNS, blocking connect on worker thread, ALWAYS MSG_DONTWAIT
// polling with DelayThread(2000) for send/recv, and close() without shutdown().
intptr_t ps2TcpConnect(const char *host, int port, int, const char *&outError)
{
    if (host == nullptr || host[0] == '\0' || port < 1 || port > 65535)
    {
        outError = "invalid host/port";
        return -1;
    }
    if (!Ps2Network::initialize())
    {
        outError = "ps2 network not ready";
        return -1;
    }

    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(static_cast<unsigned short>(port));

    if (inet_aton(host, &target.sin_addr) == 0)
    {
        struct hostent he{};
        struct hostent *resolved = nullptr;
        char dnsBuf[512];
        int hErr = 0;
        if (gethostbyname_r(host, &he, dnsBuf, sizeof(dnsBuf), &resolved, &hErr) != 0 ||
            resolved == nullptr || resolved->h_addr_list == nullptr || resolved->h_addr_list[0] == nullptr)
        {
            outError = "dns failed";
            return -1;
        }
        std::memcpy(&target.sin_addr, resolved->h_addr_list[0], sizeof(target.sin_addr));
    }

    const int fd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0)
    {
        outError = "socket failed";
        return -1;
    }

    const int noDelay = 1;
    (void)::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &noDelay, sizeof(noDelay));

    // 05-12 (real PS2): a blocking connect() is one ps2ipc_connect RPC, and that RPC holds
    // Ps2IopLock for as long as it blocks -- ~19 s to an unreachable host (skins, HTTPS).
    // For those 19 s nothing else could talk to the IOP: the 1.12.2 join stopped reading
    // (the server dropped us at exactly 19 s, twice), the UDP log froze mid-line and the
    // music thread could not feed audsrv, which kept looping its last piece. Same
    // non-blocking connect + short select() slices as Socket::connectWithTimeout, so the
    // lock is free between slices, capped at 5 s.
    const Ps2NonBlock mode = ps2SetNonBlocking(fd, true);
    const bool nonBlocking = mode.ioctlOk || mode.fcntlOk;
    bool ok = false;
    if (ps2GuardedConnect(fd, target) == 0)
        ok = true;
    else if (nonBlocking && (errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EALREADY))
    {
        const long_t deadline = System::currentTimeMillis() + 5000;
        while (System::currentTimeMillis() < deadline)
        {
            fd_set writeSet;
            FD_ZERO(&writeSet);
            FD_SET(fd, &writeSet);
            timeval tv{};
            tv.tv_usec = 100 * 1000;
            const int ready = select(fd + 1, nullptr, &writeSet, nullptr, &tv);
            if (ready > 0)
            {
                int socketError = 0;
                socklen_t length = sizeof(socketError);
                ok = getsockopt(fd, SOL_SOCKET, SO_ERROR, &socketError, &length) == 0 && socketError == 0;
                break;
            }
            if (ready < 0 && errno != EINTR)
                break;
        }
    }
    if (!ok)
    {
        ::close(fd);
        outError = "tcp connect failed";
        MC_LOG_WARN("network", "[PS2] https connect to %s:%d failed (errno=%d)\n", host, port, errno);
        return -1;
    }
    // Back to blocking; ConsoleHttp/ConsoleTls already pass MSG_DONTWAIT.
    if (nonBlocking)
        (void)ps2SetNonBlocking(fd, false);
    return static_cast<intptr_t>(fd);
}

// WHY: errno may not be per-thread on the PS2 newlib/libcglue build, and the downloader runs next to
// the verifier and the main thread. A Modrinth download died after 32 KB on the real PS2 (03-12) with
// no reason logged. When errno is not a "try again" code, ask the socket itself (SO_ERROR): if it
// reports no error, the socket simply had nothing yet, so keep waiting instead of failing.
bool ps2SocketWouldBlock(int fd, int err)
{
    if (err == EAGAIN || err == EWOULDBLOCK || err == EINTR)
        return true;
    int soError = 0;
    socklen_t len = sizeof(soError);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soError, &len) == 0 && soError == 0)
        return true;
    MC_LOG_WARN("network", "[PS2] socket fd=%d error errno=%d so_error=%d\n", fd, err, soError);
    return false;
}

int ps2TcpSendTimeout(intptr_t handle, const char *data, int length, int timeoutMs)
{
    const int fd = static_cast<int>(handle);
    if (fd < 0 || data == nullptr || length <= 0)
        return -1;
    const long_t deadline = System::currentTimeMillis() + (timeoutMs > 0 ? timeoutMs : 8000);
    for (;;)
    {
        const int n = static_cast<int>(::send(fd, data, static_cast<std::size_t>(length), MSG_DONTWAIT));
        if (n > 0)
            return n;
        if (n < 0 && ps2SocketWouldBlock(fd, errno))
        {
            if (System::currentTimeMillis() >= deadline)
            {
                MC_LOG_WARN("network", "[PS2] send timeout fd=%d after %d ms\n", fd, timeoutMs);
                return -1;
            }
            DelayThread(2000);
            continue;
        }
        return -1;
    }
}

int ps2TcpRecvTimeout(intptr_t handle, char *buffer, int length, int timeoutMs)
{
    const int fd = static_cast<int>(handle);
    if (fd < 0 || buffer == nullptr || length <= 0)
        return -1;
    const long_t deadline = System::currentTimeMillis() + (timeoutMs > 0 ? timeoutMs : 8000);
    for (;;)
    {
        const int n = static_cast<int>(::recv(fd, buffer, static_cast<std::size_t>(length), MSG_DONTWAIT));
        if (n > 0)
            return n;
        if (n == 0)
        {
            MC_LOG_WARN("network", "[PS2] recv fd=%d: peer closed\n", fd);
            return 0;
        }
        if (ps2SocketWouldBlock(fd, errno))
        {
            if (System::currentTimeMillis() >= deadline)
            {
                MC_LOG_WARN("network", "[PS2] recv timeout fd=%d after %d ms\n", fd, timeoutMs);
                return -1;
            }
            DelayThread(2000);
            continue;
        }
        return -1;
    }
}

void ps2TcpClose(intptr_t handle)
{
    const int fd = static_cast<int>(handle);
#ifdef PS2_WRAP_NETMAN
    static unsigned s_reportedDrops = 0;
    const unsigned drops = s_ps2BadChecksumDrops.load(std::memory_order_relaxed);
    if (drops != s_reportedDrops)
    {
        s_reportedDrops = drops;
        MC_LOG_WARN("network", "[PS2] dropped %u damaged packets so far (bad IP/TCP checksum)\n", drops);
    }
#endif
    if (fd >= 0)
        ::close(fd);
}

const ConsoleHttp::TcpOps &ps2TcpOps()
{
    static const ConsoleHttp::TcpOps ops = {
        -1,
        ps2TcpConnect,
        ps2TcpSendTimeout,
        ps2TcpRecvTimeout,
        ps2TcpClose,
        "OptiCraft-PS2/1.0 (texture packs; PS2)"
    };
    return ops;
}
} // namespace

HttpResult httpGetUrl(const std::string &url, std::vector<unsigned char> &outData,
                      int *outStatusCode, std::size_t maxBytes, int timeoutMs)
{
    return ConsoleHttp::httpGetUrl(ps2TcpOps(), url, outData, outStatusCode, maxBytes, timeoutMs);
}

HttpResult httpGetStream(const std::string &url, HttpStreamSink &sink, int *outStatusCode,
                         const HttpStreamOptions &options)
{
    return ConsoleHttp::httpGetStream(ps2TcpOps(), url, sink, outStatusCode, options);
}

HttpResult httpGetToMemory(const std::string &url, std::vector<unsigned char> &out, std::size_t maxBytes,
                           int *outStatusCode, const HttpStreamOptions &options)
{
    return ConsoleHttp::httpGetToMemory(ps2TcpOps(), url, out, maxBytes, outStatusCode, options);
}

// WHY: these stay stubbed on PS2 even with HTTPS. Turning them on enabled skin threads per player
// (ThreadDownloadImage, joined on the main thread), joinserver, the snooper and ThreadDownloadResources;
// with a blocking lwIP connect that froze the game when leaving a world or with no cable. Only the
// texture-pack downloader and the skin search use HTTPS on PS2 (httpGetUrl/httpGetStream).
bool readUrl(const std::string &, std::vector<unsigned char> &) { return false; }
int getResponseCode(const std::string &) { return -1; }
bool postUrl(const std::string &, const std::string &, const std::string &,
             std::vector<unsigned char> &) { return false; }
#endif
}

#if defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS && !defined(NO_NETWORK) && !defined(PS2_REMOTE_DEBUG)
namespace ConsoleHttp
{
bool platformAuthSupported()
{
    return true;
}

JavaNetwork::HttpResult platformAuthRequest(const Request &request, Response &response)
{
    return httpRequest(JavaNetwork::ps2TcpOps(), request, response);
}
} // namespace ConsoleHttp
#endif

#endif
