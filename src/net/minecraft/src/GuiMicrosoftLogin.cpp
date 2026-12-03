// From erluza 7b484725: bilingual ES/EN Microsoft device-code login screen for PS2.
#include "GuiMicrosoftLogin.h"

#include "ControlIcon.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "GuiButton.h"
#include "GuiMainMenu.h"
#include "MicrosoftAccount.h"
#include "Minecraft.h"
#include "Session.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "legacy/LegacyGuiButton.h"
#include "legacy/LegacyMenuWidgets.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"
#include "platform/net/ConsoleTls.h"

#include <algorithm>

namespace
{
constexpr int_t BTN_SIGN_IN = 0;
constexpr int_t BTN_BACK = 1;
constexpr int_t BTN_SIGN_OUT = 2;
} // namespace

GuiMicrosoftLogin::GuiMicrosoftLogin(GuiScreen *parent)
	: parentGui(parent)
{
}

GuiMicrosoftLogin::~GuiMicrosoftLogin()
{
	stopFlow();
}

bool GuiMicrosoftLogin::isSpanish() const
{
	StringTranslate *tr = StringTranslate::getInstance();
	return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

bool GuiMicrosoftLogin::isLegacy() const
{
	return mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI;
}

bool GuiMicrosoftLogin::usesSpecializedMenuNavigation() const
{
#if PLATFORM_PS2
	return true;
#else
	return false;
#endif
}

bool GuiMicrosoftLogin::suppressesPlatformPointerInput() const
{
#if PLATFORM_PS2
	return true;
#else
	return false;
#endif
}

void GuiMicrosoftLogin::initGui()
{
	inputLatch = true;
	animTicks = 0;
	rebuildControls();
}

void GuiMicrosoftLogin::onGuiClosed()
{
	stopFlow();
	ConsoleTls::shutdown();
	GuiScreen::onGuiClosed();
}

void GuiMicrosoftLogin::stopFlow()
{
	if (flow != nullptr)
	{
		flow->cancel();
		delete flow;
		flow = nullptr;
	}
	flowRunning = false;
}

void GuiMicrosoftLogin::play(const char *sound, float pitch)
{
	if (mc != nullptr && mc->sndManager != nullptr)
		mc->sndManager->playSoundFX(sound, 1.0f, pitch);
}

void GuiMicrosoftLogin::leave()
{
	stopFlow();
	play("random.back");
	if (parentGui != nullptr)
		mc->displayGuiScreen(parentGui);
	else
		mc->displayGuiScreen(new GuiMainMenu());
}

void GuiMicrosoftLogin::rebuildControls()
{
	for (GuiButton *btn : controlList)
		delete btn;
	controlList.clear();

	const bool es = isSpanish();
	const bool legacy = isLegacy();
	const int_t btnW = std::min<int_t>(200, width - 40);
	const int_t btnH = 20;
	const int_t btnX = (width - btnW) / 2;
	const int_t bottomY = height - (legacy ? 54 : 36);

	auto makeBtn = [&](int_t id, int_t y, const std::string &label) {
		if (legacy)
			controlList.push_back(new LegacyGuiButton(id, btnX, y, btnW, btnH, label));
		else
			controlList.push_back(new GuiButton(id, btnX, y, btnW, btnH, label));
	};

	if (flowRunning)
	{
		makeBtn(BTN_BACK, bottomY, es ? "Cancelar" : "Cancel");
	}
	else if (MicrosoftAccounts::hasAccount())
	{
		if (MicrosoftAccounts::loginSupported())
			makeBtn(BTN_SIGN_IN, bottomY - 48, es ? "Cambiar cuenta" : "Switch account");
		makeBtn(BTN_SIGN_OUT, bottomY - 24, es ? "Cerrar sesi\xC3\xB3n" : "Sign out");
		makeBtn(BTN_BACK, bottomY, es ? "Volver" : "Back");
	}
	else
	{
		if (MicrosoftAccounts::loginSupported())
		{
			const std::string primary = !failureText.empty()
				? (es ? "Reintentar" : "Retry")
				: (es ? "Iniciar sesi\xC3\xB3n con Microsoft" : "Sign in with Microsoft");
			makeBtn(BTN_SIGN_IN, bottomY - 24, primary);
		}
		makeBtn(BTN_BACK, bottomY, es ? "Volver" : "Back");
	}

	if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(controlList.size()))
		selectedIndex = 0;
	syncFocus();
}

