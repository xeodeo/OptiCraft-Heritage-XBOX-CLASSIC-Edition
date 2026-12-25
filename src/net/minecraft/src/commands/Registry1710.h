#pragma once

#include <string>
#include <vector>

// Java 1.7.10 namespaced registry names (Block.blockRegistry / Item.itemRegistry) for the
// vanilla ids. Our block and item ids are the vanilla numbers, so the 1.7 commands only
// need the name <-> id table (generated into Registry1710Names.inc).
namespace registry1710
{
// "stone", "minecraft:stone" -> 1; -1 if unknown. Java's RegistryNamespaced.getObject adds
// the "minecraft:" domain when there is none.
int idFromName(const std::string &name);
// 1 -> "minecraft:stone"; empty if the id has no vanilla name.
std::string nameForId(int id);
// Every name with an id below 256 (blocks) or above (items), for tab completion.
std::vector<std::string> blockNames();
std::vector<std::string> itemNames();
}
