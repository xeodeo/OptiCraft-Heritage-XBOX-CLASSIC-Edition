#include "VirtualKeyboard.h"
#include "java/String.h"

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)

#include "platform/ConsoleInputClock.h"
#include "GuiTextField.h"
#include "GuiChat.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "Tessellator.h"
#include "lwjgl/Keyboard.h"
#include "platform/Input.h"
#include "platform/Log.h"
#include "platform/RenderAPI.h"
#include <cmath>


namespace
{
	// 4 rows x 11 columns. Shift uppercases the letters; digits/symbols are
	// unchanged. Covers world names, seeds and chat. Space/backspace/etc. are on
	// the face buttons (see render() help line).
	const char* KB_ROWS[] = {
		"1234567890?",
		"qwertyuiop@",
		"asdfghjkl_=",
		"zxcvbnm/.-:",
	};
	const char* KB_ROWS_SHIFT[] = {
		"!@#$%^&*()\xa7",
		"QWERTYUIOP[",
		"ASDFGHJKL]+",
		"ZXCVBNM\\,_;",
	};
	const int KB_COLS     = 11;
	const int KB_ROWCOUNT = 4;

	// Shared with the container slot navigation, which needs the same clock for
	// the same reason: see ConsoleInputClock.h.
	int nowMs()
	{
		return consoleInputNowMs();
	}
}

VirtualKeyboard& VirtualKeyboard::instance()
{
	static VirtualKeyboard s_kb;
	return s_kb;
}

void VirtualKeyboard::resetSelection()
{
	selX = 0;
	selY = 0;
	shift = false;
	panelPositionInitialized = false;
	lastMoveMs = nowMs();
}

void VirtualKeyboard::notifyFocus(GuiTextField* field, bool focused)
{
	bool wasActive = isActive();
	if (focused)
	{
		if (focusedField != field)
		{
			focusedField = field;
			resetSelection();
		}
		lastHeld = platformTextInputSnapshot(platformMenuPad()).held;
		nextRepeatMs = nowMs() + 250;
#if PLATFORM_PS2
		// From erluza 574be913: if the player was typing on a physical USB keyboard,
		// start with the on-screen panel hidden until a pad press asks for it.
		usbKeyboardHidesPanel = platformUsbKeyboardTypingRecently(2000);
#endif
	}
	else if (focusedField == field)
	{
		focusedField = nullptr;
#if PLATFORM_PS2
		usbKeyboardHidesPanel = false;
#endif
	}
	platformSetTextInputExclusive(focusedField != nullptr);
	if (wasActive != isActive())
	{
		MC_LOG_INFO("gui", "keyboard focus field=%p focused=%d -> active=%d\n", (void*)field, focused ? 1 : 0,
		            focusedField != nullptr ? 1 : 0);
	}
}

void VirtualKeyboard::releaseFocus()
{
	if (focusedField != nullptr)
		focusedField->setFocused(false);  // calls back into notifyFocus(field, false)
	focusedField = nullptr;
	platformSetTextInputExclusive(false);
}

void VirtualKeyboard::tick()
{
	if (!isActive())
		return;

#if PLATFORM_PS2
	if (platformUsbKeyboardTypingRecently(400))
		usbKeyboardHidesPanel = true;
#endif

	unsigned int held = 0;
	unsigned int pressed = 0;
	const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
	if (!pad.connected)
		return;
	held = pad.held;
	pressed = pad.pressed;
	lastHeld = held;

#if PLATFORM_PS2
	// From erluza 574be913: while a physical USB keyboard is actively typing,
	// hide the panel and let only pad Enter/Close act; any other pad press brings it back.
	if (usbKeyboardHidesPanel)
	{
		if (platformUsbKeyboardTypingRecently(400))
		{
			if (pressed & PLATFORM_TEXT_ENTER)
			{
				lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, true);
				lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, false);
			}
			if (pressed & PLATFORM_TEXT_CLOSE)
			{
				if (focusedField)
					focusedField->setFocused(false);
			}
			if (pressed & ~(PLATFORM_TEXT_ENTER | PLATFORM_TEXT_CLOSE))
				usbKeyboardHidesPanel = false;
			lastMoveMs = nowMs();
			return;
		}
		usbKeyboardHidesPanel = false;
	}
