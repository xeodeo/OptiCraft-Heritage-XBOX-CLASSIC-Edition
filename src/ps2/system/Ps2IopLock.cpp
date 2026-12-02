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

#endif // PS2_PLATFORM
