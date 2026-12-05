#ifdef PS2_PLATFORM

// One lock for every IOP call made through fio (all file I/O: newlib/libcglue
// open/read/dread... end up here) and audsrv.
//
// Why: on real hardware the music thread (fio reads + audsrv feed every few ms)
// running next to the main thread's resource scan (fio dopen/dread) froze the
// console (wLaunchELF/USB, OPL APPS) or died with "TLB load exception
// BadVAddr 0x10" inside ps2sdk's SIF RPC end handler, on client _fio_cd with
// a NULL packet (ps2link, 02-12-2026; see buzon-xbox 151). PCSX2 never shows
// it. ps2sdk's fio and audsrv each lock themselves, but not against each
// other, and the failure only appears with both threads talking to the IOP at
// once. Serialising them here removes the overlap without touching ps2sdk.
//
// Linked with -Wl,--wrap=<fn> (cmake/ps2.cmake): every reference to fn,
// including those inside libcglue and audsrv's callers, goes to __wrap_fn.

#include <audsrv.h>
#include <libkbd.h>
#include <libmc.h>
#include <libmouse.h>
#include <loadfile.h>
#include <kernel.h>

namespace
{
int s_sema = -1;
volatile int s_owner = -1;
int s_depth = 0;

void lockIop()
{
    if (s_sema < 0)
    {
        // First IOP call happens on the main thread before any worker exists.
        ee_sema_t sema{};
        sema.init_count = 1;
        sema.max_count = 1;
        s_sema = CreateSema(&sema);
        if (s_sema < 0)
            return;
    }
    const int self = GetThreadId();
    if (s_owner == self)
    {
        ++s_depth;
        return;
    }
    WaitSema(s_sema);
    s_owner = self;
    s_depth = 1;
}

void unlockIop()
{
    if (s_sema < 0 || s_owner != GetThreadId())
        return;
    if (--s_depth == 0)
    {
        s_owner = -1;
        SignalSema(s_sema);
    }
}

}

// 05-12 music watchdog: which thread holds the IOP when the music thread stops feeding.
extern "C" int ps2IopLockOwner() { return s_owner; }

namespace
{
struct IopGuard
{
    IopGuard() { lockIop(); }
    ~IopGuard() { unlockIop(); }
};
}

#define PS2_WRAP(ret, name, params, args)                 \
    extern "C" ret __real_##name params;                  \
    extern "C" ret __wrap_##name params                   \
    {                                                     \
        IopGuard guard;                                   \
        return __real_##name args;                        \
    }

struct io_dirent;
struct io_stat;

#ifdef PS2_WRAP_NETMAN
// WHY: in release builds lwIP runs on the EE and every frame goes to smap.irx through libnetman's
// SIF RPC client, which was the one IOP client left outside this lock (agy, 157-PLAN 3.2). On the
// real PS2 (03-12) boot froze mid directory listing while the netlog was sending hundreds of lines,
// and MP 1.12.2 froze ~20 s after joining. Same overlap as music/libmc (buzon 151).
PS2_WRAP(int, NetManRpcNetIFXmit, (void), ())
PS2_WRAP(int, NetManRpcIoctl, (unsigned int command, void *args, unsigned int args_len, void *output, unsigned int length),
         (command, args, args_len, output, length))
#endif

PS2_WRAP(int, fioOpen, (const char *name, int mode), (name, mode))
PS2_WRAP(int, fioClose, (int fd), (fd))
PS2_WRAP(int, fioRead, (int fd, void *buf, int size), (fd, buf, size))
PS2_WRAP(int, fioWrite, (int fd, const void *buf, int size), (fd, buf, size))
PS2_WRAP(int, fioLseek, (int fd, int offset, int whence), (fd, offset, whence))
PS2_WRAP(int, fioIoctl, (int fd, int request, void *data), (fd, request, data))
PS2_WRAP(int, fioDopen, (const char *name), (name))
PS2_WRAP(int, fioDclose, (int fd), (fd))
PS2_WRAP(int, fioDread, (int fd, io_dirent *buf), (fd, buf))
PS2_WRAP(int, fioGetstat, (const char *name, io_stat *buf), (name, buf))
PS2_WRAP(int, fioRemove, (const char *name), (name))
PS2_WRAP(int, fioMkdir, (const char *path), (path))
PS2_WRAP(int, fioRmdir, (const char *dirname), (dirname))

