#include "GuiChat.h"

#include <algorithm>

#include "ChatClickData.h"
#include "Achievement.h"
#include "AchievementList.h"
#include "ChatComponent.h"
#include "ItemStack.h"
#include "JsonToNBT.h"
#include "NBTTagCompound.h"
#include "StatCollector.h"
#include <memory>
#include "platform/RenderAPI.h"
#include "EntityClientPlayerMP.h"
#include "EntityPlayerSP.h"
#include "FontRenderer.h"
#include "GuiChatConfirmLink.h"
#include "GuiIngame.h"
#include "GuiPlayerInfo.h"
#include "GuiTextField.h"
#include "HudSafeArea.h"
#include "Minecraft.h"
#include "NetClientHandler.h"
#include "Packet.h"
#include "StringTranslate.h"
#include "commands/ICommandSender.h"
#include "commands/ServerCommandManager.h"
#include "java/String.h"
#include "java/System.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"

namespace
{
bool chatIsSpanish()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

// Fallback command names for multiplayer servers where the local
// ServerCommandManager does not own the server's command registry.
const char *const kCommonServerCommands[] = {
    "help", "list", "me", "msg", "tell", "say", "tp", "gamemode", "give",
    "time", "weather", "clear", "difficulty", "effect", "enchant", "gamerule",
    "kill", "scoreboard", "seed", "spawnpoint", "xp", "home", "sethome",
    "spawn", "tpa", "warp", "login", "register"
};
} // namespace

GuiChat::GuiChat()
    : historyBuffer()
    , sentHistoryCursor(-1)
    , playerNamesFound(false)
    , autocompleteIndex(0)
    , suggestionCursor(0)
    , autocompleteWordStart(0)
    , autocompleteNames()
    , liveSuggestions()
    , dpadScrollHoldTicks(0)
    , pendingUrl()
    , messageField(nullptr)
    , initialMessage()
{
}

GuiChat::GuiChat(const std::string &message)
    : historyBuffer()
    , sentHistoryCursor(-1)
    , playerNamesFound(false)
    , autocompleteIndex(0)
    , suggestionCursor(0)
    , autocompleteWordStart(0)
    , autocompleteNames()
    , liveSuggestions()
    , dpadScrollHoldTicks(0)
    , pendingUrl()
    , messageField(nullptr)
    , initialMessage(message)
{
}

GuiChat::~GuiChat()
{
    delete messageField;
}

void GuiChat::initGui()
{
    lwjgl::Keyboard::enableRepeatEvents(true);
    sentHistoryCursor = (int_t)mc->ingameGUI->getSentMessages().size();
    delete messageField;
    const HudSafeInsets safe = computeHudSafeInsets(mc, width, height, false);
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
    const int_t fieldY = height - 124 - safe.bottom;
#else
    const int_t fieldY = height - 12 - safe.bottom;
#endif
    const int_t fieldX = std::max<int_t>(4, safe.left + 2);
    const int_t fieldW = std::max<int_t>(40, width - fieldX - std::max<int_t>(2, safe.right));
    messageField = new GuiTextField(this, fontRenderer, fieldX, fieldY, fieldW, 12, "");
    messageField->setMaxStringLength(100);
    messageField->setEnableBackgroundDrawing(false);
    messageField->setFocused(true);
    messageField->setText(initialMessage);
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    // Allow B in VirtualKeyboard to unfocus messageField into the keyboard-less
    // chat browse/scroll state (double-B closes chat completely).
    messageField->setCanLoseFocus(true);
#else
    messageField->setCanLoseFocus(false);
#endif
    updateLiveSuggestions();
}

void GuiChat::onGuiClosed()
{
    lwjgl::Keyboard::enableRepeatEvents(false);
    mc->ingameGUI->resetChatScroll();
    if (messageField != nullptr)
        messageField->setFocused(false);
    waitingOnAutocomplete = false;
}

