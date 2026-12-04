#pragma once

#include "mods/IMod.h"
#include <string>

class Minecraft;
class GuiScreen;

// Auto-Login (from erluza 574be913, author Nuvteix): answers server auth prompts. When a
// chat line tells the player to /register or /login (AuthMe and friends), the mod replies
// with the password saved in its settings screen, at most once every 5 seconds.
//
// Here it is a built-in compiled mod (OFF by default like the rest), not an .ochpack; the
// settings screen opens from the Mods catalog (Triangle on PS2, Y on Xbox).
class AutoLoginMod : public IMod
{
public:
    AutoLoginMod() = default;

    std::string getId() const override { return "autologin"; }
    std::string getName() const override { return "Auto-Login"; }
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override
    {
        return "Replies to the server's /register and /login prompts (AuthMe) with your saved password.";
    }
    std::string getAuthor() const override { return "Nuvteix"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool enabled) override { m_enabled = enabled; }

    void onInit(Minecraft *mc) override;
    void onChatMessageReceived(const std::string &message) override;

    bool hasConfigScreen() const override { return true; }
    GuiScreen *createConfigScreen(GuiScreen *parent) override;

    const std::string &getPassword() const { return m_password; }
    void setPassword(const std::string &password);

private:
    bool m_enabled = false;
    Minecraft *m_mc = nullptr;
    std::string m_password;
    unsigned long long m_lastSendUs = 0; // PlatformCompat::getMonotonicMicros() of the last reply
    bool m_sentOnce = false;
    bool m_configLoaded = false;

    void loadConfig();
    void saveConfig();
};
