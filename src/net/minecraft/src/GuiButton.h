#pragma once

#include "Gui.h"
#include <string>

class Minecraft;

// net.minecraft.src.GuiButton
class GuiButton : public Gui
{
public:
	GuiButton(int_t id, int_t x, int_t y, const std::string &text);
	GuiButton(int_t id, int_t x, int_t y, int_t w, int_t h, const std::string &text);
	virtual ~GuiButton() = default;

protected:
	virtual int_t getHoverState(bool hovered);

public:
	virtual void drawButton(Minecraft *mc, int_t mouseX, int_t mouseY);

protected:
	virtual void mouseDragged(Minecraft *mc, int_t mouseX, int_t mouseY);

public:
	virtual void mouseReleased(int_t mouseX, int_t mouseY);
	virtual bool mousePressed(Minecraft *mc, int_t mouseX, int_t mouseY);
	virtual void setKeyboardSelected(bool selected);
	virtual bool adjustKeyboard(Minecraft *mc, int_t direction) { (void)mc; (void)direction; return false; }
	// Java 1.7.10 GuiButton.playPressSound: the sound pressing it makes; nullptr = the screen's
	// usual click (GuiScreen). The Super Secret Settings button plays a random game sound.
	virtual const char *getPressSound(Minecraft *mc) { (void)mc; return nullptr; }

protected:
	int_t width;
	int_t height;

public:
	int_t xPosition;
	int_t yPosition;
	std::string displayString;
	int_t id;
	bool enabled;
	bool enabled2;

protected:
	bool keyboardSelected;

public:

	// Accesores para deteccion de hover (tooltips OptiFine); width/height son protected.
	int_t getButtonWidth() const { return width; }
	int_t getButtonHeight() const { return height; }
	void setButtonSize(int_t w, int_t h) { width = w; height = h; }
	bool isKeyboardSelected() const { return keyboardSelected; }
};