void GuiChat::updateScreen()
{
    if (messageField != nullptr)
        messageField->updateCursorCounter();
    if (waitingOnAutocomplete)
    {
        if (!autocompleteStillApplies())
            waitingOnAutocomplete = false;
        else if (++autocompleteTicks >= 100)
        {
            waitingOnAutocomplete = false;
            if (NetClientHandler *net = mc->getSendQueue())
                net->autocompleteLost();
        }
    }
}

// Java 1.7.10 server on its own protocol: it completes the words, not the lists kept here.
bool GuiChat::serverCompletes() const
{
    return Packet::isJava17() && mc != nullptr && mc->thePlayer != nullptr && mc->isMultiplayerWorld() &&
           mc->getSendQueue() != nullptr;
}

bool GuiChat::autocompleteStillApplies() const
{
    return messageField != nullptr && messageField->getCursorPosition() == autocompleteCursor &&
           messageField->getText().compare(autocompleteText) == 0;
}

// Java GuiTextField.func_146197_a(-1, cursor, false): after a space the word is a new, empty one.
int_t GuiChat::currentWordStart() const
{
    const int_t cursor = messageField->getCursorPosition();
    if (cursor > 0 && String::toUtf16(messageField->getText())[static_cast<std::size_t>(cursor) - 1] == ' ')
        return cursor;
    return messageField->getNthWordFromCursor(-1);
}

bool GuiChat::usesSpecializedMenuNavigation() const
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    // Suppress XboxInput's generic B->KEY_ESCAPE translation so we control the
    // two-step B flow (first B hides VirtualKeyboard for scrolling, second B
    // closes GuiChat). Right-stick wheel scroll still fires in XboxInput.
    return true;
#else
    return false;
#endif
}

void GuiChat::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    // While the virtual keyboard is open it owns the pad snapshot; we only
    // handle browse/scroll mode once the player dismisses the keyboard with B.
    if (platformTextInputExclusive())
    {
        dpadScrollHoldTicks = 0;
        return;
    }

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

    if ((pad.pressed & PLATFORM_TEXT_CLOSE) != 0)
    {
        mc->displayGuiScreen(nullptr);
        return;
    }
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
    {
        if (messageField != nullptr)
            messageField->setFocused(true);
        return;
    }
    if ((pad.pressed & PLATFORM_TEXT_ENTER) != 0)
    {
        submitCurrentMessage();
        return;
    }
    if ((pad.pressed & PLATFORM_TEXT_TAB_LEFT) != 0)
    {
        if (mc != nullptr && mc->ingameGUI != nullptr)
            mc->ingameGUI->scrollChat(6);
    }
    else if ((pad.pressed & PLATFORM_TEXT_TAB_RIGHT) != 0)
    {
        if (mc != nullptr && mc->ingameGUI != nullptr)
            mc->ingameGUI->scrollChat(-6);
    }

    const bool upHeld = (pad.held & PLATFORM_TEXT_UP) != 0;
    const bool downHeld = (pad.held & PLATFORM_TEXT_DOWN) != 0;
    if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
    {
        dpadScrollHoldTicks = 0;
        if (mc != nullptr && mc->ingameGUI != nullptr)
            mc->ingameGUI->scrollChat(1);
    }
    else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
    {
        dpadScrollHoldTicks = 0;
        if (mc != nullptr && mc->ingameGUI != nullptr)
            mc->ingameGUI->scrollChat(-1);
    }
    else if (upHeld || downHeld)
    {
        ++dpadScrollHoldTicks;
        if (dpadScrollHoldTicks > 8 && (dpadScrollHoldTicks % 3) == 0 &&
            mc != nullptr && mc->ingameGUI != nullptr)
        {
            mc->ingameGUI->scrollChat(upHeld ? 1 : -1);
        }
    }
    else
    {
        dpadScrollHoldTicks = 0;
    }
#endif
}

void GuiChat::submitCurrentMessage()
{
    std::string message = String::trimJava(messageField != nullptr ? messageField->getText() : "");
    if (!message.empty())
    {
        if (mc->ingameGUI != nullptr)
        {
            auto &sent = mc->ingameGUI->getSentMessages();
            if (sent.empty() || sent.back() != message)
                sent.push_back(message);
        }
        if (!mc->lineIsCommand(message))
            mc->thePlayer->sendChatMessage(message);
    }
    mc->displayGuiScreen(nullptr);
}

