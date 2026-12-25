#pragma once

#include <string>
#include <vector>
#include "java/Type.h"
#include "ChatComponent.h"

// net.minecraft.src.ChatLine
class ChatLine
{
public:
	ChatLine(const std::string &s) : message(s), updateCounter(0) {}

	std::string message;
	int_t updateCounter;
	// Java 1.7.10 GuiNewChat keeps the IChatComponent of each line so clicks and hovers
	// find their ClickEvent/HoverEvent. Here only the byte ranges of `message` that carry
	// an event are kept (empty for plain text lines).
	std::vector<chat::Span> spans;

	const chat::Span *spanAt(size_t byteOffset) const
	{
		for (const chat::Span &s : spans)
			if (byteOffset >= static_cast<size_t>(s.start) && byteOffset < static_cast<size_t>(s.end))
				return &s;
		return nullptr;
	}
};
