#include "JsonToNBT.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <memory>
#include <vector>

#include "NBTTagByte.h"
#include "NBTTagCompound.h"
#include "NBTTagDouble.h"
#include "NBTTagFloat.h"
#include "NBTTagInt.h"
#include "NBTTagIntArray.h"
#include "NBTTagList.h"
#include "NBTTagLong.h"
#include "NBTTagShort.h"
#include "NBTTagString.h"

// Literal port of Java 1.7.10 net/minecraft/nbt/JsonToNBT.java (+ $Any/$Compound/$List/
// $Primitive). Java's String.matches() regexes are hand-written below instead of
// std::regex: same languages, no regex engine in the XBE.
namespace
{
bool isWs(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

std::string trim(const std::string &s)
{
	// Java String.trim(): strips chars <= ' '.
	size_t b = 0, e = s.size();
	while (b < e && static_cast<unsigned char>(s[b]) <= ' ') ++b;
	while (e > b && static_cast<unsigned char>(s[e - 1]) <= ' ') --e;
	return s.substr(b, e - b);
}

bool startsWith(const std::string &s, char c) { return !s.empty() && s.front() == c; }
bool endsWith(const std::string &s, char c) { return !s.empty() && s.back() == c; }

size_t signLen(const std::string &s) { return (!s.empty() && (s[0] == '-' || s[0] == '+')) ? 1 : 0; }

// [-+]?[0-9]+
bool isInteger(const std::string &s)
{
	const size_t b = signLen(s);
	if (s.size() <= b) return false;
	for (size_t i = b; i < s.size(); ++i)
		if (s[i] < '0' || s[i] > '9') return false;
	return true;
}

// [-+]?[0-9]*\.?[0-9]+
bool isDecimal(const std::string &s)
{
	const size_t b = signLen(s);
	if (s.size() <= b) return false;
	bool dot = false;
	for (size_t i = b; i < s.size(); ++i)
	{
		if (s[i] == '.')
		{
			if (dot) return false;
			dot = true;
		}
		else if (s[i] < '0' || s[i] > '9')
			return false;
	}
	return s.back() >= '0' && s.back() <= '9';
}

// Java writes the suffix class as [d|D] etc., so '|' also matches; kept.
bool hasSuffix(const std::string &s, char lower)
{
	if (s.empty()) return false;
	const char c = s.back();
	return c == lower || c == static_cast<char>(std::toupper(static_cast<unsigned char>(lower))) || c == '|';
}

struct NumberFormatError {};

bool equalsIgnoreCase(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i]; ++i)
		if (std::tolower(static_cast<unsigned char>(a[i])) != b[i]) return false;
	return i == a.size() && b[i] == 0;
}

long long parseLongRange(const std::string &s, long long lo, long long hi)
{
	// Java's parseX accept a leading '+'. strtoll does too.
	if (!isInteger(s)) throw NumberFormatError();
	errno = 0;
	char *end = nullptr;
	const long long v = std::strtoll(s.c_str(), &end, 10);
	if (errno == ERANGE || end == nullptr || *end != '\0' || v < lo || v > hi) throw NumberFormatError();
	return v;
}

double parseDoubleJava(const std::string &s)
{
	char *end = nullptr;
	const double v = std::strtod(s.c_str(), &end);
	if (end == nullptr || *end != '\0' || s.empty()) throw NumberFormatError();
	return v;
}

std::string replaceEscapedQuotes(const std::string &s)
{
	// replaceAll("\\\\\"", "\""): \" -> "
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '"')
		{
			out += '"';
			++i;
		}
		else
			out += s[i];
	}
	return out;
}

std::vector<std::string> splitComma(const std::string &s)
{
	// Java String.split(","): trailing empty strings are dropped.
	std::vector<std::string> parts;
	size_t start = 0;
	for (;;)
	{
		const size_t p = s.find(',', start);
		if (p == std::string::npos)
		{
			parts.push_back(s.substr(start));
			break;
		}
		parts.push_back(s.substr(start, p - start));
		start = p + 1;
	}
	while (!parts.empty() && parts.back().empty()) parts.pop_back();
	return parts;
}

