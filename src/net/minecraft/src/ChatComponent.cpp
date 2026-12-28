#include "ChatComponent.h"

#include <cstdio>
#include <cstdlib>

#include "AuthJson.h"
#include "StatCollector.h"

namespace chat
{
namespace
{
const char *const kSection = "\xc2\xa7";

// EnumChatFormatting names (Java 1.7.10 EnumChatFormatting.java), colour index = § digit.
const char *const kColorNames[16] = {
	"black", "dark_blue", "dark_green", "dark_aqua", "dark_red", "dark_purple", "gold", "gray",
	"dark_gray", "blue", "green", "aqua", "red", "light_purple", "yellow", "white"};

int colorFromName(const std::string &name)
{
	for (int i = 0; i < 16; ++i)
		if (name == kColorNames[i]) return i;
	return -1;
}

char hexDigit(int v) { return static_cast<char>(v < 10 ? '0' + v : 'a' + v - 10); }

signed char pick(signed char own, signed char parent) { return own >= 0 ? own : parent; }

bool jsonBool(const AuthJson::Value &v)
{
	// Gson getAsBoolean on a string parses "true"; on a number it throws. Be lenient.
	if (v.type == AuthJson::Value::Type::Bool) return v.boolean;
	if (v.type == AuthJson::Value::Type::String) return v.text == "true";
	return false;
}

std::string jsonString(const AuthJson::Value &v)
{
	// Gson getAsString on a primitive: numbers and booleans become their text.
	switch (v.type)
	{
		case AuthJson::Value::Type::String: return v.text;
		case AuthJson::Value::Type::Bool: return v.boolean ? "true" : "false";
		case AuthJson::Value::Type::Number:
		{
			char buf[40];
			const long long i = static_cast<long long>(v.number);
			if (static_cast<double>(i) == v.number)
				std::snprintf(buf, sizeof(buf), "%lld", i);
			else
				std::snprintf(buf, sizeof(buf), "%g", v.number);
			return buf;
		}
		default: return std::string();
	}
}

ComponentPtr fromValue(const AuthJson::Value &v);

void readStyle(const AuthJson::Value &obj, Style &s)
{
	if (const AuthJson::Value *m = obj.member("bold")) s.bold = jsonBool(*m) ? 1 : 0;
	if (const AuthJson::Value *m = obj.member("italic")) s.italic = jsonBool(*m) ? 1 : 0;
	if (const AuthJson::Value *m = obj.member("underlined")) s.underlined = jsonBool(*m) ? 1 : 0;
	if (const AuthJson::Value *m = obj.member("strikethrough")) s.strikethrough = jsonBool(*m) ? 1 : 0;
	if (const AuthJson::Value *m = obj.member("obfuscated")) s.obfuscated = jsonBool(*m) ? 1 : 0;
	if (const AuthJson::Value *m = obj.member("color")) s.color = colorFromName(jsonString(*m));
	if (const AuthJson::Value *ce = obj.member("clickEvent"))
	{
		const AuthJson::Value *a = ce->member("action");
		const AuthJson::Value *val = ce->member("value");
		if (a && val)
		{
			// ClickEvent$Action.shouldAllowInChat: open_file and twitch_user_info are refused.
			const std::string action = jsonString(*a);
			if (action == "open_url" || action == "run_command" || action == "suggest_command")
			{
				s.clickAction = action;
				s.clickValue = jsonString(*val);
			}
		}
	}
	if (const AuthJson::Value *he = obj.member("hoverEvent"))
	{
		const AuthJson::Value *a = he->member("action");
		const AuthJson::Value *val = he->member("value");
		if (a && val)
		{
			const std::string action = jsonString(*a);
			ComponentPtr value = fromValue(*val);
			if (value && (action == "show_text" || action == "show_achievement" || action == "show_item"))
			{
				s.hoverAction = action;
				s.hoverValue = value;
			}
		}
	}
}

ComponentPtr fromValue(const AuthJson::Value &v)
{
	using T = AuthJson::Value::Type;
	if (v.type == T::String || v.type == T::Number || v.type == T::Bool)
		return text(jsonString(v));
	if (v.type == T::Array)
	{
		// IChatComponent$Serializer: the first element is the parent, the rest its siblings.
		ComponentPtr first;
		for (const AuthJson::Value &e : v.array)
		{
			ComponentPtr c = fromValue(e);
			if (!c) continue;
			if (!first)
				first = c;
			else
				first->siblings.push_back(c);
		}
		return first;
	}
	if (v.type != T::Object) return nullptr;

	ComponentPtr c;
	if (const AuthJson::Value *t = v.member("text"))
		c = text(jsonString(*t));
	else if (const AuthJson::Value *key = v.member("translate"))
	{
		c = translation(jsonString(*key));
		if (const AuthJson::Value *with = v.member("with"))
		{
			for (const AuthJson::Value &e : with->array)
			{
				ComponentPtr a = fromValue(e);
				// Plain unstyled text arguments become Strings in Java.
				if (a && !a->isTranslation && a->style.isEmpty() && a->siblings.empty())
					c->args.push_back(arg(a->text));
				else
					c->args.push_back(arg(a));
			}
		}
	}
	else
		return nullptr;

	if (const AuthJson::Value *extra = v.member("extra"))
		for (const AuthJson::Value &e : extra->array)
			if (ComponentPtr s = fromValue(e)) c->siblings.push_back(s);
	readStyle(v, c->style);
	return c;
}

void writeStyle(const Style &s, std::string &out)
{
	auto flag = [&out](const char *name, signed char v) {
		if (v >= 0) out += std::string("\"") + name + "\":" + (v ? "true" : "false") + ",";
	};
	flag("bold", s.bold);
	flag("italic", s.italic);
	flag("underlined", s.underlined);
	flag("strikethrough", s.strikethrough);
	flag("obfuscated", s.obfuscated);
	if (s.color >= 0 && s.color < 16) out += std::string("\"color\":\"") + kColorNames[s.color] + "\",";
	if (!s.clickAction.empty())
		out += "\"clickEvent\":{\"action\":\"" + s.clickAction + "\",\"value\":\"" + AuthJson::escape(s.clickValue) + "\"},";
	if (!s.hoverAction.empty() && s.hoverValue)
		out += "\"hoverEvent\":{\"action\":\"" + s.hoverAction + "\",\"value\":" + toJson(s.hoverValue) + "},";
}

// Java String.format on the literal pieces of a translation: only %n matters in practice.
std::string formatLiteral(const std::string &s)
{
	std::string out;
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '%' && i + 1 < s.size() && s[i + 1] == 'n')
		{
			out += '\n';
			++i;
		}
		else
			out += s[i];
	}
	return out;
}