#endif

	const int now = nowMs();
#if defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	// Text input owns the face buttons and D-pad, while the otherwise-unused
	// right stick moves the keyboard panel. Work in scaled GUI coordinates so
	// speed remains consistent across video modes and GUI scales.
	if (panelPositionInitialized && lastScreenWidth > 0 && lastScreenHeight > 0)
	{
		float_t elapsed = static_cast<float_t>(now - lastMoveMs) / 1000.0f;
		if (elapsed < 0.0f)
			elapsed = 0.0f;
		if (elapsed > 0.05f)
			elapsed = 0.05f;
		const PlatformGamepadSnapshot stick = platformGamepadSnapshot(platformMenuPad());
		constexpr float_t MOVE_SPEED = 180.0f;
		panelX += stick.rightX * MOVE_SPEED * elapsed;
		panelY += stick.rightY * MOVE_SPEED * elapsed;

		const int keyW = 22, keyH = 18, gap = 3;
		const int panelW = KB_COLS * keyW + gap * 2;
		const PlatformKeyboardHints& hints = platformKeyboardHints();
		const int hintHeight = hints.lineCount > 1 ? hints.lineCount * 10 + 20 : 30;
		const int panelH = KB_ROWCOUNT * keyH + hintHeight;
		const float_t minX = lastScreenWidth >= panelW + 4 ? 2.0f : 0.0f;
		const float_t minY = lastScreenHeight >= panelH + 4 ? 2.0f : 0.0f;
		const float_t maxX = static_cast<float_t>(lastScreenWidth >= panelW + 4 ? lastScreenWidth - panelW - 2 : 0);
		const float_t maxY = static_cast<float_t>(lastScreenHeight >= panelH + 4 ? lastScreenHeight - panelH - 2 : 0);
		if (panelX < minX) panelX = minX;
		if (panelY < minY) panelY = minY;
		if (panelX > maxX) panelX = maxX;
		if (panelY > maxY) panelY = maxY;
	}
