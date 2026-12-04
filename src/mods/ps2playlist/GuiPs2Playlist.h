#pragma once

// PS2 Music Player screen (from erluza 0f1c6ed5). Tracks come from SoundManager's music
// pool; playing goes through SoundManager::playMusicTrackReplacing (one Ps2MusicStream).
#ifdef PS2_PLATFORM

#include "net/minecraft/src/GuiScreen.h"

#include <string>
#include <vector>

class GuiPs2Playlist : public GuiScreen
{
public:
    explicit GuiPs2Playlist(int playerIndex = 0);
    ~GuiPs2Playlist() override = default;

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void updateScreen() override;
    void handleSpecializedMenuInput() override;
    bool usesSpecializedMenuNavigation() const override { return true; }

protected:
    void keyTyped(char_t c, int_t key) override;

private:
    struct Track
    {
        std::string path;
        std::string label;
        bool newMusic = false;
    };

    void closeScreen();
    void playSelected();
    void stopPlayback();
    void refreshTracks();
    void setStatus(const std::string &text);
    void clampSelection();
    std::string currentTrackLabel() const;

    std::vector<Track> m_tracks;
    int m_playerIndex;
    int m_selectedIndex = 0;
    int m_scrollOffset = 0;
    int m_maxVisibleRows = 6;
    int m_statusTicks = 0;
    unsigned short m_prevHeld = 0;
    std::string m_status;
};

#endif // PS2_PLATFORM