void GuiMicrosoftLogin::syncFocus()
{
	for (std::size_t i = 0; i < controlList.size(); ++i)
	{
		if (controlList[i] != nullptr)
			controlList[i]->setKeyboardSelected(static_cast<int_t>(i) == selectedIndex);
	}
}

void GuiMicrosoftLogin::moveFocus(int_t delta)
{
	if (controlList.empty())
		return;
	const int_t count = static_cast<int_t>(controlList.size());
	const int_t next = (selectedIndex + delta + count) % count;
	if (next != selectedIndex)
	{
		selectedIndex = next;
		syncFocus();
		play("random.focus");
	}
}

void GuiMicrosoftLogin::activateFocus()
{
	if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(controlList.size()))
		return;
	GuiButton *btn = controlList[static_cast<std::size_t>(selectedIndex)];
	if (btn != nullptr && btn->enabled && btn->enabled2)
	{
		play("random.click");
		actionPerformed(btn);
	}
}

void GuiMicrosoftLogin::actionPerformed(GuiButton *button)
{
	if (button == nullptr || !button->enabled)
		return;

	if (button->id == BTN_SIGN_IN)
	{
		stopFlow();
		succeeded = false;
		failureText.clear();
		lastSnapshot = MicrosoftAuthFlow::Snapshot();
		flow = new MicrosoftAuthFlow();
		flowRunning = true;
		selectedIndex = 0;
		rebuildControls();
		flow->start();
	}
	else if (button->id == BTN_BACK)
	{
		leave();
	}
	else if (button->id == BTN_SIGN_OUT)
	{
		stopFlow();
		MicrosoftAccounts::clear();
		if (mc != nullptr && mc->session != nullptr && mc->gameSettings != nullptr)
			mc->session->username = mc->gameSettings->playerName;
		succeeded = false;
		failureText.clear();
		selectedIndex = 0;
		rebuildControls();
	}
}

void GuiMicrosoftLogin::keyTyped(char_t c, int_t key)
{
	(void)c;
	if (key == lwjgl::Keyboard::KEY_ESCAPE || key == 1)
	{
		leave();
		return;
	}
}

void GuiMicrosoftLogin::handleSpecializedMenuInput()
{
#if PLATFORM_PS2
	const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
	if (!pad.connected)
		return;
	if (inputLatch)
	{
		if ((pad.held & (PLATFORM_TEXT_TYPE | PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_ENTER |
		                 PLATFORM_TEXT_BACK | PLATFORM_TEXT_SHIFT)) == 0)
			inputLatch = false;
		return;
	}
	if ((pad.pressed & PLATFORM_TEXT_CLOSE) != 0)
	{
		leave();
		return;
	}
	if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
	{
		moveFocus(-1);
		return;
	}
	if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
	{
		moveFocus(1);
		return;
	}
	if ((pad.pressed & (PLATFORM_TEXT_TYPE | PLATFORM_TEXT_ENTER)) != 0)
	{
		activateFocus();
		return;
	}
#endif
}

void GuiMicrosoftLogin::updateScreen()
{
	GuiScreen::updateScreen();
	++animTicks;
	if (flow == nullptr)
		return;
	MicrosoftAuthFlow::Snapshot snapshot;
	while (flow->takeSnapshot(snapshot))
		lastSnapshot = snapshot;
	if (!lastSnapshot.finished)
		return;

	flowRunning = false;
	if (lastSnapshot.state == MicrosoftAuthFlow::State::Done)
	{
		succeeded = true;
		failureText.clear();
		MicrosoftAccounts::applyToSession(mc != nullptr ? mc->session : nullptr);
		play("random.levelup", 1.2f);
	}
	else
	{
		succeeded = false;
		failureText = lastSnapshot.error;
		play("random.break", 1.0f);
	}
	stopFlow();
	selectedIndex = 0;
	rebuildControls();
}

