#include "ItemRecord.h"
#include "ItemStack.h"
#include "World.h"
#include "Block.h"
#include "BlockJukeBox.h"
#include "EntityPlayer.h"

ItemRecord::ItemRecord(int i, const std::string& s)
    : Item(i), recordName(s), description("C418 - " + s), analogOutput(0) {
    maxStackSize = 1;
}

ItemRecord::ItemRecord(int i, const std::string& s, const std::string& desc, int_t analog)
    : Item(i), recordName(s), description(desc), analogOutput(analog) {
    maxStackSize = 1;
}

std::string ItemRecord::titleForRecord(const std::string& name)
{
    for (int_t id = 0; id < Item::ITEM_LIST_SIZE; ++id)
    {
        ItemRecord *record = dynamic_cast<ItemRecord *>(Item::itemsList[id]);
        if (record != nullptr && record->recordName == name)
            return record->description;
    }
    return "C418 - " + name;
}

bool ItemRecord::onItemUse(ItemStack* itemstack, EntityPlayer* entityplayer, World* world, int i, int j, int k, int l) {
    if (world->getBlockId(i, j, k) == Block::jukebox->blockID && world->getBlockMetadata(i, j, k) == 0) {
        if (world->multiplayerWorld) {
            return true;
        } else {
            ((BlockJukeBox*)Block::jukebox)->insertRecord(world, i, j, k, shiftedIndex);
            world->playAuxSFXAtEntity(nullptr, 1005, i, j, k, shiftedIndex);
            itemstack->stackSize--;
            return true;
        }
    } else {
        return false;
    }
}

void ItemRecord::addInformation(ItemStack *, std::vector<std::string>& information)
{
    information.push_back(description);
}

const EnumRarity& ItemRecord::getRarity(ItemStack *)
{
    return EnumRarity::rare;
}