void GuiChat::keyTyped(char_t c, int_t key)
{
    if (key == lwjgl::Keyboard::KEY_TAB)
    {
        completePlayerName();
        return;
    }
    playerNamesFound = false;
    waitingOnAutocomplete = false;

    if (key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        mc->displayGuiScreen(nullptr);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN)
    {
        submitCurrentMessage();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP)
    {
        // Usuario 28-11: con el popup de sugerencias abierto, arriba/abajo
        // navega entre las sugerencias; sin popup, va al historial de mensajes.
        if (!liveSuggestions.empty())
        {
            const int_t n = static_cast<int_t>(liveSuggestions.size());
            suggestionCursor = (suggestionCursor + n - 1) % n;
            suggestionPicked = true;
            // Que la sesion siguiente de completar arranque desde la resaltada.
            autocompleteIndex = suggestionCursor;
            playerNamesFound = false;
            return;
        }
        getSentHistory(-1);
        updateLiveSuggestions();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        if (!liveSuggestions.empty())
        {
            const int_t n = static_cast<int_t>(liveSuggestions.size());
            suggestionCursor = (suggestionCursor + 1) % n;
            suggestionPicked = true;
            autocompleteIndex = suggestionCursor;
            playerNamesFound = false;
            return;
        }
        getSentHistory(1);
        updateLiveSuggestions();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_PRIOR)
    {
        mc->ingameGUI->scrollChat(19);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_NEXT)
    {
        mc->ingameGUI->scrollChat(-19);
        return;
    }
    if (messageField != nullptr)
    {
        messageField->textboxKeyTyped(c, key);
        updateLiveSuggestions();
    }
}

void GuiChat::handleMouseInput()
{
    GuiScreen::handleMouseInput();
    int_t wheel = lwjgl::Mouse::getEventDWheel();
    if (wheel == 0)
        return;
    if (wheel > 1) wheel = 1;
    if (wheel < -1) wheel = -1;
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    // Right-stick wheel repeats at ~5-25 Hz; 2 lines/step scrolls smoothly
    // instead of jumping 7 lines at a time like a notched PC mouse wheel.
    wheel *= 2;
#else
    if (!GuiScreen::isShiftKeyDown())
        wheel *= 7;
#endif
    mc->ingameGUI->scrollChat(wheel);
}

void GuiChat::mouseClicked(int_t x, int_t y, int_t button)
{
    if (button == 0 && handleComponentClick(lwjgl::Mouse::getX(), lwjgl::Mouse::getY()))
        return;
    if (button == 0)
    {
        ChatClickData *click = mc->ingameGUI->getChatClickData(lwjgl::Mouse::getX(), lwjgl::Mouse::getY());
        if (click != nullptr)
        {
            std::string url = click->getUrl();
            if (!url.empty())
            {
                pendingUrl = url;
                mc->displayGuiScreen(new GuiChatConfirmLink(this, this, click->getClickedText(), 0, click));
                return;
            }
            delete click;
        }
    }

    if (messageField != nullptr)
        messageField->mouseClicked(x, y, button);
    GuiScreen::mouseClicked(x, y, button);
}

void GuiChat::confirmClicked(bool confirmed, int_t id)
{
    if (id != 0)
        return;
    if (confirmed && !pendingUrl.empty())
        System::openURL(pendingUrl);
    pendingUrl.clear();
    mc->displayGuiScreen(this);
}