#endif
	lastMoveMs = now;

	// Pointer coordinates use the physical framebuffer while this overlay uses
	// Minecraft's scaled GUI canvas. Convert them before hit-testing the keys.
	if (pad.pointerValid && pad.pointerWidth > 0 && pad.pointerHeight > 0 &&
		lastScreenWidth > 0 && lastScreenHeight > 0)
	{
		const int pointerX = pad.pointerX * lastScreenWidth / pad.pointerWidth;
		const int pointerY = pad.pointerY * lastScreenHeight / pad.pointerHeight;
		const int keyW = 22, keyH = 18, gap = 3;
		const int panelW = KB_COLS * keyW + gap * 2;
		const PlatformKeyboardHints& hints = platformKeyboardHints();
		const int hintHeight = hints.lineCount > 1 ? hints.lineCount * 10 + 20 : 30;
		const int panelH = KB_ROWCOUNT * keyH + hintHeight;
		const int px = panelPositionInitialized ? static_cast<int>(panelX) : (lastScreenWidth - panelW) / 2;
		const int py = panelPositionInitialized ? static_cast<int>(panelY) : lastScreenHeight - panelH - 4;
		const int gridY = py + 16;
		const int col = (pointerX - px - gap) / keyW;
		const int row = (pointerY - gridY) / keyH;
		if (pointerX >= px + gap && pointerY >= gridY &&
			col >= 0 && col < KB_COLS && row >= 0 && row < KB_ROWCOUNT &&
			pointerX < px + gap + KB_COLS * keyW &&
			pointerY < gridY + KB_ROWCOUNT * keyH)
		{
			selX = col;
			selY = row;
		}
	}

	int moveX = 0, moveY = 0;
	const unsigned int keyLeft = PLATFORM_TEXT_LEFT, keyRight = PLATFORM_TEXT_RIGHT;
	const unsigned int keyUp = PLATFORM_TEXT_UP, keyDown = PLATFORM_TEXT_DOWN;
	const unsigned int keyType = PLATFORM_TEXT_TYPE, keyBack = PLATFORM_TEXT_BACK;
	const unsigned int keySpace = PLATFORM_TEXT_SPACE, keyShift = PLATFORM_TEXT_SHIFT;
	const unsigned int keyEnter = PLATFORM_TEXT_ENTER, keyClose = PLATFORM_TEXT_CLOSE;
	if (pressed & keyLeft)  moveX = -1;
	if (pressed & keyRight) moveX = 1;
	if (pressed & keyUp)    moveY = -1;
	if (pressed & keyDown)  moveY = 1;

	// D-pad auto-repeat for held directions.
	const unsigned int heldDpad = held & (keyLeft | keyRight | keyUp | keyDown);
	if (!moveX && !moveY && heldDpad && now >= nextRepeatMs)
	{
		if (held & keyLeft)  moveX = -1;
		if (held & keyRight) moveX = 1;
		if (held & keyUp)    moveY = -1;
		if (held & keyDown)  moveY = 1;
		nextRepeatMs = now + 90;
	}
	else if (pressed & heldDpad)
	{
		nextRepeatMs = now + 250;
	}

	selX += moveX;
	selY += moveY;
	if (selX < 0) selX = KB_COLS - 1;
	if (selX >= KB_COLS) selX = 0;
	if (selY < 0) selY = KB_ROWCOUNT - 1;
	if (selY >= KB_ROWCOUNT) selY = 0;

	// Cross: type the selected key.
	static int s_keyLogBudget = 0;
	static GuiTextField *s_keyLogField = nullptr;
	if (s_keyLogField != focusedField)
	{
		s_keyLogField = focusedField;
		s_keyLogBudget = 32;
	}
	if (pressed & keyType)
	{
		char c = (shift ? KB_ROWS_SHIFT : KB_ROWS)[selY][selX];
		if (s_keyLogBudget > 0)
		{
			--s_keyLogBudget;
			MC_LOG_INFO("gui", "keyboard type field=%p ch=0x%02x (%c) sel=%d,%d shift=%d len=%d\n",
			            (void *)focusedField, (unsigned)(unsigned char)c,
			            (c >= 32 && c < 127) ? c : '?', (int)selX, (int)selY,
			            shift ? 1 : 0, (int)focusedField->getText().size());
		}
		lwjgl::Keyboard::detail::pushChar((int)(unsigned char)c);
	}
	// Square: backspace.
	if (pressed & keyBack)
	{
		if (s_keyLogBudget > 0)
		{
			--s_keyLogBudget;
			MC_LOG_INFO("gui", "keyboard back field=%p len=%d\n",
			            (void *)focusedField, (int)focusedField->getText().size());
		}
		lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_BACK, true);
		lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_BACK, false);
	}
	// Select: space.
	if (pressed & keySpace)
		lwjgl::Keyboard::detail::pushChar((int)' ');
	// Triangle: toggle shift (caps).
	if (pressed & keyShift)
	{
		shift = !shift;
		if (s_keyLogBudget > 0)
		{
			--s_keyLogBudget;
			MC_LOG_INFO("gui", "keyboard shift=%d\n", shift ? 1 : 0);
		}
	}
	// Start: Enter (submits chat / confirms the field).
	if (pressed & keyEnter)
	{
		MC_LOG_INFO("gui", "keyboard enter field=%p len=%d\n",
		            (void *)focusedField, (int)focusedField->getText().size());
		lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, true);
		lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, false);
	}
	// In GuiChat, White/Black (LB/RB on Xbox) are otherwise unused by the
	// keyboard: Black triggers Tab autocomplete and White recalls sent history.
	if (pressed & (PLATFORM_TEXT_TAB_LEFT | PLATFORM_TEXT_TAB_RIGHT))
	{
		Minecraft *mc = Minecraft::getMinecraft();
		if (mc != nullptr && dynamic_cast<GuiChat *>(mc->currentScreen) != nullptr)
		{
			const int synthKey = (pressed & PLATFORM_TEXT_TAB_RIGHT)
				? lwjgl::Keyboard::KEY_TAB
				: lwjgl::Keyboard::KEY_UP;
			lwjgl::Keyboard::detail::pushKey(synthKey, true);
			lwjgl::Keyboard::detail::pushKey(synthKey, false);
		}
	}
	// Circle / B: close the keyboard by unfocusing the field.
	// User 27-11 (chat double-B): in GuiChat, first B closes ONLY the virtual
	// keyboard so the player sees the full chat log and can scroll it with
	// Right Stick or D-pad; a second B inside GuiChat closes the chat screen.
	if (pressed & keyClose)
	{
		if (focusedField)
			focusedField->setFocused(false); // -> notifyFocus(this, false)
	}
}