NBTBase *primitiveTag(std::string value)
{
	try
	{
		const std::string body = value.size() > 1 ? value.substr(0, value.size() - 1) : std::string();
		if (hasSuffix(value, 'd') && isDecimal(body))
			return new NBTTagDouble(parseDoubleJava(body));
		if (hasSuffix(value, 'f') && isDecimal(body))
			return new NBTTagFloat(static_cast<float>(parseDoubleJava(body)));
		if (hasSuffix(value, 'b') && isInteger(body))
			return new NBTTagByte(static_cast<byte_t>(parseLongRange(body, -128, 127)));
		if (hasSuffix(value, 'l') && isInteger(body))
			return new NBTTagLong(static_cast<long_t>(parseLongRange(body, LLONG_MIN, LLONG_MAX)));
		if (hasSuffix(value, 's') && isInteger(body))
			return new NBTTagShort(static_cast<short_t>(parseLongRange(body, -32768, 32767)));
		if (isInteger(value))
			return new NBTTagInt(static_cast<int_t>(parseLongRange(value, INT_MIN, INT_MAX)));
		if (isDecimal(value))
			return new NBTTagDouble(parseDoubleJava(value));
		if (equalsIgnoreCase(value, "true"))
			return new NBTTagByte(1);
		if (equalsIgnoreCase(value, "false"))
			return new NBTTagByte(0);
		if (startsWith(value, '[') && endsWith(value, ']'))
		{
			if (value.size() > 2)
			{
				const std::string inner = value.substr(1, value.size() - 2);
				const std::vector<std::string> parts = splitComma(inner);
				try
				{
					std::vector<int_t> ints;
					if (parts.size() <= 1)
						ints.push_back(static_cast<int_t>(parseLongRange(trim(inner), INT_MIN, INT_MAX)));
					else
						for (const std::string &p : parts)
							ints.push_back(static_cast<int_t>(parseLongRange(trim(p), INT_MIN, INT_MAX)));
					return new NBTTagIntArray(ints);
				}
				catch (const NumberFormatError &)
				{
					return new NBTTagString(jstring(value));
				}
			}
			return new NBTTagIntArray();
		}
		if (startsWith(value, '"') && endsWith(value, '"') && value.size() > 2)
			value = value.substr(1, value.size() - 2);
		return new NBTTagString(jstring(replaceEscapedQuotes(value)));
	}
	catch (const NumberFormatError &)
	{
		return new NBTTagString(jstring(replaceEscapedQuotes(value)));
	}
}

// JsonToNBT.func_150310_b: counts top-level tags and checks bracket/quote balance.
int countTopTags(const std::string &s)
{
	int count = 0;
	bool quoted = false;
	std::vector<char> stack;
	for (size_t i = 0; i < s.size(); ++i)
	{
		const char c = s[i];
		if (c == '"')
		{
			if (i > 0 && s[i - 1] == '\\')
			{
				if (!quoted) throw NBTException("Illegal use of \\\": " + s);
			}
			else
				quoted = !quoted;
		}
		else if (!quoted)
		{
			if (c != '{' && c != '[')
			{
				if (c == '}')
				{
					if (stack.empty()) throw NBTException("Unbalanced curly brackets {}: " + s);
					const char top = stack.back();
					stack.pop_back();
					if (top != '{') throw NBTException("Unbalanced curly brackets {}: " + s);
				}
				if (c == ']')
				{
					if (stack.empty()) throw NBTException("Unbalanced square brackets []: " + s);
					const char top = stack.back();
					stack.pop_back();
					if (top != '[') throw NBTException("Unbalanced square brackets []: " + s);
				}
			}
			else
			{
				if (stack.empty()) ++count;
				stack.push_back(c);
			}
		}
	}
	if (quoted) throw NBTException("Unbalanced quotation: " + s);
	if (!stack.empty()) throw NBTException("Unbalanced brackets: " + s);
	return (count == 0 && !s.empty()) ? 1 : count;
}

// func_150312_a: first unquoted `sep` before any nested bracket, or -1.
int findSeparator(const std::string &s, char sep)
{
	bool quoted = false;
	for (size_t i = 0; i < s.size(); ++i)
	{
		const char c = s[i];
		if (c == '"')
		{
			if (i == 0 || s[i - 1] != '\\') quoted = !quoted;
		}
		else if (!quoted)
		{
			if (c == sep) return static_cast<int>(i);
			if (c == '{' || c == '[') return -1;
		}
	}
	return -1;
}

// func_150314_a: the next "name:value" (or list element) chunk.
std::string nextEntry(const std::string &s, bool inList)
{
	int colon = findSeparator(s, ':');
	if (colon < 0 && !inList) throw NBTException("Unable to locate name/value separator for string: " + s);
	const int comma = findSeparator(s, ',');
	if (comma >= 0 && comma < colon && !inList) throw NBTException("Name error at: " + s);
	if (inList && (colon < 0 || colon > comma)) colon = -1;

	std::vector<char> stack;
	size_t i = static_cast<size_t>(colon + 1);
	bool quoted = false, wasQuoted = false, sawText = false;
	size_t quoteEnd = 0;
	for (; i < s.size(); ++i)
	{
		const char c = s[i];
		if (c == '"')
		{
			if (i > 0 && s[i - 1] == '\\')
			{
				if (!quoted) throw NBTException("Illegal use of \\\": " + s);
			}
			else
			{
				quoted = !quoted;
				if (quoted && !sawText) wasQuoted = true;
				if (!quoted) quoteEnd = i;
			}
		}
		else if (!quoted)
		{
			if (c != '{' && c != '[')
			{
				if (c == '}')
				{
					if (stack.empty()) throw NBTException("Unbalanced curly brackets {}: " + s);
					const char top = stack.back();
					stack.pop_back();
					if (top != '{') throw NBTException("Unbalanced curly brackets {}: " + s);
				}
				if (c == ']')
				{
					if (stack.empty()) throw NBTException("Unbalanced square brackets []: " + s);
					const char top = stack.back();
					stack.pop_back();
					if (top != '[') throw NBTException("Unbalanced square brackets []: " + s);
				}
				if (c == ',' && stack.empty()) return s.substr(0, i);
			}
			else
				stack.push_back(c);
		}
		if (!isWs(c))
		{
			if (!quoted && wasQuoted && quoteEnd != i) return s.substr(0, quoteEnd + 1);
			sawText = true;
		}
	}
	return s.substr(0, i);
}