void GuiChat::collectAutocompleteCandidates(std::vector<std::string> &out, int_t &outWordStart) const
{
    out.clear();
    outWordStart = 0;
    if (messageField == nullptr)
        return;

    const std::string fullText = messageField->getText();
    const int_t cursorPos = messageField->getCursorPosition();
    outWordStart = messageField->getNthWordFromCursor(-1);
    // Usuario 28-11: GuiTextField::getNthWordFromCursor(-1) para "/time "
    // (cursor al final) retrocede sobre el espacio Y la palabra anterior y
    // devuelve 0, lo que hace que el autocomplete borre "/time " entero y lo
    // pise con el candidato "/set". Si el caracter inmediatamente antes del
    // cursor es un espacio estamos en un token NUEVO vacio, asi que el inicio
    // de la palabra actual es el mismo cursor.
    if (cursorPos > 0 && cursorPos <= (int_t)fullText.size() && fullText[(std::size_t)cursorPos - 1] == ' ')
        outWordStart = cursorPos;
    const std::string prefix = String::substringUtf16(fullText, 0, cursorPos);
    const std::string typed = String::substringUtf16(fullText, outWordStart, cursorPos);

    if (!fullText.empty() && fullText[0] == '/')
    {
        if (mc != nullptr && !mc->isMultiplayerWorld())
        {
            PlayerCommandSender sender(mc, mc->thePlayer);
            out = ServerCommandManager::getInstance().getPossibleCommands(&sender, prefix);
            if (!out.empty() && outWordStart == 0)
            {
                for (std::string &cand : out)
                {
                    if (cand.empty() || cand[0] != '/')
                        cand = "/" + cand;
                }
            }
            return;
        }

        // Multiplayer: complete common server commands on the first token and
        // online player names on subsequent argument tokens.
        if (outWordStart == 0)
        {
            const std::string cmdTyped = String::toLowerCaseJava(typed.size() > 1 ? typed.substr(1) : "");
            for (const char *cmd : kCommonServerCommands)
            {
                std::string s(cmd);
                if (cmdTyped.empty() || s.rfind(cmdTyped, 0) == 0)
                    out.push_back("/" + s);
            }
            return;
        }
    }

    if (cursorPos - outWordStart < 1)
        return;

    const std::string lower = String::toLowerCaseJava(typed);
    EntityClientPlayerMP *player = (mc != nullptr) ? dynamic_cast<EntityClientPlayerMP *>(mc->thePlayer) : nullptr;
    if (player != nullptr && player->sendQueue != nullptr)
    {
        for (GuiPlayerInfo *info : player->sendQueue->getPlayerNames())
        {
            if (info != nullptr && info->nameStartsWith(lower))
                out.push_back(info->name);
        }
    }
    else if (mc != nullptr && mc->thePlayer != nullptr)
    {
        const std::vector<std::string> names = CommandBase::getAllUsernames(mc);
        for (const std::string &n : names)
        {
            if (CommandBase::doesStringStartWith(typed, n))
                out.push_back(n);
        }
    }
}

void GuiChat::updateLiveSuggestions()
{
    liveSuggestions.clear();
    suggestionPicked = false;
    if (messageField == nullptr)
        return;
    const std::string fullText = messageField->getText();
    // Show live popup automatically while composing a '/' command (like modern
    // Java command brigadier / console autocomplete), without cluttering plain chat.
    if (fullText.empty() || fullText[0] != '/')
        return;
    int_t wordStart = 0;
    collectAutocompleteCandidates(liveSuggestions, wordStart);
    // Al refrescar las sugerencias por un cambio de texto volvemos al principio
    // del popup; si el cursor anterior queda fuera, lo saneamos.
    if (suggestionCursor >= (int_t)liveSuggestions.size())
        suggestionCursor = 0;
}