PS2_WRAP(int, audsrv_play_audio, (const char *chunk, int bytes), (chunk, bytes))
PS2_WRAP(int, audsrv_available, (), ())
PS2_WRAP(int, audsrv_queued, (), ())
PS2_WRAP(int, audsrv_set_format, (struct audsrv_fmt_t *fmt), (fmt))
PS2_WRAP(int, audsrv_stop_audio, (), ())
PS2_WRAP(int, audsrv_set_volume, (int volume), (volume))
PS2_WRAP(int, audsrv_load_adpcm, (audsrv_adpcm_t *adpcm, void *buffer, int size), (adpcm, buffer, size))
PS2_WRAP(int, audsrv_ch_play_adpcm, (int ch, audsrv_adpcm_t *adpcm), (ch, adpcm))
PS2_WRAP(int, audsrv_adpcm_set_volume_and_pan, (int ch, int vol, int pan), (ch, vol, pan))
PS2_WRAP(int, audsrv_free_adpcm, (audsrv_adpcm_t *adpcm), (adpcm))
PS2_WRAP(int, audsrv_is_adpcm_playing, (int ch, audsrv_adpcm_t *adpcm), (ch, adpcm))

// Network (ps2ips) is one more SIF RPC client on the same IOP. Real hardware
// froze ~20 s after joining a Paper 1.12.2 server (user 03-12-2026): the netlog
// stopped right after "login success", i.e. when the network worker's recv
// traffic starts overlapping the music thread's fio/audsrv calls -- the same
// overlap that froze the console with music. libcglue's socket(), recv(),
// sendto()... reach these through __ps2ipc*Helper in another object of
// libps2ips, so --wrap catches them too. Sockets are set non-blocking after
// connect, so a recv never holds the lock for long; connect() and a DNS lookup
// do, which only stalls other IOP users while "Connecting" is on screen.
struct sockaddr;
struct timeval;
PS2_WRAP(int, ps2ipc_socket, (int domain, int type, int protocol), (domain, type, protocol))
PS2_WRAP(int, ps2ipc_bind, (int s, const sockaddr *name, int namelen), (s, name, namelen))
PS2_WRAP(int, ps2ipc_connect, (int s, const sockaddr *name, int namelen), (s, name, namelen))
PS2_WRAP(int, ps2ipc_disconnect, (int s), (s))
PS2_WRAP(int, ps2ipc_recv, (int s, void *mem, int len, unsigned int flags), (s, mem, len, flags))
PS2_WRAP(int, ps2ipc_recvfrom, (int s, void *mem, int len, unsigned int flags, sockaddr *from, int *fromlen),
    (s, mem, len, flags, from, fromlen))
PS2_WRAP(int, ps2ipc_send, (int s, const void *data, int len, unsigned int flags), (s, data, len, flags))
PS2_WRAP(int, ps2ipc_sendto, (int s, const void *data, int len, unsigned int flags, const sockaddr *to, int tolen),
    (s, data, len, flags, to, tolen))
PS2_WRAP(int, ps2ipc_ioctl, (int s, long cmd, void *argp), (s, cmd, argp))
PS2_WRAP(int, ps2ipc_getsockopt, (int s, int level, int optname, void *optval, int *optlen),
    (s, level, optname, optval, optlen))
PS2_WRAP(int, ps2ipc_setsockopt, (int s, int level, int optname, const void *optval, int optlen),
    (s, level, optname, optval, optlen))

