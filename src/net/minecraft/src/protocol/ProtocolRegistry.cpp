#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace protocol
{

namespace
{

const std::vector<ProtocolDescriptor> &buildProtocolList()
{
	static const std::vector<ProtocolDescriptor> kProtocols = {
	    {kAutoProtocol, "Auto (Detect)", "AUTO", ProtocolEra::Auto, ProtocolFamily::Native125, true, 25565},

	    // 1.6.4 (78) and 1.5.2 (61) without an adapter, then Pre-Netty Legacy through PreNettyLegacyAdapter
	    {kNative164Protocol, "1.6.4", "1.6.4", ProtocolEra::Legacy, ProtocolFamily::Native125, true, 25565},
	    {kNative152Protocol, "1.5.2", "1.5.2", ProtocolEra::Legacy, ProtocolFamily::Native125, true, 25565},
	    {14, "Beta 1.7.3", "b1.7.3", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {17, "Beta 1.8.1", "b1.8.1", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {22, "1.0.0", "1.0", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {23, "1.1", "1.1", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {28, "1.2.3", "1.2.3", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {29, "1.2.5", "1.2.5", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {39, "1.3.2", "1.3.2", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},
	    {51, "1.4.7", "1.4.7", ProtocolEra::Legacy, ProtocolFamily::PreNettyLegacy, true, 25565},

	    // Pre-Flattening Netty (1.7.2 - 1.12.2)
	    {4, "1.7.2 - 1.7.5", "1.7.2", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {kProtocol1710, "1.7.10 (Native)", "1.7.10", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {47, "1.8 - 1.8.9", "1.8.9", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {107, "1.9", "1.9", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {108, "1.9.1", "1.9.1", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {109, "1.9.2", "1.9.2", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {110, "1.9.3 - 1.9.4", "1.9.4", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {210, "1.10 - 1.10.2", "1.10.2", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {315, "1.11", "1.11", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {316, "1.11.1 - 1.11.2", "1.11.2", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {335, "1.12", "1.12", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {338, "1.12.1", "1.12.1", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},
	    {340, "1.12.2", "1.12.2", ProtocolEra::PreFlattening, ProtocolFamily::PreFlatteningNetty, true, 25565},

	    // Post-Flattening Modern Java (1.13 - 26.3)
	    {393, "1.13", "1.13", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {401, "1.13.1", "1.13.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {404, "1.13.2", "1.13.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {477, "1.14", "1.14", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {498, "1.14.4", "1.14.4", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {573, "1.15", "1.15", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {578, "1.15.2", "1.15.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {735, "1.16", "1.16", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {736, "1.16.1", "1.16.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {751, "1.16.2", "1.16.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {753, "1.16.3", "1.16.3", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {754, "1.16.4 - 1.16.5", "1.16.5", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {755, "1.17", "1.17", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {756, "1.17.1", "1.17.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {757, "1.18 - 1.18.1", "1.18.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {758, "1.18.2", "1.18.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {759, "1.19", "1.19", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {760, "1.19.1 - 1.19.2", "1.19.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {761, "1.19.3", "1.19.3", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {762, "1.19.4", "1.19.4", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {763, "1.20 - 1.20.1", "1.20.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {764, "1.20.2", "1.20.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {765, "1.20.3 - 1.20.4", "1.20.4", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {766, "1.20.5 - 1.20.6", "1.20.6", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {767, "1.21 - 1.21.1", "1.21.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {768, "1.21.2 - 1.21.3", "1.21.3", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {769, "1.21.4", "1.21.4", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {770, "1.21.5", "1.21.5", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {771, "1.21.6", "1.21.6", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {772, "1.21.7 - 1.21.8", "1.21.8", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {773, "1.21.9 - 1.21.10", "1.21.10", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {774, "1.21.11", "1.21.11", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {775, "26.1", "26.1", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {776, "26.2", "26.2", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},
	    {777, "26.3", "26.3", ProtocolEra::ModernJava, ProtocolFamily::ModernJava, true, 25565},

	    // Bedrock Edition (RakNet UDP + Offline Auth)
	    {kBedrockAutoProtocol, "Bedrock (Auto UDP)", "BE", ProtocolEra::Bedrock, ProtocolFamily::Bedrock, true, 19132},
	    {kBedrockLatestProtocol, "Bedrock 1.26.x", "BE 1.26", ProtocolEra::Bedrock, ProtocolFamily::Bedrock, true, 19132},
	};
	return kProtocols;
}

// ---------------------------------------------------------------------------
// Clean-room Minecraft JSON Chat Component -> Legacy §-code converter
// Handles: text, extra, translate + with (%s / %1$s / %%), color, style booleans,
// primitive strings, and JSON root arrays [...].
// ---------------------------------------------------------------------------

struct ChatParser
{
	const char *p = nullptr;
	const char *end = nullptr;
	int depth = 0;
	// Optional pattern lookup in the game's .lang files (returns "" when the key is
	// missing). Only the main thread passes it: the table can be reloaded on a language
	// change, and the adapters call this parser from the network thread.
	std::string (*translate)(const std::string &key) = nullptr;

	void skipWs()
	{
		while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
			++p;
	}

	bool peek(char ch)
	{
		skipWs();
		return p < end && *p == ch;
	}

	bool consume(char ch)
	{
		skipWs();
		if (p < end && *p == ch)
		{
			++p;
			return true;
		}
		return false;
	}

	static char colorNameToCode(const std::string &name)
	{
		if (name == "black") return '0';
		if (name == "dark_blue") return '1';
		if (name == "dark_green") return '2';
		if (name == "dark_aqua") return '3';
		if (name == "dark_red") return '4';
		if (name == "dark_purple") return '5';
		if (name == "gold") return '6';
		if (name == "gray") return '7';
		if (name == "dark_gray") return '8';
		if (name == "blue") return '9';
		if (name == "green") return 'a';
		if (name == "aqua") return 'b';
		if (name == "red") return 'c';
		if (name == "light_purple") return 'd';
		if (name == "yellow") return 'e';
		if (name == "white") return 'f';
		if (name == "reset") return 'r';
		return '\0';
	}

	static const char *lookupTranslatePattern(const std::string &key)
	{
		static const std::unordered_map<std::string, const char *> kPatterns = {
		    {"chat.type.text", "<%s> %s"},
		    {"chat.type.announcement", "[%s] %s"},
		    {"chat.type.emote", "* %s %s"},
		    {"chat.type.admin", "[%s: %s]"},
		    {"commands.message.display.incoming", "%s whispers to you: %s"},
		    {"commands.message.display.outgoing", "You whisper to %s: %s"},
		    {"multiplayer.player.joined", "\xC2\xA7" "e%s joined the game"},
		    {"multiplayer.player.left", "\xC2\xA7" "e%s left the game"},
		    {"multiplayer.player.joined.renamed", "\xC2\xA7" "e%s (formerly %s) joined the game"},
		    {"death.attack.player", "%s was slain by %s"},
		    {"death.attack.mob", "%s was slain by %s"},
		    {"death.attack.arrow", "%s was shot by %s"},
		    {"death.attack.fall", "%s hit the ground too hard"},
		    {"death.attack.outOfWorld", "%s fell out of the world"},
		    {"death.attack.drown", "%s drowned"},
		    {"death.attack.lava", "%s tried to swim in lava"},
		    {"death.attack.inFire", "%s went up in flames"},
		    {"death.attack.onFire", "%s burned to death"},
		    {"death.attack.explosion", "%s blew up"},
		    {"death.attack.explosion.player", "%s was blown up by %s"},
		    {"death.attack.generic", "%s died"},
		    {"chat.cannotSend", "\xC2\xA7" "cCannot send chat message"},
		    {"multiplayer.disconnect.kicked", "Kicked by an operator."},
		    {"multiplayer.disconnect.server_shutdown", "Server closed"},
		    {"disconnect.timeout", "Timed out"},
		};
		auto it = kPatterns.find(key);
		return it != kPatterns.end() ? it->second : nullptr;
	}

	std::string formatTranslation(const std::string &key, const std::vector<std::string> &args)
	{
		std::string localized;
		if (translate != nullptr)
			localized = translate(key);
		const char *pat = !localized.empty() ? localized.c_str() : lookupTranslatePattern(key);
		if (pat == nullptr)
		{
			// If key already looks like a format string or has placeholders, format it;
			// otherwise emit readable fallback `[key] arg0 arg1...` or arg join.
			if (key.find("%s") != std::string::npos || key.find("%1$s") != std::string::npos)
				pat = key.c_str();
			else if (args.empty())
				return key;
			else
			{
				std::string out = key;
				for (const std::string &a : args)
				{
					out.push_back(' ');
					out += a;
				}
				return out;
			}
		}

		std::string out;
		std::size_t nextArg = 0;
		for (std::size_t i = 0; pat[i] != '\0'; ++i)
		{
			if (pat[i] != '%')
			{
				out.push_back(pat[i]);
				continue;
			}
			if (pat[i + 1] == '%')
			{
				out.push_back('%');
				++i;
				continue;
			}
			// Java String.format placeholders: %s, %d, %f, %.2f and the indexed %1$s / %2$d.
			// Java 1.6.4 .lang patterns use %d/%f for numbers (commands.give.success "Given %s
			// (ID %d) * %d to %s", commands.tp "%.2f"), and the JSON arguments arrive already
			// as text, so every conversion just inserts the argument.
			{
				std::size_t j = i + 1;
				std::size_t argIndex = static_cast<std::size_t>(-1);
				if (std::isdigit(static_cast<unsigned char>(pat[j])) && pat[j + 1] == '$')
				{
					argIndex = static_cast<std::size_t>(pat[j] - '1');
					j += 2;
				}
				if (pat[j] == '.')
				{
					++j;
					while (std::isdigit(static_cast<unsigned char>(pat[j])))
						++j;
				}
				if (pat[j] == 's' || pat[j] == 'd' || pat[j] == 'f')
				{
					const std::size_t idx = (argIndex != static_cast<std::size_t>(-1)) ? argIndex : nextArg++;
					if (idx < args.size())
						out += args[idx];
					i = j;
					continue;
				}
			}
			out.push_back(pat[i]);
		}
		return out;
	}

	std::string readString()
	{
		skipWs();
		if (p >= end || *p != '"')
			return {};
		++p;
		std::string out;
		while (p < end && *p != '"')
		{
			if (*p == '\\' && p + 1 < end)
			{
				++p;
				switch (*p)
				{
				case 'n': out.push_back('\n'); break;
				case 'r': out.push_back('\r'); break;
				case 't': out.push_back('\t'); break;
				case '\\':
				case '"':
				case '/': out.push_back(*p); break;
				case 'u':
					if (p + 4 < end)
					{
						char hex[5] = {p[1], p[2], p[3], p[4], 0};
						const unsigned long cp = std::strtoul(hex, nullptr, 16);
						if (cp == 0x00A7ul)
							out += "\xC2\xA7"; // UTF-8 §
						else if (cp < 0x80ul)
							out.push_back(static_cast<char>(cp));
						else if (cp < 0x800ul)
						{
							out.push_back(static_cast<char>(0xC0ul | (cp >> 6)));
							out.push_back(static_cast<char>(0x80ul | (cp & 0x3Ful)));
						}
						else
						{
							out.push_back(static_cast<char>(0xE0ul | (cp >> 12)));
							out.push_back(static_cast<char>(0x80ul | ((cp >> 6) & 0x3Ful)));
							out.push_back(static_cast<char>(0x80ul | (cp & 0x3Ful)));
						}
						p += 4;
					}
					break;
				default: out.push_back(*p); break;
				}
				++p;
			}
			else
			{
				out.push_back(*p++);
			}
		}
		if (p < end && *p == '"')
			++p;
		return out;
	}

	bool readBoolOrSkip(bool &valOut)
	{
		skipWs();
		if (p + 4 <= end && std::memcmp(p, "true", 4) == 0)
		{
			p += 4;
			valOut = true;
			return true;
		}
		if (p + 5 <= end && std::memcmp(p, "false", 5) == 0)
		{
			p += 5;
			valOut = false;
			return true;
		}
		skipValue();
		return false;
	}

	// End of a list element. Broken JSON such as "[}" leaves an element that takes no
	// characters: without this step the list loops never ended and the network thread hung
	// on one bad chat packet.
	void endElement(const char *before)
	{
		(void)consume(',');
		if (p == before && p < end)
			++p;
	}

	void skipValue()
	{
		if (depth > 20)
		{
			p = end;
			return;
		}
		skipWs();
		if (p >= end)
			return;
		if (*p == '"')
		{
			(void)readString();
			return;
		}
		if (*p == '{')
		{
			++depth;
			++p;
			while (p < end && !consume('}'))
			{
				if (peek('"'))
				{
					(void)readString();
					(void)consume(':');
					skipValue();
				}
				else
					++p;
				(void)consume(',');
			}
			--depth;
			return;
		}
		if (*p == '[')
		{
			++depth;
			++p;
			while (p < end && !consume(']'))
			{
				const char *before = p;
				skipValue();
				endElement(before);
			}
			--depth;
			return;
		}
		while (p < end && *p != ',' && *p != '}' && *p != ']')
			++p;
	}

	std::string parseComponent()
	{
		if (depth > 16)
		{
			skipValue();
			return {};
		}
		skipWs();
		if (p >= end)
			return {};

		if (*p == '"')
			return readString();

		if (*p == '[')
		{
			++depth;
			++p;
			std::string out;
			while (p < end && !consume(']'))
			{
				const char *before = p;
				out += parseComponent();
				endElement(before);
			}
			--depth;
			return out;
		}

		if (*p == '{')
		{
			++depth;
			++p;
			std::string text;
			std::string translateKey;
			std::vector<std::string> withArgs;
			std::string extraText;
			std::string prefixCodes;

			while (p < end && !consume('}'))
			{
				if (!peek('"'))
				{
					++p;
					continue;
				}
				const std::string key = readString();
				if (!consume(':'))
					break;

				if (key == "text")
				{
					text = peek('"') ? readString() : parseComponent();
				}
				else if (key == "translate")
				{
					translateKey = peek('"') ? readString() : parseComponent();
				}
				// "with" is 1.7+; Java 1.6.4 ChatMessageComponent calls the arguments "using".
				else if ((key == "with" || key == "using") && peek('['))
				{
					++p;
					while (p < end && !consume(']'))
					{
						const char *before = p;
						withArgs.push_back(parseComponent());
						endElement(before);
					}
				}
				else if (key == "extra" && peek('['))
				{
					++p;
					while (p < end && !consume(']'))
					{
						const char *before = p;
						extraText += parseComponent();
						endElement(before);
					}
				}
				else if (key == "color" && peek('"'))
				{
					const char code = colorNameToCode(readString());
					if (code != '\0')
					{
						prefixCodes += "\xC2\xA7";
						prefixCodes.push_back(code);
					}
				}
				else if (key == "bold")
				{
					bool b = false;
					if (readBoolOrSkip(b) && b)
						prefixCodes += "\xC2\xA7l";
				}
				else if (key == "italic")
				{
					bool b = false;
					if (readBoolOrSkip(b) && b)
						prefixCodes += "\xC2\xA7o";
				}
				else if (key == "underlined")
				{
					bool b = false;
					if (readBoolOrSkip(b) && b)
						prefixCodes += "\xC2\xA7n";
				}
				else if (key == "strikethrough")
				{
					bool b = false;
					if (readBoolOrSkip(b) && b)
						prefixCodes += "\xC2\xA7m";
				}
				else if (key == "obfuscated")
				{
					bool b = false;
					if (readBoolOrSkip(b) && b)
						prefixCodes += "\xC2\xA7k";
				}
				else
				{
					skipValue();
				}
				(void)consume(',');
			}

			--depth;
			std::string body = !translateKey.empty()
			    ? formatTranslation(translateKey, withArgs)
			    : text;
			return prefixCodes + body + extraText;
		}

		// Bare number/boolean fallback
		const char *start = p;
		while (p < end && *p != ',' && *p != '}' && *p != ']')
			++p;
		return std::string(start, static_cast<std::size_t>(p - start));
	}
};

} // namespace

const std::vector<ProtocolDescriptor> &allProtocols()
{
	return buildProtocolList();
}

std::vector<const ProtocolDescriptor *> protocolsInEra(ProtocolEra era)
{
	std::vector<const ProtocolDescriptor *> out;
	for (const auto &d : buildProtocolList())
	{
		if (d.era == era || era == ProtocolEra::Auto)
			out.push_back(&d);
	}
	return out;
}

const ProtocolDescriptor *findProtocol(int id)
{
	for (const auto &d : buildProtocolList())
	{
		if (d.id == id)
			return &d;
	}
	return nullptr;
}

bool isBedrockProtocol(int id)
{
	return id >= kBedrockAutoProtocol;
}

bool isPreNettyProtocol(int id)
{
	switch (id)
	{
	case 14: case 17: case 18: case 22: case 23: case 28: case 29:
	case 39: case 49: case 51: case 60: case 73: case 74:
		// 78 (1.6.4) and 61 (1.5.2) are native in this build, not PreNetty.
		return true;
	default:
		break;
	}
	const ProtocolDescriptor *d = findProtocol(id);
	return d != nullptr && d->family == ProtocolFamily::PreNettyLegacy;
}

bool isPreFlatteningNettyProtocol(int id)
{
	if (id == 4 || id == 5 || id == 47 || (id >= 107 && id <= 340))
		return true;
	const ProtocolDescriptor *d = findProtocol(id);
	return d != nullptr && d->family == ProtocolFamily::PreFlatteningNetty;
}

bool isModernJavaProtocol(int id)
{
	return id >= 393 && id < kBedrockAutoProtocol;
}

ProtocolCapabilities capabilitiesForProtocol(int id)
{
	ProtocolCapabilities caps;
	if (isNativeWireProtocol(id) || id == kAutoProtocol)
	{
		caps.family = ProtocolFamily::Native125;
		caps.maxWorldHeight = 256;
		return caps;
	}
	if (isBedrockProtocol(id))
	{
		caps.family = ProtocolFamily::Bedrock;
		caps.usesCustomTransport = true;
		caps.needsClientYOffset = true;
		caps.supportsTcpEncryption = false;
		caps.maxWorldHeight = 256;
		caps.minWorldY = 0;
		return caps;
	}
	if (isModernJavaProtocol(id))
	{
		caps.family = ProtocolFamily::ModernJava;
		caps.needsClientYOffset = true;
		caps.maxWorldHeight = 256; // Safely clipped [0..255] per Heritage chunk storage
		return caps;
	}
	if (isPreFlatteningNettyProtocol(id))
	{
		caps.family = ProtocolFamily::PreFlatteningNetty;
		caps.needsClientYOffset = (id >= 47); // 1.7.x sends eye-level like 1.2.5; 1.8+ sends foot Y
		caps.maxWorldHeight = 256;
		return caps;
	}
	if (isPreNettyProtocol(id))
	{
		caps.family = ProtocolFamily::PreNettyLegacy;
		caps.needsClientYOffset = false;
		caps.maxWorldHeight = (id <= 23) ? 128 : 256;
		return caps;
	}
	return caps;
}

int nextProtocolInList(int currentId, int delta)
{
	const auto &list = buildProtocolList();
	if (list.empty())
		return kDefaultProtocol;
	std::size_t idx = 0;
	for (std::size_t i = 0; i < list.size(); ++i)
	{
		if (list[i].id == currentId)
		{
			idx = i;
			break;
		}
	}
	const std::ptrdiff_t n = static_cast<std::ptrdiff_t>(list.size());
	const std::ptrdiff_t nextIdx = ((static_cast<std::ptrdiff_t>(idx) + delta) % n + n) % n;
	return list[static_cast<std::size_t>(nextIdx)].id;
}

int canonicalOcProtoId(int javaProtocolId)
{
	if (javaProtocolId <= 393) return 393;
	if (javaProtocolId <= 404) return 404;
	if (javaProtocolId <= 498) return 477;
	if (javaProtocolId <= 578) return 573;
	if (javaProtocolId <= 736) return 735;
	if (javaProtocolId <= 754) return 751;
	if (javaProtocolId <= 756) return 755;
	if (javaProtocolId <= 758) return 757;
	if (javaProtocolId <= 760) return 759;
	if (javaProtocolId >= 777) return 777;
	return javaProtocolId;
}

std::string chatJsonToLegacy(const std::string &json, std::string (*translate)(const std::string &key))
{
	if (json.empty())
		return {};
	const char *p = json.data();
	const char *end = p + json.size();
	while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
		++p;
	if (p == end)
		return {};
	if (*p != '{' && *p != '[' && *p != '"')
		return json; // Plain text passthrough
	ChatParser parser{p, end, 0};
	parser.translate = translate;
	return parser.parseComponent();
}

} // namespace protocol