void emit(std::vector<Run> &runs, const std::string &textValue, const Style &style)
{
	if (textValue.empty()) return;
	runs.push_back(Run{textValue, style});
}

void walk(const ComponentPtr &c, const Style &inherited, std::vector<Run> &runs, int depth);

// ChatComponentTranslation.initializeFromFormat: %s, %N$s and %% over the translated key.
void walkTranslation(const Component &c, const Style &style, std::vector<Run> &runs, int depth)
{
	std::string format;
	if (StatCollector::canTranslate(c.text))
		format = StatCollector::translateToLocal(c.text);
	else if (c.text == "chat.type.text")
		format = "<%s> %s";
	else if (c.text == "chat.type.announcement")
		format = "[%s] %s";
	else if (c.text == "chat.type.emote")
		format = "* %s %s";
	else if (!c.args.empty())
	{
		// Java prints the bare key when a server sends one we have no string for; showing
		// the arguments keeps plugin messages with private keys readable.
		for (size_t i = 0; i < c.args.size(); ++i)
			format += i ? " %s" : "%s";
	}
	else
		format = c.text;
	size_t pos = 0;
	int nextArg = 0;
	auto argRun = [&](int index) {
		if (index < 0 || index >= static_cast<int>(c.args.size()))
			return false;
		const Arg &a = c.args[static_cast<size_t>(index)];
		if (a.component)
			walk(a.component, style, runs, depth + 1);
		else
			emit(runs, a.text, style);
		return true;
	};
	std::string literal;
	while (pos < format.size())
	{
		const char ch = format[pos];
		if (ch != '%')
		{
			literal += ch;
			++pos;
			continue;
		}
		// %(?:(\d+)\$)?([A-Za-z%]|$)
		size_t p = pos + 1;
		int explicitIndex = -1;
		size_t digitsEnd = p;
		while (digitsEnd < format.size() && format[digitsEnd] >= '0' && format[digitsEnd] <= '9') ++digitsEnd;
		if (digitsEnd > p && digitsEnd < format.size() && format[digitsEnd] == '$')
		{
			explicitIndex = std::atoi(format.substr(p, digitsEnd - p).c_str()) - 1;
			p = digitsEnd + 1;
		}
		// Java's StringTranslate turns %d, %f and %.2f into %s when it loads the language
		// ("%(\d+\$)?[\d\.]*[df]"). Our table keeps them, so accept them here: without this
		// "Teleported %s to %.2f,..." showed its key.
		size_t numeric = p;
		while (numeric < format.size() && ((format[numeric] >= '0' && format[numeric] <= '9') || format[numeric] == '.')) ++numeric;
		if (numeric < format.size() && (format[numeric] == 'd' || format[numeric] == 'f'))
			p = numeric;
		const char conv = p < format.size() ? format[p] : '\0';
		emit(runs, formatLiteral(literal), style);
		literal.clear();
		if (conv == '%')
		{
			emit(runs, "%", style);
		}
		else if (conv == 's' || conv == 'd' || conv == 'f')
		{
			const int index = explicitIndex >= 0 ? explicitIndex : nextArg++;
			if (!argRun(index))
			{
				// ChatComponentTranslationFormatException: Java retries with the fallback
				// language and then shows the key. Show the raw format instead of dropping text.
				emit(runs, format.substr(pos, p + 1 - pos), style);
			}
		}
		else
		{
			// Unsupported conversion: Java gives up on the whole translation and prints
			// the key (ChatComponentTranslation.getUnformattedTextForChat catch path).
			runs.push_back(Run{c.text, style});
			return;
		}
		pos = (conv == '\0') ? format.size() : p + 1;
	}
	emit(runs, formatLiteral(literal), style);
}

