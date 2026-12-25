#pragma once

#include <stdexcept>
#include <string>

class NBTBase;

// Java 1.7.10 net/minecraft/nbt/NBTException.java: thrown with a readable message that
// the commands show as "commands.*.tagError".
class NBTException : public std::runtime_error
{
public:
	explicit NBTException(const std::string &message) : std::runtime_error(message) {}
};

// Java 1.7.10 net/minecraft/nbt/JsonToNBT.java: the loose "JSON" that /summon, /give,
// /setblock, /testfor and /testforblock take ({Name:value,List:[..]} with unquoted keys
// and typed suffixes 1b/2s/3L/4f/5d). Ported literally, quirks included (e.g. "[1,2]"
// becomes an int array, a bare number without suffix is an int, "true" is a byte), so
// command-block contraptions written for Java 1.7.10 build the same tags.
// The caller owns the returned tag.
namespace JsonToNBT
{
NBTBase *parse(const std::string &text);
}