void VirtualKeyboard::render(FontRenderer* font, int_t screenWidth, int_t screenHeight)
{
	if (!isActive() || font == nullptr)
		return;
#if PLATFORM_PS2
	if (usbKeyboardHidesPanel)
		return;
#endif

	const bool logLayout = (lastScreenWidth != screenWidth || lastScreenHeight != screenHeight || !panelPositionInitialized);
	lastScreenWidth = screenWidth;
	lastScreenHeight = screenHeight;
	const int keyW = 22, keyH = 18, gap = 3;
	const int panelW = KB_COLS * keyW + gap * 2;
	const PlatformKeyboardHints& hints = platformKeyboardHints();
	const int hintHeight = hints.lineCount > 1 ? hints.lineCount * 10 + 20 : 30;
	const int panelH = KB_ROWCOUNT * keyH + hintHeight;
	if (!panelPositionInitialized || !std::isfinite(panelX) || !std::isfinite(panelY))
	{
		panelX = static_cast<float_t>((screenWidth - panelW) / 2);
		panelY = static_cast<float_t>(screenHeight - panelH - 4);
		panelPositionInitialized = true;
		lastMoveMs = nowMs();
	}
	const float_t minX = screenWidth >= panelW + 4 ? 2.0f : 0.0f;
	const float_t minY = screenHeight >= panelH + 4 ? 2.0f : 0.0f;
	const float_t maxX = static_cast<float_t>(screenWidth >= panelW + 4 ? screenWidth - panelW - 2 : 0);
	const float_t maxY = static_cast<float_t>(screenHeight >= panelH + 4 ? screenHeight - panelH - 2 : 0);
	if (panelX < minX) panelX = minX;
	if (panelY < minY) panelY = minY;
	if (panelX > maxX) panelX = maxX;
	if (panelY > maxY) panelY = maxY;
	const int px = static_cast<int>(panelX);
	const int py = static_cast<int>(panelY);
	if (logLayout)
		MC_LOG_INFO("gui", "keyboard render screen=%dx%d panel=%d,%d size=%dx%d field=%p\n",
		            (int)screenWidth, (int)screenHeight, px, py, panelW, panelH, (void *)focusedField);

	// Batch all panel + preview + 44x2 key rects into a single untextured quad
	// draw instead of 91 individual Gui::drawRect() state-toggle + GS queue calls.
	const int gridY = py + 16;
	{
		Tessellator *tess = &Tessellator::instance;
		renderEnable(RenderCapability::Blend);
		renderDisable(RenderCapability::Texture2D);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		tess->startDrawingQuads();
		auto pushQuad = [tess](int x1, int y1, int x2, int y2, unsigned int color)
		{
			const float a = static_cast<float>((color >> 24) & 0xffu) / 255.0f;
			const float r = static_cast<float>((color >> 16) & 0xffu) / 255.0f;
			const float g = static_cast<float>((color >> 8)  & 0xffu) / 255.0f;
			const float b = static_cast<float>( color        & 0xffu) / 255.0f;
			tess->setColorRGBA_F(r, g, b, a);
			tess->addVertex(static_cast<double>(x2), static_cast<double>(y1), 0.0);
			tess->addVertex(static_cast<double>(x1), static_cast<double>(y1), 0.0);
			tess->addVertex(static_cast<double>(x1), static_cast<double>(y2), 0.0);
			tess->addVertex(static_cast<double>(x2), static_cast<double>(y2), 0.0);
		};
		pushQuad(px - 2, py - 2, px + panelW + 2, py + panelH + 2, 0xdd000000u);
		pushQuad(px, py, px + panelW, py + panelH, 0xff202020u);
		pushQuad(px + 3, py + 3, px + panelW - 3, py + 14, 0xff000000u);
		for (int row = 0; row < KB_ROWCOUNT; row++)
		{
			for (int col = 0; col < KB_COLS; col++)
			{
				const int x0 = px + gap + col * keyW;
				const int y0 = gridY + row * keyH;
				const bool sel = (row == selY && col == selX);
				pushQuad(x0, y0, x0 + keyW - 2, y0 + keyH - 2, sel ? 0xffffffffu : 0xff707070u);
				pushQuad(x0 + 1, y0 + 1, x0 + keyW - 3, y0 + keyH - 3, sel ? 0xff606060u : 0xff101010u);
			}
		}
		tess->draw();
		renderEnable(RenderCapability::Texture2D);
		renderDisable(RenderCapability::Blend);
	}

	// Keep the active text visible even when the keyboard covers the original
	// field. Long values scroll from the left so the insertion end stays shown.
	jstring preview = focusedField->getText() + "_";
	const int previewW = panelW - 10;
	bool clipped = false;
	while (String::utf16Length(preview) > 1 && font->getStringWidth(preview) > previewW)
	{
		preview = String::substringUtf16(preview, 1, String::utf16Length(preview));
		clipped = true;
	}
	if (clipped)
	{
		preview = "<" + preview;
		while (String::utf16Length(preview) > 1 && font->getStringWidth(preview) > previewW)
		{
			const int_t length = String::utf16Length(preview);
			preview = String::substringUtf16(preview, 0, 1) + String::substringUtf16(preview, 2, length);
		}
	}
	drawString(font, preview + "\xc2\xa7r", px + 5, py + 5, shift ? 0xffff80 : 0xffffff);

	for (int row = 0; row < KB_ROWCOUNT; row++)
	{
		for (int col = 0; col < KB_COLS; col++)
		{
			const int x0 = px + gap + col * keyW;
			const int y0 = gridY + row * keyH;
			const unsigned char ch = static_cast<unsigned char>((shift ? KB_ROWS_SHIFT : KB_ROWS)[row][col]);
			if (ch == 0xa7)
			{
				drawString(font, "S", x0 + 6, y0 + 4, 0xffff55);
				drawString(font, "S", x0 + 8, y0 + 6, 0xffff55);
			}
			else
			{
				const char s[2] = { static_cast<char>(ch), 0 };
				drawString(font, std::string(s), x0 + 8, y0 + 5, 0xffffff);
			}
		}
	}

	for (int line = 0; line < hints.lineCount; ++line)
	{
		if (hints.lines[line] != nullptr)
			drawString(font, hints.lines[line], px + 2, py + panelH - (hints.lineCount - line) * 10, 0xcccccc);
	}
}

#endif // PS2_PLATFORM || WII_PLATFORM
