#ifdef PS2_PLATFORM

#include "ps2/system/Ps2UsbDrivers.h"

#include "platform/Log.h"

#include <delaythread.h>
#include <dirent.h>
#include <kernel.h>
#include <loadfile.h>
#include <sbv_patches.h>

#include <cctype>
#include <cstring>

// Why this exists: the game never loaded a USB driver of its own. It relied on
// whatever the launcher left on the IOP (wLaunchELF keeps usbhdfsd/bdm loaded),
// so mass: just worked from wLaunchELF. OPL resets the IOP before starting an
// app from its APPS list, the USB driver is gone, and the game stopped on the
// "data not found" screen listing mass:/... paths (user, 02-12-2026, exFAT USB
// that also holds the OPL ISOs). The drivers are linked into the ELF because
// the data/ folder they would be read from is on the very device they mount.
//
// PS2_IRX_DIR is set for this file only by cmake/ps2.cmake (ps2sdk iop/irx).
#define PS2_EMBED_IRX(sym, file)                                   \
    asm(".section .rodata\n"                                       \
        ".balign 16\n"                                             \
        ".global " #sym "\n" #sym ":\n"                            \
        ".incbin \"" PS2_IRX_DIR "/" file "\"\n"                   \
        ".global " #sym "_end\n" #sym "_end:\n"                    \
        ".previous\n");                                            \
    extern "C" unsigned char sym[];                                \
    extern "C" unsigned char sym##_end[];

// Order matters: iomanX gives bdmfs_fatfs the AddDrv API the ROM IOMAN lacks
// (and hooks the ROM IOMAN so fio sees the new device); bdm is the block-device
// manager that bdmfs_fatfs (FAT32 and exFAT) and usbmass_bd plug into.
PS2_EMBED_IRX(ps2_irx_iomanx, "iomanX.irx")
PS2_EMBED_IRX(ps2_irx_filexio, "fileXio.irx")
PS2_EMBED_IRX(ps2_irx_usbd, "usbd.irx")
PS2_EMBED_IRX(ps2_irx_bdm, "bdm.irx")
PS2_EMBED_IRX(ps2_irx_bdmfs_fatfs, "bdmfs_fatfs.irx")
PS2_EMBED_IRX(ps2_irx_usbmass_bd, "usbmass_bd.irx")

namespace
{
bool massReachable()
{
    DIR *dir = opendir("mass:/");
    if (!dir)
        return false;
    closedir(dir);
    return true;
}

bool startsWithMass(const char *path)
{
    if (!path)
        return false;
    const char *prefix = "mass";
    for (int i = 0; prefix[i]; ++i)
        if (std::tolower(static_cast<unsigned char>(path[i])) != prefix[i])
            return false;
    return true;
}

void loadEmbedded(const char *name, unsigned char *begin, unsigned char *end)
{
    int modRes = 0;
    const int id = SifExecModuleBuffer(begin, static_cast<int>(end - begin), 0, nullptr, &modRes);
    MC_LOG_INFO("platform", "[PS2][usb] load %s (%d bytes) -> id=%d res=%d\n",
                name, static_cast<int>(end - begin), id, modRes);
}
}

namespace Ps2UsbDrivers
{
void ensureForLaunch(int argc, char **argv)
{
    const char *argv0 = (argc > 0 && argv) ? argv[0] : nullptr;
    if (!startsWithMass(argv0))
        return;
    if (massReachable())
    {
        MC_LOG_INFO("platform", "[PS2][usb] mass: already mounted by the launcher\n");
        return;
    }

    MC_LOG_INFO("platform", "[PS2][usb] mass: missing (launcher reset the IOP); loading own USB drivers\n");
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    loadEmbedded("iomanX", ps2_irx_iomanx, ps2_irx_iomanx_end);
    loadEmbedded("fileXio", ps2_irx_filexio, ps2_irx_filexio_end);
    loadEmbedded("usbd", ps2_irx_usbd, ps2_irx_usbd_end);
    loadEmbedded("bdm", ps2_irx_bdm, ps2_irx_bdm_end);
    loadEmbedded("bdmfs_fatfs", ps2_irx_bdmfs_fatfs, ps2_irx_bdmfs_fatfs_end);
    loadEmbedded("usbmass_bd", ps2_irx_usbmass_bd, ps2_irx_usbmass_bd_end);

    // USB enumeration and the FAT/exFAT mount finish asynchronously on the IOP.
    for (int i = 0; i < 50; ++i)
    {
        if (massReachable())
        {
            MC_LOG_INFO("platform", "[PS2][usb] mass: ready after %d ms\n", i * 100);
            return;
        }
        DelayThread(100 * 1000);
    }
    MC_LOG_WARN("platform", "[PS2][usb] mass: still missing after 5 s\n");
}
}

#endif // PS2_PLATFORM
