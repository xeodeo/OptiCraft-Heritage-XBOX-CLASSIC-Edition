// from erluza 0f1c6ed5 (PS2 music player screen). Adapted: the track list is SoundManager's
// music pool instead of Ps2MusicLibrary (no USB scan, no second random rotation), and
// play/stop go through SoundManager so the chosen track replaces the normal music.
#ifdef PS2_PLATFORM

#include "mods/ps2playlist/GuiPs2Playlist.h"

#include "Minecraft.h"
#include "net/minecraft/src/ControlIcon.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/legacy/LegacyMenuHints.h"
#include "pc/lwjgl/Keyboard.h"
#include "ps2/input/Ps2PadState.h"

#include <algorithm>
#include <cstdio>

namespace
{
bool isSpanishLocale()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}
} // namespace

GuiPs2Playlist::GuiPs2Playlist(int playerIndex) : m_playerIndex(playerIndex)
{
}

void GuiPs2Playlist::refreshTracks()
{
    m_tracks.clear();
    if (mc == nullptr || mc->sndManager == nullptr)
        return;
    for (const std::string &path : mc->sndManager->getMusicFiles())
    {
        Track track;
        track.path = path;
        std::string lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); });
        track.newMusic = lower.find("newmusic") != std::string::npos;
        std::size_t slash = path.find_last_of("/\\:");
        std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        const std::size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            name.resize(dot);
        track.label = name;
        m_tracks.push_back(track);
    }
    std::sort(m_tracks.begin(), m_tracks.end(), [](const Track &a, const Track &b) {
        if (a.newMusic != b.newMusic)
            return !a.newMusic;
        return a.label < b.label;
    });
}

std::string GuiPs2Playlist::currentTrackLabel() const
{
    if (mc == nullptr || mc->sndManager == nullptr)
        return std::string();
    const std::string path = mc->sndManager->currentMusicTrack();
    if (path.empty())
        return std::string();
    for (const Track &track : m_tracks)
        if (track.path == path)
            return track.label;
    return std::string();
}

void GuiPs2Playlist::initGui()
{
    refreshTracks();
    m_selectedIndex = 0;
    m_scrollOffset = 0;
    m_statusTicks = 0;
    m_status.clear();

    if (mc != nullptr && mc->sndManager != nullptr)
    {
        const std::string path = mc->sndManager->currentMusicTrack();
        for (std::size_t i = 0; i < m_tracks.size(); ++i)
        {
            if (m_tracks[i].path == path)
            {
                m_selectedIndex = static_cast<int>(i);
                break;
            }
        }
    }

    // The Select+L2+R2 that opened the screen is still held: only new presses count.
    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(m_playerIndex);
    m_prevHeld = pad.connected ? pad.held : 0;
}

void GuiPs2Playlist::updateScreen()
{
    GuiScreen::updateScreen();
    if (m_statusTicks > 0)
        --m_statusTicks;
}

void GuiPs2Playlist::setStatus(const std::string &text)
{
    m_status = text;
    m_statusTicks = 40;
}

void GuiPs2Playlist::clampSelection()
{
    const int count = static_cast<int>(m_tracks.size());
    if (count <= 0)
    {
        m_selectedIndex = 0;
        m_scrollOffset = 0;
        return;
    }
    m_selectedIndex = std::clamp(m_selectedIndex, 0, count - 1);
    m_scrollOffset = std::clamp(m_scrollOffset, 0, std::max(0, count - m_maxVisibleRows));
    if (m_selectedIndex < m_scrollOffset)
        m_scrollOffset = m_selectedIndex;
    if (m_selectedIndex >= m_scrollOffset + m_maxVisibleRows)
        m_scrollOffset = m_selectedIndex - m_maxVisibleRows + 1;
}

void GuiPs2Playlist::playSelected()
{
    const bool es = isSpanishLocale();
    if (m_tracks.empty())
    {
        setStatus(es ? "No hay canciones disponibles" : "No tracks available");
        return;
    }
    clampSelection();
    const Track &track = m_tracks[static_cast<std::size_t>(m_selectedIndex)];
    if (mc == nullptr || mc->sndManager == nullptr || !mc->sndManager->playMusicTrackReplacing(track.path))
    {
        setStatus(es ? "No se pudo reproducir (volumen de musica a 0 o disco sonando)"
                     : "Could not play (music volume 0 or a record playing)");
        return;
    }
    setStatus((es ? "Reproduciendo: " : "Playing: ") + track.label);
}

