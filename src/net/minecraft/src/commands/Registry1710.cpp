#include "Registry1710.h"

namespace
{
struct Entry
{
	int id;
	const char *name;
};

const Entry kEntries[] = {
#include "Registry1710Names.inc"
};
}

namespace registry1710
{
int idFromName(const std::string &rawName)
{
	std::string name = rawName;
	if (name.compare(0, 10, "minecraft:") == 0)
		name = name.substr(10);
	else if (name.find(':') != std::string::npos)
		return -1;  // another mod domain
	for (const Entry &e : kEntries)
		if (name == e.name)
			return e.id;
	return -1;
}

std::string nameForId(int id)
{
	for (const Entry &e : kEntries)
		if (e.id == id)
			return std::string("minecraft:") + e.name;
	return std::string();
}

std::vector<std::string> blockNames()
{
	std::vector<std::string> out;
	for (const Entry &e : kEntries)
		if (e.id < 256)
			out.push_back(std::string("minecraft:") + e.name);
	return out;
}

std::vector<std::string> itemNames()
{
	std::vector<std::string> out;
	for (const Entry &e : kEntries)
		out.push_back(std::string("minecraft:") + e.name);
	return out;
}
}