void GuiChat::completePlayerName()
{
    if (messageField == nullptr)
        return;

    if (playerNamesFound)
    {
        // Usuario 28-11: al ciclar segunda vez, antes se hacia deleteWords(-1)
        // que solo borra la ultima palabra. Si el candidato era un comando
        // entero (ej. "/time set"), la primera insercion dejaba el texto como
        // "/time set" y al ciclar borraba solo "set", escribiendo "/time query"
        // encima -> "/time /time query". Ahora borramos desde el inicio de la
        // palabra original (autocompleteWordStart) hasta el cursor para que la
        // insercion vuelva a ocupar el sitio del candidato anterior.
        const int_t cur = messageField->getCursorPosition();
        messageField->deleteFromCursor(autocompleteWordStart - cur);
        if (autocompleteIndex >= (int_t)autocompleteNames.size())
            autocompleteIndex = 0;
    }
    else
    {
        int_t wordStart = 0;
        if (serverCompletes())
        {
            if (!suggestionPicked)
            {
                // Java 1.7.10 sendAutocompleteRequest: the text up to the cursor.
                const std::string prefix = String::substringUtf16(messageField->getText(), 0, messageField->getCursorPosition());
                if (prefix.empty() || (waitingOnAutocomplete && autocompleteStillApplies()))
                    return; // pressing again before the answer asks nothing new
                autocompleteText = messageField->getText();
                autocompleteCursor = messageField->getCursorPosition();
                autocompleteTicks = 0;
                waitingOnAutocomplete = true;
                mc->getSendQueue()->requestAutocomplete(prefix);
                return;
            }
            // The one the player moved to, from the list on screen.
            suggestionPicked = false;
            waitingOnAutocomplete = false;
            autocompleteNames = liveSuggestions;
            wordStart = currentWordStart();
        }
        else
            collectAutocompleteCandidates(autocompleteNames, wordStart);
        if (autocompleteNames.empty())
            return;

        playerNamesFound = true;
        // Si el usuario navego con UP/DOWN en el popup, arrancamos desde la
        // sugerencia resaltada en vez de siempre 0.
        autocompleteIndex = (suggestionCursor < (int_t)autocompleteNames.size())
            ? suggestionCursor : 0;
        autocompleteWordStart = wordStart;
        messageField->deleteFromCursor(wordStart - messageField->getCursorPosition());
    }

    liveSuggestions = autocompleteNames;
    std::string cand = autocompleteNames[(std::size_t)autocompleteIndex++];
    // Usuario 27-11: si no estamos en la primera palabra y el candidato trae
    // espacios (es el comando completo), quedarse solo con el ultimo token para
    // no pisar lo que el jugador ya escribio antes del cursor.
    if (autocompleteWordStart > 0)
    {
        const size_t sp = cand.rfind(' ');
        if (sp != std::string::npos)
            cand = cand.substr(sp + 1);
    }
    messageField->writeText(cand);
}

void GuiChat::onAutocompleteResponse(const std::vector<std::string> &matches, bool checkWord)
{
    if (!waitingOnAutocomplete || messageField == nullptr)
        return;
    waitingOnAutocomplete = false;
    // The text can change by other ways than a key (history, a click on a chat component).
    if (!autocompleteStillApplies())
        return;
    const int_t cursor = messageField->getCursorPosition();
    const int_t wordStart = currentWordStart();
    const std::string word = String::substringUtf16(messageField->getText(), wordStart, cursor);
    if (checkWord)
        for (const std::string &match : matches)
            if (String::toLowerCaseJava(match).compare(0, word.size(), String::toLowerCaseJava(word)) != 0)
                return;
    playerNamesFound = false;
    autocompleteNames.clear();
    for (const std::string &match : matches)
        if (!match.empty())
            autocompleteNames.push_back(match);
    if (autocompleteNames.empty())
        return;

    std::string common = autocompleteNames.front();
    for (const std::string &match : autocompleteNames)
    {
        std::size_t same = 0;
        while (same < common.size() && same < match.size() && common[same] == match[same])
            ++same;
        // Whole characters only: the texts are UTF-8.
        while (same > 0 && same < common.size() && (static_cast<unsigned char>(common[same]) & 0xc0) == 0x80)
            --same;
        common.resize(same);
    }

    messageField->deleteFromCursor(wordStart - cursor);
    if (!common.empty() && String::toLowerCaseJava(word) != String::toLowerCaseJava(common))
        messageField->writeText(common);
    else
    {
        // Nothing to add: the first match, and the next presses go through the others.
        playerNamesFound = true;
        autocompleteWordStart = wordStart;
        autocompleteIndex = 1;
        messageField->writeText(autocompleteNames.front());
    }
    liveSuggestions = autocompleteNames;
    suggestionCursor = 0;
    suggestionPicked = false;
}