std::string entryName(std::string s, bool inList)
{
	if (inList)
	{
		s = trim(s);
		if (startsWith(s, '{') || startsWith(s, '[')) return std::string();
	}
	const size_t p = s.find(':');
	if (p != std::string::npos) return trim(s.substr(0, p));
	if (inList) return std::string();
	throw NBTException("Unable to locate name/value separator for string: " + s);
}

std::string entryValue(std::string s, bool inList)
{
	if (inList)
	{
		s = trim(s);
		if (startsWith(s, '{') || startsWith(s, '[')) return s;
	}
	const size_t p = s.find(':');
	if (p != std::string::npos) return trim(s.substr(p + 1));
	if (inList) return s;
	throw NBTException("Unable to locate name/value separator for string: " + s);
}

// "\[[-\d|,\s]+\]"
bool isIntArrayLiteral(const std::string &s)
{
	if (s.size() < 3 || s.front() != '[' || s.back() != ']') return false;
	for (size_t i = 1; i + 1 < s.size(); ++i)
	{
		const char c = s[i];
		if (!(c == '-' || (c >= '0' && c <= '9') || c == '|' || c == ',' || isWs(c))) return false;
	}
	return true;
}

bool isSeparatorChar(char c) { return c == ',' || c == '{' || c == '}' || c == '[' || c == ']'; }

// func_150316_a + $Any.func_150489_a fused: builds the tag directly.
NBTBase *buildTag(const std::string &name, std::string value)
{
	value = trim(value);
	countTopTags(value);
	if (startsWith(value, '{'))
	{
		if (!endsWith(value, '}')) throw NBTException("Unable to locate ending bracket for: " + value);
		value = value.substr(1, value.size() - 2);
		std::unique_ptr<NBTTagCompound> compound(new NBTTagCompound(jstring(name)));
		while (!value.empty())
		{
			const std::string entry = nextEntry(value, false);
			if (!entry.empty())
			{
				const std::string childName = entryName(entry, false);
				NBTBase *child = buildTag(childName, entryValue(entry, false));
				compound->setTag(jstring(childName), child);
				if (value.size() < entry.size() + 1) break;
				const char next = value[entry.size()];
				if (!isSeparatorChar(next))
					throw NBTException(std::string("Unexpected token '") + next + "' at: " + value.substr(entry.size()));
				value = value.substr(entry.size() + 1);
			}
		}
		return compound.release();
	}
	if (!startsWith(value, '[') || isIntArrayLiteral(value))
	{
		NBTBase *tag = primitiveTag(value);
		tag->setName(jstring(name));
		return tag;
	}
	if (!endsWith(value, ']')) throw NBTException("Unable to locate ending bracket for: " + value);
	value = value.substr(1, value.size() - 2);
	std::unique_ptr<NBTTagList> list(new NBTTagList(jstring(name)));
	while (!value.empty())
	{
		const std::string entry = nextEntry(value, true);
		if (!entry.empty())
		{
			list->appendTag(buildTag(entryName(entry, true), entryValue(entry, true)));
			if (value.size() < entry.size() + 1) break;
			const char next = value[entry.size()];
			if (!isSeparatorChar(next))
				throw NBTException(std::string("Unexpected token '") + next + "' at: " + value.substr(entry.size()));
			value = value.substr(entry.size() + 1);
		}
		else
		{
			// Java only logs here and loops again with the same string; guard the
			// infinite loop it would spin on instead of hanging the console.
			break;
		}
	}
	return list.release();
}
} // namespace

namespace JsonToNBT
{
NBTBase *parse(const std::string &input)
{
	const std::string text = trim(input);
	if (countTopTags(text) != 1) throw NBTException("Encountered multiple top tags, only one expected");
	if (startsWith(text, '{')) return buildTag("tag", text);
	return buildTag(entryName(text, false), entryValue(text, false));
}
} // namespace JsonToNBT
