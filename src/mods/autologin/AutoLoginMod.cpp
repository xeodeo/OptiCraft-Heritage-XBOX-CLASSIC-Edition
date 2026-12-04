// from erluza 574be913 (AutoLogin by Nuvteix), adapted to the 1.5.2 tree: built-in compiled
// mod, our IMod config-screen API, a GuiTextFieldSelector so the pad can reach the field,
// and on PS2 the config lives on the USB next to the game, never on the memory card.
#include "mods/autologin/AutoLoginMod.h"

#include "Minecraft.h"
#include "mods/ModManager.h"
#include "net/minecraft/src/EntityClientPlayerMP.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/GuiScreen.h"
#include "net/minecraft/src/GuiTextField.h"
#include "net/minecraft/src/GuiTextFieldSelector.h"
#include "net/minecraft/src/StringTranslate.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/Log.h"
#include "platform/PlatformCompat.h"
#include "platform/Storage.h"
#ifdef PS2_PLATFORM
#include "ps2/storage/assets/Ps2Assets.h"
#endif

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace
{
std::string toLower(const std::string &str)
{
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower;
}

bool autoLoginIsEs()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

// <mods>/autologin. On PS2 that is <install dir on the USB>/mods/autologin: downloads and
// user files go to the USB, the memory card is only for saves (user 03-12). A disc install
// is read-only, so it falls back to the normal mods dir.
std::string autoLoginConfigDir()
{
#ifdef PS2_PLATFORM
    const std::string inst = Ps2Assets::installDir();
    if (!inst.empty() && inst.rfind("cdrom0:", 0) != 0 && inst.rfind("cdfs:", 0) != 0)
        return PlatformStorage::join(PlatformStorage::join(inst, "mods"), "autologin");
#endif
    return PlatformStorage::join(ModManager::getInstance().getGameModsDir(), "autologin");
}

std::string autoLoginConfigPath()
{
    return PlatformStorage::join(autoLoginConfigDir(), "config.txt");
}
} // namespace

// Settings screen, shaped like GuiScreenAddServer so text entry works the same everywhere
// (PC keyboard, PS2/Xbox virtual keyboard through the GuiTextField focus notification).
class GuiAutoLoginSettings : public GuiScreen
{
public:
    GuiAutoLoginSettings(GuiScreen *parent, AutoLoginMod *mod) : m_parent(parent), m_mod(mod) {}

    ~GuiAutoLoginSettings() override { delete m_passwordField; }

    void initGui() override
    {
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
        lwjgl::Keyboard::enableRepeatEvents(true);
#endif
        // Keep what was typed before a re-init (window resize on desktop).
        std::string current = m_mod->getPassword();
        if (m_passwordField != nullptr)
            current = m_passwordField->getText();

        clearControlList();
        delete m_passwordField;
        m_passwordField = new GuiTextField(this, fontRenderer, width / 2 - 100, height / 4 + 40, 200, 20, current);
        m_passwordField->setMaxStringLength(64);
        m_passwordField->setFocused(true);

        // The selector puts the field in D-pad order (Cross/A re-opens the keyboard).
        controlList.push_back(new GuiTextFieldSelector(10, width / 2 - 100, height / 4 + 40, 200, 20));
        controlList.push_back(new GuiButton(0, width / 2 - 100, height / 4 + 96, 200, 20,
                                            autoLoginIsEs() ? "Hecho" : "Done"));
    }

    void updateScreen() override
    {
        GuiScreen::updateScreen();
        if (m_passwordField != nullptr)
            m_passwordField->updateCursorCounter();
    }

    void onGuiClosed() override
    {
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
        lwjgl::Keyboard::enableRepeatEvents(false);
#endif
        if (m_passwordField != nullptr)
            m_passwordField->setFocused(false);
        if (!m_closing)
        {
            // Backing out (Esc / console Back) still keeps what was typed.
            m_closing = true;
            if (m_passwordField != nullptr)
                m_mod->setPassword(m_passwordField->getText());
        }
    }

protected:
    void actionPerformed(GuiButton *button) override
    {
        if (button == nullptr || !button->enabled)
            return;
        if (button->id == 10)
        {
            if (m_passwordField != nullptr)
                m_passwordField->setFocused(true);
        }
        else if (button->id == 0)
        {
            close();
        }
    }