void walk(const ComponentPtr &c, const Style &inherited, std::vector<Run> &runs, int depth)
{
	if (!c || depth > 32) return;  // depth guard: hostile JSON from a server
	const Style style = c->style.inheritFrom(inherited);
	if (c->isTranslation)
		walkTranslation(*c, style, runs, depth);
	else
		emit(runs, c->text, style);
	for (const ComponentPtr &s : c->siblings)
		walk(s, style, runs, depth + 1);
}
} // namespace

bool Style::isEmpty() const
{
	return color < 0 && bold < 0 && italic < 0 && underlined < 0 && strikethrough < 0 && obfuscated < 0 &&
	       clickAction.empty() && hoverAction.empty();
}

Style Style::inheritFrom(const Style &parent) const
{
	Style r = *this;
	if (r.color < 0) r.color = parent.color;
	r.bold = pick(bold, parent.bold);
	r.italic = pick(italic, parent.italic);
	r.underlined = pick(underlined, parent.underlined);
	r.strikethrough = pick(strikethrough, parent.strikethrough);
	r.obfuscated = pick(obfuscated, parent.obfuscated);
	if (r.clickAction.empty())
	{
		r.clickAction = parent.clickAction;
		r.clickValue = parent.clickValue;
	}
	if (r.hoverAction.empty())
	{
		r.hoverAction = parent.hoverAction;
		r.hoverValue = parent.hoverValue;
	}
	return r;
}

std::string Style::formattingCode() const
{
	std::string s;
	if (color >= 0 && color < 16)
	{
		s += kSection;
		s += hexDigit(color);
	}
	if (bold > 0) s += std::string(kSection) + "l";
	if (italic > 0) s += std::string(kSection) + "o";
	if (underlined > 0) s += std::string(kSection) + "n";
	if (obfuscated > 0) s += std::string(kSection) + "k";
	if (strikethrough > 0) s += std::string(kSection) + "m";
	return s;
}

ComponentPtr text(const std::string &value)
{
	ComponentPtr c = std::make_shared<Component>();
	c->text = value;
	return c;
}

ComponentPtr translation(const std::string &key, const std::vector<Arg> &args)
{
	ComponentPtr c = std::make_shared<Component>();
	c->isTranslation = true;
	c->text = key;
	c->args = args;
	return c;
}

Arg arg(const std::string &value)
{
	Arg a;
	a.text = value;
	return a;
}

Arg arg(const ComponentPtr &component)
{
	Arg a;
	a.component = component;
	return a;
}

ComponentPtr fromJson(const std::string &json)
{
	AuthJson::Value root;
	if (!AuthJson::parse(json, root)) return nullptr;
	return fromValue(root);
}

std::string toJson(const ComponentPtr &c)
{
	if (!c) return "\"\"";
	if (!c->isTranslation && c->style.isEmpty() && c->siblings.empty())
		return "\"" + AuthJson::escape(c->text) + "\"";
	std::string out = "{";
	writeStyle(c->style, out);
	if (!c->siblings.empty())
	{
		out += "\"extra\":[";
		for (size_t i = 0; i < c->siblings.size(); ++i)
		{
			if (i) out += ",";
			out += toJson(c->siblings[i]);
		}
		out += "],";
	}
	if (!c->isTranslation)
		out += "\"text\":\"" + AuthJson::escape(c->text) + "\"";
	else
	{
		out += "\"translate\":\"" + AuthJson::escape(c->text) + "\"";
		if (!c->args.empty())
		{
			out += ",\"with\":[";
			for (size_t i = 0; i < c->args.size(); ++i)
			{
				if (i) out += ",";
				out += c->args[i].component ? toJson(c->args[i].component) : "\"" + AuthJson::escape(c->args[i].text) + "\"";
			}
			out += "]";
		}
	}
	out += "}";
	return out;
}

std::vector<Run> resolve(const ComponentPtr &component)
{
	std::vector<Run> runs;
	walk(component, Style(), runs, 0);
	return runs;
}

std::string formattedText(const ComponentPtr &component)
{
	std::vector<Span> unused;
	return formattedTextWithSpans(component, unused);
}

std::string unformattedText(const ComponentPtr &component)
{
	std::string out;
	for (const Run &r : resolve(component)) out += r.text;
	return out;
}

std::string formattedTextWithSpans(const ComponentPtr &component, std::vector<Span> &spans)
{
	std::string out;
	for (const Run &r : resolve(component))
	{
		out += r.style.formattingCode();
		const int start = static_cast<int>(out.size());
		out += r.text;
		if (!r.style.clickAction.empty() || !r.style.hoverAction.empty())
			spans.push_back(Span{start, static_cast<int>(out.size()), r.style});
		out += kSection;
		out += "r";
	}
	return out;
}
} // namespace chat