void GuiPs2Playlist::stopPlayback()
{
    if (mc != nullptr && mc->sndManager != nullptr)
    {
        mc->sndManager->stopMusicTrack();
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
    }
    setStatus(isSpanishLocale() ? "Musica detenida" : "Music stopped");
}

void GuiPs2Playlist::handleSpecializedMenuInput()
{
    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(m_playerIndex);
    if (!pad.connected)
    {
        m_prevHeld = 0;
        return;
    }

    const unsigned short pressed = static_cast<unsigned short>(pad.held & ~m_prevHeld);
    m_prevHeld = pad.held;

    if (pressed & PS2_PAD_CIRCLE)
    {
        closeScreen();
        return;
    }
    if (pressed & PS2_PAD_SQUARE)
    {
        stopPlayback();
        return;
    }
    if (pressed & PS2_PAD_CROSS)
    {
        playSelected();
        return;
    }

    const int count = static_cast<int>(m_tracks.size());
    if (count <= 0)
        return;

    int next = m_selectedIndex;
    if (pressed & PS2_PAD_UP)
        --next;
    else if (pressed & PS2_PAD_DOWN)
        ++next;
    else if (pressed & PS2_PAD_L1)
        next -= m_maxVisibleRows;
    else if (pressed & PS2_PAD_R1)
        next += m_maxVisibleRows;
    else
        return;

    if (next < 0)
        next = count - 1;
    else if (next >= count)
        next = 0;

    if (next != m_selectedIndex)
    {
        m_selectedIndex = next;
        clampSelection();
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
}

void GuiPs2Playlist::keyTyped(char_t c, int_t key)
{
    if (key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        closeScreen();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP)
    {
        --m_selectedIndex;
        clampSelection();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        ++m_selectedIndex;
        clampSelection();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        playSelected();
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiPs2Playlist::closeScreen()
{
    if (mc == nullptr)
        return;
    if (mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
    if (mc->isSplitScreenActive())
        mc->closePlayerScreen(m_playerIndex);
    else
    {
        mc->displayGuiScreen(nullptr);
        mc->setIngameFocus();
    }
}

void GuiPs2Playlist::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    const bool isEs = isSpanishLocale();
    const bool isSplit = (mc != nullptr && mc->isSplitScreenActive());

    drawGradientRect(0, 0, width, height, 0xC0050505, 0xE0101010);

    const int_t panelW = std::min<int_t>(300, width - 20);
    const int_t panelH = std::min<int_t>(190, height - 30);
    const int_t panelX = (width - panelW) / 2;
    const int_t panelY = (height - panelH) / 2 - 4;

    drawRect(panelX, panelY, panelX + panelW, panelY + panelH, 0xD0121212);
    drawRect(panelX, panelY, panelX + panelW, panelY + 1, 0xFF444444);
    drawRect(panelX, panelY + panelH - 1, panelX + panelW, panelY + panelH, 0xFF444444);
    drawRect(panelX, panelY, panelX + 1, panelY + panelH, 0xFF444444);
    drawRect(panelX + panelW - 1, panelY, panelX + panelW, panelY + panelH, 0xFF444444);

    drawCenteredString(fontRenderer, isEs ? "REPRODUCTOR DE MUSICA" : "MUSIC PLAYER", panelX + panelW / 2,
                       panelY + 6, 0xFFFFFF);

    const std::string nowPlaying = currentTrackLabel();
    const std::string subtitle = !nowPlaying.empty() ? (isEs ? "Sonando: " : "Playing: ") + nowPlaying
                                                     : (isEs ? "Selecciona una cancion" : "Select a track");
    drawCenteredString(fontRenderer, subtitle, panelX + panelW / 2, panelY + 17, 0xAAAAAA);
    drawRect(panelX + 4, panelY + 28, panelX + panelW - 4, panelY + 29, 0xFF333333);

    const int_t listY = panelY + 32;
    const int_t rowHeight = 18;
    const int_t hintReserve = 18;
    const int_t availableH = panelY + panelH - listY - hintReserve;
    m_maxVisibleRows = std::max<int_t>(1, availableH / rowHeight);

    if (m_tracks.empty())
    {
        drawCenteredString(fontRenderer, isEs ? "No se encontraron canciones" : "No music tracks found",
                           panelX + panelW / 2, listY + 28, 0x888888);
        drawCenteredString(fontRenderer, "resources/music + resources/newmusic (.pcm/.wav)",
                           panelX + panelW / 2, listY + 44, 0x555555);
    }
    else
    {
        clampSelection();
        char counter[32];
        std::snprintf(counter, sizeof(counter), "(%d/%u)", m_selectedIndex + 1,
                      static_cast<unsigned>(m_tracks.size()));
        drawString(fontRenderer, counter, panelX + panelW - fontRenderer->getStringWidth(counter) - 8,
                   panelY + 6, 0xAAAAAA);

        const std::string playingPath =
            (mc != nullptr && mc->sndManager != nullptr) ? mc->sndManager->currentMusicTrack() : std::string();
        const int_t rowsToDraw =
            std::min<int_t>(m_maxVisibleRows, static_cast<int_t>(m_tracks.size()) - m_scrollOffset);
        for (int_t row = 0; row < rowsToDraw; ++row)
        {
            const int_t index = m_scrollOffset + row;
            const Track &track = m_tracks[static_cast<std::size_t>(index)];
            const int_t itemY = listY + row * rowHeight;
            const bool selected = index == m_selectedIndex;
            const bool playing = !playingPath.empty() && playingPath == track.path;

            if (selected)
            {
                drawRect(panelX + 4, itemY, panelX + panelW - 12, itemY + rowHeight - 2, 0x30FFFFFF);
                drawRect(panelX + 4, itemY, panelX + 7, itemY + rowHeight - 2, 0xFFFFAA00);
            }
            const std::string line =
                std::string(playing ? "> " : "  ") + (track.newMusic ? "[N]" : "[M]") + " " + track.label;
            const int_t color = selected ? 0xFFFFAA : (playing ? 0x55FF55 : 0xDDDDDD);
            drawString(fontRenderer, line, panelX + 10, itemY + 2, color);
        }

        if (static_cast<int>(m_tracks.size()) > m_maxVisibleRows)
        {
            const int_t trackX = panelX + panelW - 8;
            const int_t trackY = listY;
            const int_t trackH = m_maxVisibleRows * rowHeight - 2;
            drawRect(trackX, trackY, trackX + 3, trackY + trackH, 0x60000000);
            const int_t thumbH =
                std::max<int_t>(8, (trackH * m_maxVisibleRows) / static_cast<int_t>(m_tracks.size()));
            const int_t maxScroll = static_cast<int_t>(m_tracks.size()) - m_maxVisibleRows;
            const int_t thumbY = trackY + ((trackH - thumbH) * m_scrollOffset) / std::max(1, maxScroll);
            drawRect(trackX, thumbY, trackX + 3, thumbY + thumbH, 0xFFAAAAAA);
        }
    }

    std::string status;
    if (m_statusTicks > 0 && !m_status.empty())
        status = m_status;
    else if (!nowPlaying.empty())
        status = (isEs ? "Sonando: " : "Playing: ") + nowPlaying;
    else
        status = isEs ? "Sin reproduccion" : "Nothing playing";
    drawCenteredString(fontRenderer, status, panelX + panelW / 2, panelY + panelH - 14, 0x777777);

    const std::string buttons[] = {"D-Pad", "Cross", "Square", "Circle"};
    const std::string actions[] = {isEs ? "Navegar" : "Navigate", isEs ? "Reproducir" : "Play",
                                   isEs ? "Parar" : "Stop", isEs ? "Volver" : "Back"};
    drawControlHintRow(mc, width, legacyHintRowY(height, isSplit), buttons, actions, 4);

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

#endif // PS2_PLATFORM