// Memory card (libmc) is another SIF RPC client. Real PS2, 03-12-2026: the game
// froze right after leaving the pause menu, whose save had just written a
// region to mc1: for 1.5 s while the music thread kept feeding fio/audsrv --
// the same cross-client overlap as above. Each libmc call only *sends* the
// request (NOWAIT); mcSync() just polls for the answer, so it stays unwrapped:
// holding the lock across a 1.5 s card write would starve the music thread.
PS2_WRAP(int, mcInit, (int type), (type))
PS2_WRAP(int, mcGetInfo, (int port, int slot, int *type, int *free, int *format), (port, slot, type, free, format))
PS2_WRAP(int, mcOpen, (int port, int slot, const char *name, int mode), (port, slot, name, mode))
PS2_WRAP(int, mcClose, (int fd), (fd))
PS2_WRAP(int, mcSeek, (int fd, int offset, int origin), (fd, offset, origin))
PS2_WRAP(int, mcRead, (int fd, void *buffer, int size), (fd, buffer, size))
PS2_WRAP(int, mcWrite, (int fd, const void *buffer, int size), (fd, buffer, size))
PS2_WRAP(int, mcFlush, (int fd), (fd))
PS2_WRAP(int, mcMkDir, (int port, int slot, const char *name), (port, slot, name))
PS2_WRAP(int, mcChdir, (int port, int slot, const char *newDir, char *currentDir), (port, slot, newDir, currentDir))
PS2_WRAP(int, mcGetDir, (int port, int slot, const char *name, unsigned mode, int maxent, sceMcTblGetDir *table),
    (port, slot, name, mode, maxent, table))
PS2_WRAP(int, mcSetFileInfo, (int port, int slot, const char *name, const sceMcTblGetDir *info, unsigned flags),
    (port, slot, name, info, flags))
PS2_WRAP(int, mcDelete, (int port, int slot, const char *name), (port, slot, name))
PS2_WRAP(int, mcRename, (int port, int slot, const char *oldName, const char *newName), (port, slot, oldName, newName))
PS2_WRAP(int, mcGetEntSpace, (int port, int slot, const char *path), (port, slot, path))

// USB keyboard (libkbd), USB mouse (libmouse) and IRX loader (loadfile) are
// additional IOP/SIF RPC clients (libmouse calls sceSifBindRpc/sceSifCallRpc
// directly, and Ps2UsbInput's init thread loads IRX modules while main runs).
// Serialize them under the same recursive IOP lock so real PS2 hardware never
// overlaps SIF RPCs across threads (encargo 155 / buzon-xbox 151).
PS2_WRAP(int, PS2KbdInit, (void), ())
PS2_WRAP(int, PS2KbdRead, (char *key), (key))
PS2_WRAP(int, PS2KbdReadRaw, (PS2KbdRawKey *key), (key))
PS2_WRAP(int, PS2KbdSetReadmode, (u32 readMode), (readMode))
PS2_WRAP(int, PS2KbdSetBlockingMode, (u32 readMode), (readMode))
PS2_WRAP(int, PS2KbdFlushBuffer, (void), ())
PS2_WRAP(int, PS2KbdClose, (void), ())

PS2_WRAP(int, PS2MouseInit, (void), ())
PS2_WRAP(int, PS2MouseRead, (PS2MouseData *data), (data))
PS2_WRAP(int, PS2MouseSetReadMode, (u32 readMode), (readMode))
PS2_WRAP(u32, PS2MouseEnum, (void), ())
PS2_WRAP(int, PS2MouseReset, (void), ())

PS2_WRAP(int, SifExecModuleBuffer, (void *ptr, u32 size, u32 arg_len, const char *args, int *mod_res),
    (ptr, size, arg_len, args, mod_res))
PS2_WRAP(int, SifLoadStartModule, (const char *path, int arg_len, const char *args, int *mod_res),
    (path, arg_len, args, mod_res))

#endif // PS2_PLATFORM
