#ifdef PS2_PLATFORM

#include "platform/Log.h"
#include "client/Minecraft.h"
#include "ps2/system/Ps2Bootstrap.h"

#include <cstdio>

// src/ps2/system/Ps2NetLog.cpp: no-op si no esta PS2_NETLOG_HOST en compile.
extern "C" void ps2NetLogInit();

int main(int argc, char* argv[])
{
    if (!Ps2Bootstrap::initialize(argc, argv))
        return 1;

    MC_LOG_INFO("platform", "[PS2] debug.log path=%s\n", McLog::sessionFilePath());
    McLog::flush();

    // Usuario 30-11: init del log por UDP si se compilo con PS2_NETLOG_HOST.
    ps2NetLogInit();
    McLog::flush();

    MC_LOG_INFO("game", "[PS2] Minecraft::start()\n");
    MC_LOG_DEBUG("ps2.boot", "[PS2] main: calling Minecraft::start\n");

    jstring username = "OptiPlayer";
    jstring auth = "-";
    Minecraft::start(&username, &auth);

    Ps2Bootstrap::finishGame();
}

#endif // PS2_PLATFORM
