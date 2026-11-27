#pragma once

#include "Gui.h"
#include <vector>
#include <string>
#include "java/String.h"

class Minecraft;
class GuiButton;
class GuiParticle;
class FontRenderer;
class GuiTextField;

// net.minecraft.src.GuiScreen
class GuiScreen : public Gui
{
public:
	GuiScreen();
	virtual ~GuiScreen();

	virtual void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick);

protected:
	virtual void keyTyped(char_t c, int_t key);

public:
	// Split screen: player 2's controller has no keyboard queue, so its
	// B/Y reach a non-console screen as a typed Escape through here.
	void injectKeyTyped(char_t c, int_t key) { keyTyped(c, key); }
	static jstring getClipboardString();
	static void setClipboardString(const std::string &text);
	static bool isCtrlKeyDown();
	static bool isShiftKeyDown();
	static bool func_50051_l() { return isCtrlKeyDown(); }
	static bool func_50049_m() { return isShiftKeyDown(); }
	static void func_50050_a(const std::string &text) { setClipboardString(text); }

protected:
	void drawScreenControls(int_t mouseX, int_t mouseY);
	void drawPlatformCursor(int_t mouseX, int_t mouseY, float_t zOffset = 100.0f);
	virtual void mouseClicked(int_t x, int_t y, int_t button);
	virtual void mouseMovedOrUp(int_t x, int_t y, int_t button);
	virtual void actionPerformed(GuiButton *button);
	void clearControlList(); // Drop mouse capture before replacing buttons.
	virtual bool usesSpecializedMenuNavigation() const;

public:
	void setWorldAndResolution(Minecraft *minecraft, int_t w, int_t h);
	virtual void initGui();
	void handleInput();

protected:
	virtual void handleSpecializedMenuInput();
	void handleSplitscreenPlayerInput();

public:
	virtual void handleMouseInput();
	void handleKeyboardInput();
	virtual void updateScreen();
	virtual void onGuiClosed();
	// Legacy console menus normally use D-pad navigation. Containers opt in to
	// a free pointer as well, so an analogue stick can take over from a slot
	// selection without changing the behaviour of other legacy screens.
	virtual bool allowsPlatformPointerInput() const { return false; }
	virtual bool suppressesPlatformPointerInput() const { return false; }
	bool usesSpecializedMenuNavigationForPlatform() const { return usesSpecializedMenuNavigation(); }
	void drawDefaultBackground();
	void drawWorldBackground(int_t ticks);
	void drawBackground(int_t ticks);
	virtual bool doesGuiPauseGame();
	virtual void deleteWorld(bool confirmed, int_t worldNum);
	virtual void confirmClicked(bool confirmed, int_t id);
	virtual void selectNextField();
	void notifyTextFieldFocus(GuiTextField *field, bool focused);

	void setOwnerPlayerIndex(int idx) { m_ownerPlayerIndex = idx; }
	virtual int getOwnerPlayerIndex() const;

protected:
	Minecraft *mc;
	int m_ownerPlayerIndex;

public:
	int_t width;
	int_t height;

protected:
	std::vector<GuiButton *> controlList;

public:
	bool field_948_f;

protected:
	FontRenderer *fontRenderer;
	virtual bool isJavaUiKeyboardNavigationEnabled() const;
	// Exposed to subclasses (e.g. GuiScreenBook) that toggle button visibility
	// or enabled state dynamically so D-pad focus moves off hidden/disabled
	// buttons immediately instead of waiting for the next navigation press.
	void syncKeyboardSelection();

public:
	GuiParticle *guiParticles;  // field_25091_h

private:
	bool moveKeyboardSelection(int_t direction);
	bool activateKeyboardSelection();
	bool adjustKeyboardSelection(int_t direction);
	bool handleJavaUiNavigationKey(int_t key);
	void moveMenuCursorToKeyboardSelection();
	void clearKeyboardSelectionFromPointer();
	void handleConsoleJavaUiNavigation();

	GuiButton *selectedButton;
	int_t keyboardSelectedControlIndex;
	GuiTextField *focusedTextField;
};
