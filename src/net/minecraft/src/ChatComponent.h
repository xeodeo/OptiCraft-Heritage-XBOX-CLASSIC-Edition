#pragma once

#include <memory>
#include <string>
#include <vector>

// Java 1.7.10 chat components (net/minecraft/util/IChatComponent, ChatComponentText,
// ChatComponentTranslation, ChatStyle, event/ClickEvent, event/HoverEvent).
//
// Java keeps a tree whose styles point at their parent and flattens it lazily through
// ChatComponentStyle.iterator() (deep copies with the inherited style resolved). The
// HUD only ever needs that flattened form, so here the tree is kept as parsed and
// resolve() produces the runs directly: one run per text piece with its final style.
// Translations are formatted at resolve() time, like Java's ensureInitialized(), so a
// language change re-translates lines already in the chat.
namespace chat
{
struct Component;
using ComponentPtr = std::shared_ptr<Component>;

struct Style
{
	// -1 = inherit from the parent (Java's Boolean null / color null).
	int color = -1;  // 0..15, EnumChatFormatting colour index (the § code digit)
	signed char bold = -1, italic = -1, underlined = -1, strikethrough = -1, obfuscated = -1;
	std::string clickAction;  // open_url, run_command, suggest_command (ClickEvent$Action allowed in chat)
	std::string clickValue;
	std::string hoverAction;  // show_text, show_achievement, show_item
	ComponentPtr hoverValue;

	bool isEmpty() const;
	// Java ChatStyle getters walk to the parent when a field is unset.
	Style inheritFrom(const Style &parent) const;
	// Java 1.7.10 ChatStyle.getFormattingCode (colour, then l, o, n, k, m).
	std::string formattingCode() const;
};

struct Arg
{
	std::string text;     // used when component is null (a plain Object argument in Java)
	ComponentPtr component;
};

struct Component
{
	bool isTranslation = false;
	std::string text;  // ChatComponentText value or ChatComponentTranslation key
	std::vector<Arg> args;
	Style style;
	std::vector<ComponentPtr> siblings;
};

struct Run
{
	std::string text;
	Style style;  // fully resolved (no -1 left in the format fields)
};

ComponentPtr text(const std::string &value);
ComponentPtr translation(const std::string &key, const std::vector<Arg> &args = {});
Arg arg(const std::string &value);
Arg arg(const ComponentPtr &component);

// IChatComponent$Serializer.jsonToComponent. Returns null if the JSON is not a component.
ComponentPtr fromJson(const std::string &json);
// IChatComponent$Serializer.componentToJson (used by the 1.7 translators and /tellraw echo).
std::string toJson(const ComponentPtr &component);

std::vector<Run> resolve(const ComponentPtr &component);
// ChatComponentStyle.getFormattedText / getUnformattedText.
std::string formattedText(const ComponentPtr &component);
std::string unformattedText(const ComponentPtr &component);

// A clickable/hoverable byte range [start, end) of a formatted chat line.
struct Span
{
	int start = 0;
	int end = 0;
	Style style;
};
// Formatted text plus the spans of runs that carry a click or hover event.
std::string formattedTextWithSpans(const ComponentPtr &component, std::vector<Span> &spans);
} // namespace chat