void GuiChat::getSentHistory(int_t direction)
{
    if (messageField == nullptr)
        return;
    const std::vector<std::string> &history = mc->ingameGUI->getSentMessages();
    int_t next = sentHistoryCursor + direction;
    next = std::max(0, std::min(next, (int_t)history.size()));
    if (next == sentHistoryCursor)
        return;

    if (next == (int_t)history.size())
    {
        sentHistoryCursor = next;
        messageField->setText(historyBuffer);
    }
    else
    {
        if (sentHistoryCursor == (int_t)history.size())
            historyBuffer = messageField->getText();
        messageField->setText(history[(std::size_t)next]);
        sentHistoryCursor = next;
    }
}

void GuiChat::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    const HudSafeInsets safe = computeHudSafeInsets(mc, width, height, false);
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
    const bool kbOpen = platformTextInputExclusive();
    // Move the input strip down to the bottom when the virtual keyboard is
    // hidden so the full 20-line chat history is completely unobstructed.
    const int_t fieldY = kbOpen ? (height - 124 - safe.bottom) : (height - 14 - safe.bottom);
    if (messageField != nullptr)
        messageField->setYPosition(kbOpen ? fieldY : (fieldY + 2));
#else
    const int_t fieldY = height - 14 - safe.bottom;
#endif
    const int_t left = std::max<int_t>(2, safe.left);
    const int_t right = width - std::max<int_t>(2, safe.right);
    drawRect(left, fieldY, right, fieldY + 12, 0x80000000);
    if (messageField != nullptr)
        messageField->drawTextBox();

    // Autocomplete popup list (drawn right above the input bar so it never
    // sits behind the virtual keyboard on consoles).
    if (!liveSuggestions.empty() && fontRenderer != nullptr)
    {
        const int_t maxShown = std::min<int_t>(6, static_cast<int_t>(liveSuggestions.size()));
        // Usuario 28-11: el popup resalta la sugerencia navegable (suggestionCursor)
        // si el jugador aun no ha completado; tras completar, resalta la insertada.
        const int_t activeIdx = playerNamesFound && !autocompleteNames.empty()
            ? ((autocompleteIndex - 1 + static_cast<int_t>(autocompleteNames.size())) % static_cast<int_t>(autocompleteNames.size()))
            : std::min<int_t>(suggestionCursor, static_cast<int_t>(liveSuggestions.size()) - 1);
        const int_t windowStart = (activeIdx >= maxShown) ? (activeIdx - maxShown + 1) : 0;
        int_t boxW = 60;
        for (int_t i = 0; i < maxShown; ++i)
            boxW = std::max<int_t>(boxW, fontRenderer->getStringWidth(liveSuggestions[(std::size_t)(windowStart + i)]) + 8);
        const int_t maxBoxW = std::max<int_t>(60, right - left);
        if (boxW > maxBoxW)
            boxW = maxBoxW;
        const int_t rowH = 10;
        const int_t boxH = maxShown * rowH + 2;
        const int_t boxTop = std::max<int_t>(2, fieldY - boxH - 2);
        drawRect(left, boxTop, left + boxW, boxTop + boxH, 0xd0000000);
        for (int_t i = 0; i < maxShown; ++i)
        {
            const int_t idx = windowStart + i;
            const bool selected = (idx == activeIdx);
            const std::string label = fontRenderer->trimStringToWidth(liveSuggestions[(std::size_t)idx], boxW - 6);
            fontRenderer->drawStringWithShadow(label, left + 3, boxTop + 1 + i * rowH, selected ? 0xffff55 : 0xcccccc);
        }
    }

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
    if (fontRenderer != nullptr)
    {
        const bool es = chatIsSpanish();
#if defined(PS2_PLATFORM)
        // Same actions as Xbox, PS2 names: White/Black are L1/R1 there
        // (LegacyButtonPrompt.h), A = Cross, B = Circle. User 02-12: the PS2
        // chat said "Black/White", buttons a PS2 pad does not have.
        const std::string hint = kbOpen
            ? (es ? "R1: Completar  L1: Historial  O: Leer chat" : "R1: Complete  L1: History  O: Read chat")
            : (es ? "Stick D / Cruceta: Scroll  X: Escribir  O: Cerrar" : "R-Stick / D-Pad: Scroll  X: Type  O: Close");
#else
        const std::string hint = kbOpen
            ? (es ? "Negro: Completar  Blanco: Historial  B: Leer chat" : "Black: Complete  White: History  B: Read chat")
            : (es ? "Stick D / Cruceta: Scroll  A: Escribir  B: Cerrar" : "R-Stick / D-Pad: Scroll  A: Type  B: Close");
#endif
        const int_t hintW = fontRenderer->getStringWidth(hint);
        const int_t hintX = std::max<int_t>(left, right - hintW - 2);
        const int_t hintY = fieldY - 11;
        if (hintY >= 2)
        {
            drawRect(hintX - 2, hintY - 1, hintX + hintW + 2, hintY + 9, 0x90000000);
            fontRenderer->drawStringWithShadow(hint, hintX, hintY, 0xdddddd);
        }
    }
