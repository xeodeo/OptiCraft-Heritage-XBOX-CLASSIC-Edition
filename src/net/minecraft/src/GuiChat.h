#pragma once

#include "GuiScreen.h"
#include <string>
#include <vector>

class GuiTextField;

// net.minecraft.src.GuiChat
class GuiChat : public GuiScreen
{
public:
	GuiChat();
	explicit GuiChat(const std::string &initialMessage);
	~GuiChat() override;

	void initGui() override;
	void onGuiClosed() override;
	void updateScreen() override;
	void handleMouseInput() override;
	void confirmClicked(bool confirmed, int_t id) override;
	void completePlayerName();
	// Java 1.7.10 GuiChat.onAutocompleteResponse: the server's matches for the word typed.
	// checkWord: a reply was lost before, so this one may belong to an older question.
	void onAutocompleteResponse(const std::vector<std::string> &matches, bool checkWord);
	void getSentHistory(int_t direction);

protected:
	bool usesSpecializedMenuNavigation() const override;
	void handleSpecializedMenuInput() override;
	void keyTyped(char_t c, int_t key) override;
	void mouseClicked(int_t x, int_t y, int_t button) override;

public:
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
	std::string getMessage() const;
	void setMessage(const std::string &message);

private:
	void collectAutocompleteCandidates(std::vector<std::string> &out, int_t &outWordStart) const;
	void updateLiveSuggestions();
	bool serverCompletes() const;
	bool autocompleteStillApplies() const;
	int_t currentWordStart() const;
	void submitCurrentMessage();
	// Java 1.7.10 GuiChat.mouseClicked: ClickEvent of a chat component.
	bool handleComponentClick(int_t rawMouseX, int_t rawMouseY);
	// Java 1.7.10 GuiChat.drawScreen: HoverEvent tooltip of a chat component.
	void drawComponentHover(int_t mouseX, int_t mouseY);
	void drawHoveringLines(const std::vector<std::string> &lines, int_t x, int_t y);

	std::string historyBuffer;
	int_t sentHistoryCursor;
	bool playerNamesFound;
	// Java 1.7.10: a request to the server is on its way. The answer only counts for the text
	// and the cursor it was asked with; updateScreen gives up on it otherwise, or after 5 s.
	bool waitingOnAutocomplete = false;
	std::string autocompleteText;
	int_t autocompleteCursor = 0;
	int_t autocompleteTicks = 0;
	bool suggestionPicked = false; // the player moved to one in the list: use it, do not ask
	int_t autocompleteIndex;
	// Usuario 28-11: sugerencias con navegacion arriba/abajo. Cuando el popup
	// esta visible, el stick/cruceta mueve este cursor y el boton completar
	// usa la sugerencia resaltada en vez de ciclar siempre desde 0.
	int_t suggestionCursor;
	// Inicio de la palabra bajo cursor cuando se abrio la sesion actual de
	// autocomplete. Se guarda para que al ciclar (segundo pulso de completar)
	// se borre desde aqui en vez de solo la ultima palabra.
	int_t autocompleteWordStart;
	std::vector<std::string> autocompleteNames;
	std::vector<std::string> liveSuggestions;
	int_t dpadScrollHoldTicks;
	std::string pendingUrl;
	GuiTextField *messageField;
	std::string initialMessage;
};