void GuiMicrosoftLogin::drawWrappedCentered(const std::string &text, int_t centerX, int_t startY, int_t maxWidth, int_t color)
{
	if (fontRenderer == nullptr || text.empty())
		return;
	int_t lineY = startY;
	std::string rem = text;
	while (!rem.empty())
	{
		std::string line = fontRenderer->trimStringToWidth(rem, maxWidth);
		if (line.empty())
			break;
		if (line.size() < rem.size())
		{
			const std::size_t sp = line.rfind(' ');
			if (sp != std::string::npos && sp > 4)
				line = line.substr(0, sp);
		}
		drawCenteredString(fontRenderer, line, centerX, lineY, color);
		rem.erase(0, line.size());
		while (!rem.empty() && rem.front() == ' ')
			rem.erase(rem.begin());
		lineY += 11;
	}
}

void GuiMicrosoftLogin::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	const bool es = isSpanish();
	const bool legacy = isLegacy();
	const int_t panelW = std::min<int_t>(width - 24, 340);
	const int_t panelX = (width - panelW) / 2;
	const int_t panelY = 16;
	const int_t panelH = height - (legacy ? 44 : 24);
	const int_t centerX = width / 2;

	if (legacy)
	{
		legacyDrawMenuBackdrop(mc, width, height, partialTick);
		legacyDrawMenuPanel(panelX, panelY, panelW, panelH);
		legacyDrawPanelTitle(fontRenderer, es ? "Cuenta Microsoft" : "Microsoft Account", centerX, panelY + 8);
	}
	else
	{
		drawDefaultBackground();
		Gui::drawRect(panelX, panelY, panelX + panelW, panelY + panelH, static_cast<int_t>(0x90000000u));
		drawCenteredString(fontRenderer, es ? "Cuenta Microsoft" : "Microsoft Account", centerX, panelY + 10, 0xFFFFFF);
	}

	const int_t bodyColor = legacy ? legacyPanelTextColor() : static_cast<int_t>(0xFFD0D0D0u);
	const int_t mutedColor = legacy ? static_cast<int_t>(0xFF555555u) : static_cast<int_t>(0xFFA0A0A0u);
	const int_t maxTextW = panelW - 24;
	int_t y = panelY + 30;
	const std::string dots(static_cast<std::size_t>((animTicks / 8) % 4), '.');

	if (flowRunning)
	{
		if (lastSnapshot.state == MicrosoftAuthFlow::State::WaitingForUser)
		{
			drawCenteredString(fontRenderer,
				es ? "1. Abre esta direcci\xC3\xB3n en tu m\xC3\xB3vil o PC:" : "1. Open this address on your phone or PC:",
				centerX, y, bodyColor);
			y += 14;

			const int_t boxW = panelW - 28;
			const int_t boxX = centerX - boxW / 2;
			legacyDrawInsetBox(boxX, y - 2, boxW, 18, true);
			drawCenteredString(fontRenderer, lastSnapshot.verificationUrl, centerX, y + 3, 0xFFFF88);
			y += 26;

			drawCenteredString(fontRenderer,
				es ? "2. Introduce este c\xC3\xB3" "digo:" : "2. Enter this code:",
				centerX, y, bodyColor);
			y += 14;

			// Large 2x scaled device code so it is easy to read from a TV/CRT.
			const int_t codeBoxH = 28;
			legacyDrawInsetBox(boxX, y - 2, boxW, codeBoxH, true);
			const int_t codeW = fontRenderer->getStringWidth(lastSnapshot.userCode);
			renderPushMatrix();
			renderTranslate(static_cast<float>(centerX - codeW), static_cast<float>(y + 4), 0.0f);
			renderScale(2.0f, 2.0f, 1.0f);
			fontRenderer->drawStringWithShadow(lastSnapshot.userCode, 0, 0, 0x55FF55);
			renderPopMatrix();
			y += codeBoxH + 8;

			drawCenteredString(fontRenderer,
				(es ? "Esperando confirmaci\xC3\xB3n" : "Waiting for confirmation") + dots,
				centerX, y, mutedColor);
		}
		else if (lastSnapshot.state == MicrosoftAuthFlow::State::ExchangingTokens)
		{
			drawCenteredString(fontRenderer,
				(es ? "Conectando con Xbox Live y Minecraft" : "Signing in to Xbox Live and Minecraft") + dots,
				centerX, y + 24, bodyColor);
		}
		else
		{
			drawCenteredString(fontRenderer,
				(es ? "Contactando con Microsoft" : "Contacting Microsoft") + dots,
				centerX, y + 24, bodyColor);
		}
	}
	else if (succeeded && MicrosoftAccounts::hasAccount())
	{
		drawCenteredString(fontRenderer,
			es ? "Inicio de sesi\xC3\xB3n completado:" : "Sign-in complete:",
			centerX, y + 4, 0x55FF55);
		const int_t boxW = std::min<int_t>(220, panelW - 28);
		legacyDrawInsetBox(centerX - boxW / 2, y + 18, boxW, 24, true);
		drawCenteredString(fontRenderer, MicrosoftAccounts::account().username, centerX, y + 26, 0xFFFFFF);
		drawWrappedCentered(
			es ? "Tu cuenta queda guardada en el USB y se renovar\xC3\xA1 autom\xC3\xA1ticamente."
			   : "Your account is saved on USB and will refresh automatically.",
			centerX, y + 50, maxTextW, mutedColor);
	}
	else if (!failureText.empty())
	{
		drawCenteredString(fontRenderer, es ? "No se pudo iniciar sesi\xC3\xB3n" : "Sign-in failed",
			centerX, y, 0xFF6666);
		drawWrappedCentered(failureText, centerX, y + 16, maxTextW, 0xFF8888);
	}
	else if (MicrosoftAccounts::hasAccount())
	{
		drawCenteredString(fontRenderer,
			es ? "Sesi\xC3\xB3n iniciada como:" : "Signed in as:",
			centerX, y + 4, bodyColor);
		const int_t boxW = std::min<int_t>(220, panelW - 28);
		legacyDrawInsetBox(centerX - boxW / 2, y + 18, boxW, 24, true);
		drawCenteredString(fontRenderer, MicrosoftAccounts::account().username, centerX, y + 26, 0x55FF55);
		drawWrappedCentered(
			es ? "Puedes entrar a servidores 1.12.2 premium (online-mode) y tambi\xC3\xA9n a servidores offline."
			   : "You can join premium (online-mode) 1.12.2 servers as well as offline servers.",
			centerX, y + 50, maxTextW, mutedColor);
	}
	else
	{
		drawWrappedCentered(
			es ? "Inicia sesi\xC3\xB3n con tu cuenta Microsoft para entrar a servidores 1.12.2 premium (online-mode). "
			     "Sin cuenta Microsoft las partidas y servidores offline siguen funcionando igual."
			   : "Sign in with your Microsoft account to join premium (online-mode) 1.12.2 servers. "
			     "Singleplayer and offline servers keep working normally without signing in.",
			centerX, y + 8, maxTextW, bodyColor);
	}

	GuiScreen::drawScreen(mouseX, mouseY, partialTick);

#if PLATFORM_PS2
	if (legacy)
	{
		const std::string btns[] = {"D-Pad", "Cross", "Circle"};
		const std::string acts[] = {
			es ? "Mover" : "Move",
			es ? "Seleccionar" : "Select",
			flowRunning ? (es ? "Cancelar" : "Cancel") : (es ? "Volver" : "Back")
		};
		drawControlHintRow(mc, width, height - 18, btns, acts, 3);
	}
#endif
}
