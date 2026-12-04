#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "GuiScreen.h"
#include "java/String.h"

class GuiButton;
class ServerNBTStorage;

// net.minecraft.src.GuiPlayerList (from erluza d9ac343f, Server Utils)
//
// Scrollable list of the online names a server published in its status response
// (players.sample). Opened from the server list (R1 on PS2, Black on Xbox) while Server
// Utils is on. Old 0xFE servers only send counts: the list then says there is no data.
class GuiPlayerList : public GuiScreen
{
public:
    GuiPlayerList(GuiScreen *parent, const std::shared_ptr<ServerNBTStorage> &server);
    ~GuiPlayerList() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void handleSpecializedMenuInput() override;
    bool usesSpecializedMenuNavigation() const override;

protected:
    void actionPerformed(GuiButton *button) override;
    void keyTyped(char_t c, int_t key) override;

private:
    class GuiSlotPlayer;

    void refreshPlayers();
    void updateNavigationButtons();
    void scrollPage(int_t direction);
    void close();
    bool isLegacyPadUi() const;

    GuiScreen *parentScreen;
    std::shared_ptr<ServerNBTStorage> server;
    GuiSlotPlayer *playerSlot;
    GuiButton *buttonPrevious;
    GuiButton *buttonNext;
    std::string serverName;
    std::vector<jstring> playerNames;
    std::uint64_t playerNamesRevision = 0;
    // The R1/Black that opened the screen is still held on the first frames; wait for
    // the pad to be released so it does not page the list straight away.
    bool openLatch = true;
};