    void keyTyped(char_t c, int_t key) override
    {
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
        // The virtual keyboard submits with Enter: that confirms the password.
        if (c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
        {
            if (m_passwordField != nullptr && m_passwordField->getFocused())
            {
                close();
                return;
            }
        }
#endif
        if (key == lwjgl::Keyboard::KEY_ESCAPE)
        {
            close();
            return;
        }
        if (m_passwordField != nullptr)
            m_passwordField->textboxKeyTyped(c, key);
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
        if (c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
            close();
#endif
    }

    void mouseClicked(int_t x, int_t y, int_t button) override
    {
        GuiScreen::mouseClicked(x, y, button);
        if (m_passwordField != nullptr)
            m_passwordField->mouseClicked(x, y, button);
    }

public:
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override
    {
        const bool es = autoLoginIsEs();
        drawDefaultBackground();
        drawCenteredString(fontRenderer, es ? "Opciones de Auto-Login" : "Auto-Login Settings", width / 2,
                           height / 4 - 40, 0xFFFFFF);
        drawString(fontRenderer, es ? "Contrasena del servidor:" : "Server password:", width / 2 - 100,
                   height / 4 + 28, 0xA0A0A0);
        if (m_passwordField != nullptr)
            m_passwordField->drawTextBox();
        drawCenteredString(fontRenderer,
                           es ? "Se manda como /login y /register cuando el servidor lo pide"
                              : "Sent as /login and /register when the server asks",
                           width / 2, height / 4 + 70, 0x888888);
        GuiScreen::drawScreen(mouseX, mouseY, partialTick);
    }

private:
    void close()
    {
        if (m_closing)
            return;
        m_closing = true;
        if (m_passwordField != nullptr)
            m_mod->setPassword(m_passwordField->getText());
        if (mc != nullptr)
            mc->displayGuiScreen(m_parent);
    }

    GuiScreen *m_parent;
    AutoLoginMod *m_mod;
    GuiTextField *m_passwordField = nullptr;
    bool m_closing = false;
};

void AutoLoginMod::onInit(Minecraft *mc)
{
    m_mc = mc;
    // Config is read on first use, not here: ModManager::init runs during boot, before the
    // PS2 install dir (USB) may be resolved, and an early read would pick the wrong folder.
}

GuiScreen *AutoLoginMod::createConfigScreen(GuiScreen *parent)
{
    loadConfig();
    return new GuiAutoLoginSettings(parent, this);
}

void AutoLoginMod::setPassword(const std::string &password)
{
    loadConfig();
    if (password == m_password)
        return; // no USB write when nothing changed (Done and onGuiClosed both land here)
    m_password = password;
    saveConfig();
}

void AutoLoginMod::onChatMessageReceived(const std::string &message)
{
    if (!m_enabled || m_mc == nullptr || m_mc->thePlayer == nullptr)
        return;
    loadConfig();
    if (m_password.empty())
        return;

    // Only the multiplayer player can send chat commands.
    EntityClientPlayerMP *player = dynamic_cast<EntityClientPlayerMP *>(m_mc->thePlayer);
    if (player == nullptr || player->sendQueue == nullptr)
        return;

    const unsigned long long nowUs = static_cast<unsigned long long>(PlatformCompat::getMonotonicMicros());
    if (m_sentOnce && nowUs - m_lastSendUs < 5000000ULL) // at most one reply every 5 seconds
        return;

    // AuthMe-family prompts name the command itself ("Please login with /login password",
    // "register with /register"). Every match sends the SAVED PASSWORD, so the bar is "the
    // line tells the player to run the auth command", not "the word appears": a chat line
    // like "how do I login?" must not get the password as an answer.
    const std::string lower = toLower(message);
    if (lower.find("/register") != std::string::npos || lower.find("register with") != std::string::npos)
    {
        m_lastSendUs = nowUs;
        m_sentOnce = true;
        MC_LOG_INFO("autologin", "Register prompt detected, sending /register\n");
        player->sendChatMessage("/register " + m_password + " " + m_password);
    }
    else if (lower.find("/login") != std::string::npos || lower.find("login with") != std::string::npos)
    {
        m_lastSendUs = nowUs;
        m_sentOnce = true;
        MC_LOG_INFO("autologin", "Login prompt detected, sending /login\n");
        player->sendChatMessage("/login " + m_password);
    }
}

void AutoLoginMod::loadConfig()
{
    if (m_configLoaded)
        return;
    m_configLoaded = true;
    std::vector<unsigned char> bytes;
    if (!PlatformStorage::readFile(autoLoginConfigPath(), bytes) || bytes.empty())
        return;

    std::string content(bytes.begin(), bytes.end());
    const std::string prefix = "password=";
    if (content.rfind(prefix, 0) == 0)
        content = content.substr(prefix.size());
    while (!content.empty() && (content.back() == '\r' || content.back() == '\n' || content.back() == ' ' ||
                                content.back() == '\t'))
        content.pop_back();
    while (!content.empty() && (content.front() == ' ' || content.front() == '\t'))
        content.erase(content.begin());
    m_password = content;
}

void AutoLoginMod::saveConfig()
{
    PlatformStorage::mkdirs(autoLoginConfigDir());
    const std::string content = "password=" + m_password + "\n";
    if (!PlatformStorage::writeFile(autoLoginConfigPath(), content.data(), content.size()))
        MC_LOG_WARN("autologin", "Could not save %s\n", autoLoginConfigPath().c_str());
}
