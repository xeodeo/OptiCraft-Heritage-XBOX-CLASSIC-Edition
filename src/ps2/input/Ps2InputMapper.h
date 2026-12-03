#pragma once
#ifdef PS2_PLATFORM
namespace Ps2InputMapper
{
    void update(bool inMenu, bool specializedMenuNavigation);

    // From erluza 574be913: chat open request set by USB keyboard 'T' and
    // consumed once per tick in Minecraft::runTick().
    void requestChat();
    bool consumeChatRequest();
}
#endif