#endif
    drawComponentHover(mouseX, mouseY);
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

bool GuiChat::handleComponentClick(int_t rawMouseX, int_t rawMouseY)
{
    if (mc == nullptr || mc->ingameGUI == nullptr)
        return false;
    const chat::Span *span = mc->ingameGUI->getChatSpanAt(rawMouseX, rawMouseY);
    if (span == nullptr || span->style.clickAction.empty())
        return false;
    const std::string &action = span->style.clickAction;
    const std::string &value = span->style.clickValue;
    if (action == "open_url")
    {
        // Java checks the scheme against {http, https} (supportedProtocols) and asks first
        // (chatLinksPrompt defaults to on).
        if (value.compare(0, 7, "http://") != 0 && value.compare(0, 8, "https://") != 0)
            return true;
        pendingUrl = value;
        mc->displayGuiScreen(new GuiChatConfirmLink(this, this, value, 0, nullptr));
    }
    else if (action == "suggest_command")
    {
        if (messageField != nullptr)
            messageField->setText(value);
    }
    else if (action == "run_command")
    {
        // GuiChat.submitChatMessage: goes to the history and is sent as if typed; in
        // single player lineIsCommand runs it locally.
        if (mc->ingameGUI != nullptr)
            mc->ingameGUI->getSentMessages().push_back(value);
        if (!mc->lineIsCommand(value) && mc->thePlayer != nullptr)
            mc->thePlayer->sendChatMessage(value);
    }
    return true;
}

void GuiChat::drawHoveringLines(const std::vector<std::string> &lines, int_t x, int_t y)
{
    // Java 1.7.10 GuiScreen.drawHoveringText (the item tooltip frame).
    if (lines.empty() || fontRenderer == nullptr)
        return;
    int_t w = 0;
    for (const std::string &l : lines)
        w = std::max<int_t>(w, fontRenderer->getStringWidth(l));
    int_t tx = x + 12;
    int_t ty = y - 12;
    int_t h = 8;
    if (lines.size() > 1)
        h += 2 + static_cast<int_t>(lines.size() - 1) * 10;
    if (tx + w > width)
        tx -= 28 + w;
    if (ty + h + 6 > height)
        ty = height - h - 6;
    renderDisable(RenderCapability::DepthTest);
    const float_t savedZ = zLevel;
    zLevel = 300.0f;
    const int_t bg = static_cast<int_t>(0xF0100010);
    drawGradientRect(tx - 3, ty - 4, tx + w + 3, ty - 3, bg, bg);
    drawGradientRect(tx - 3, ty + h + 3, tx + w + 3, ty + h + 4, bg, bg);
    drawGradientRect(tx - 3, ty - 3, tx + w + 3, ty + h + 3, bg, bg);
    drawGradientRect(tx - 4, ty - 3, tx - 3, ty + h + 3, bg, bg);
    drawGradientRect(tx + w + 3, ty - 3, tx + w + 4, ty + h + 3, bg, bg);
    const int_t b1 = 0x505000FF;
    const int_t b2 = (b1 & 0xFEFEFE) >> 1 | (b1 & static_cast<int_t>(0xFF000000));
    drawGradientRect(tx - 3, ty - 2, tx - 2, ty + h + 2, b1, b2);
    drawGradientRect(tx + w + 2, ty - 2, tx + w + 3, ty + h + 2, b1, b2);
    drawGradientRect(tx - 3, ty - 3, tx + w + 3, ty - 2, b1, b1);
    drawGradientRect(tx - 3, ty + h + 2, tx + w + 3, ty + h + 3, b2, b2);
    for (size_t i = 0; i < lines.size(); ++i)
    {
        fontRenderer->drawStringWithShadow(lines[i], tx, ty, -1);
        ty += (i == 0) ? 12 : 10;
    }
    zLevel = savedZ;
    renderEnable(RenderCapability::DepthTest);
}

