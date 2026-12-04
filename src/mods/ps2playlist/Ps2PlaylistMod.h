#pragma once

// PS2 Music Player (from erluza 0f1c6ed5). PS2 only, OFF by default: our SoundManager already
// plays music like the original game. With the mod on, Select + L2 + R2 in a world opens a
// list of the registered tracks; a chosen track REPLACES the current music (one
// Ps2MusicStream), it never plays on top of it. erluza's own random rotation
// (Ps2MusicLibrary) is left out: it is what doubled the music in 151.
#ifdef PS2_PLATFORM

#include "mods/IMod.h"

class Minecraft;

class Ps2PlaylistMod : public IMod
{
public:
    Ps2PlaylistMod() = default;
    ~Ps2PlaylistMod() override = default;

    std::string getId() const override { return "ps2playlist"; }
    std::string getName() const override { return "PS2 Music Player"; }
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override
    {
        return "Pick the music track in a world: Select + L2 + R2. Replaces the normal music.";
    }
    std::string getAuthor() const override { return "OptiCraft"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool state) override { m_enabled = state; }

    void onInit(Minecraft *mc) override { m_mc = mc; }
    void onTick() override;

private:
    Minecraft *m_mc = nullptr;
    bool m_enabled = false;
    bool m_comboWasPressed = false;
};

#endif // PS2_PLATFORM