void GuiChat::drawComponentHover(int_t mouseX, int_t mouseY)
{
    if (mc == nullptr || mc->ingameGUI == nullptr)
        return;
    const chat::Span *span = mc->ingameGUI->getChatSpanAt(lwjgl::Mouse::getX(), lwjgl::Mouse::getY());
    if (span == nullptr || span->style.hoverAction.empty() || !span->style.hoverValue)
        return;
    const std::string &action = span->style.hoverAction;
    std::vector<std::string> lines;
    if (action == "show_text")
    {
        const std::string text = chat::formattedText(span->style.hoverValue);
        size_t start = 0;
        for (;;)
        {
            const size_t nl = text.find('\n', start);
            lines.push_back(text.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
    }
    else if (action == "show_item")
    {
        ItemStack *stack = nullptr;
        try
        {
            std::unique_ptr<NBTBase> tag(JsonToNBT::parse(chat::unformattedText(span->style.hoverValue)));
            if (NBTTagCompound *compound = dynamic_cast<NBTTagCompound *>(tag.get()))
                stack = ItemStack::loadItemStackFromNBT(compound);
        }
        catch (const NBTException &)
        {
        }
        if (stack != nullptr)
        {
            lines = stack->getItemNameandInformation();
            delete stack;
        }
        else
            lines.push_back("\xc2\xa7" "cInvalid Item!");
    }
    else if (action == "show_achievement")
    {
        const std::string key = chat::unformattedText(span->style.hoverValue);
        Achievement *found = nullptr;
        for (Achievement *a : AchievementList::achievementList)
            if (a != nullptr && a->statKey == key)
                found = a;
        if (found != nullptr)
        {
            lines.push_back((found->getSpecial() ? "\xc2\xa7" "d" : "\xc2\xa7" "a") + found->statName);
            lines.push_back("\xc2\xa7" "o" + StatCollector::translateToLocal("stats.tooltip.type.achievement"));
            // FontRenderer.listFormattedStringToWidth(desc, 150): greedy word wrap.
            std::string line;
            for (const jstring &word : String::splitJava(found->getDescription(), ' '))
            {
                const std::string candidate = line.empty() ? word : line + " " + word;
                if (!line.empty() && fontRenderer->getStringWidth(candidate) > 150)
                {
                    lines.push_back(line);
                    line = word;
                }
                else
                    line = candidate;
            }
            if (!line.empty())
                lines.push_back(line);
        }
        else
            lines.push_back("\xc2\xa7" "cInvalid statistic/achievement!");
    }
    drawHoveringLines(lines, mouseX, mouseY);
}

std::string GuiChat::getMessage() const
{
    if (messageField != nullptr)
        return messageField->getText();

    return std::string();
}

void GuiChat::setMessage(const std::string &message)
{
    if (messageField != nullptr)
        messageField->setText(message);
    else
        initialMessage = message;
}
