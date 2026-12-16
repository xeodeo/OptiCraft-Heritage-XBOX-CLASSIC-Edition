#include "MapGenStructureIO.h"

#include <cstring>
#include <memory>
#include <typeinfo>
#include <vector>

#include "ComponentMineshaftCorridor.h"
#include "ComponentMineshaftCross.h"
#include "ComponentMineshaftRoom.h"
#include "ComponentMineshaftStairs.h"
#include "ComponentNetherBridgeCorridor.h"
#include "ComponentNetherBridgeCorridor2.h"
#include "ComponentNetherBridgeCorridor3.h"
#include "ComponentNetherBridgeCorridor4.h"
#include "ComponentNetherBridgeCorridor5.h"
#include "ComponentNetherBridgeCrossing.h"
#include "ComponentNetherBridgeCrossing2.h"
#include "ComponentNetherBridgeCrossing3.h"
#include "ComponentNetherBridgeEnd.h"
#include "ComponentNetherBridgeEntrance.h"
#include "ComponentNetherBridgeNetherStalkRoom.h"
#include "ComponentNetherBridgeStairs.h"
#include "ComponentNetherBridgeStartPiece.h"
#include "ComponentNetherBridgeStraight.h"
#include "ComponentNetherBridgeThrone.h"
#include "ComponentScatteredFeature.h"
#include "ComponentScatteredFeatureDesertPyramid.h"
#include "ComponentScatteredFeatureJunglePyramid.h"
#include "ComponentScatteredFeatureSwampHut.h"
#include "ComponentStronghold.h"
#include "ComponentStrongholdChestCorridor.h"
#include "ComponentStrongholdCorridor.h"
#include "ComponentStrongholdCrossing.h"
#include "ComponentStrongholdLeftTurn.h"
#include "ComponentStrongholdLibrary.h"
#include "ComponentStrongholdPortalRoom.h"
#include "ComponentStrongholdPrison.h"
#include "ComponentStrongholdRightTurn.h"
#include "ComponentStrongholdRoomCrossing.h"
#include "ComponentStrongholdStairs.h"
#include "ComponentStrongholdStairs2.h"
#include "ComponentStrongholdStairsStraight.h"
#include "ComponentStrongholdStraight.h"
#include "ComponentVillage.h"
#include "ComponentVillageChurch.h"
#include "ComponentVillageField.h"
#include "ComponentVillageField2.h"
#include "ComponentVillageHall.h"
#include "ComponentVillageHouse1.h"
#include "ComponentVillageHouse2.h"
#include "ComponentVillageHouse3.h"
#include "ComponentVillageHouse4_Garden.h"
#include "ComponentVillagePathGen.h"
#include "ComponentVillageStartPiece.h"
#include "ComponentVillageTorch.h"
#include "ComponentVillageWell.h"
#include "ComponentVillageWoodHut.h"
#include "EnumDoor.h"
#include "NBTTagCompound.h"
#include "NBTTagIntArray.h"
#include "NBTTagList.h"
#include "StructureBoundingBox.h"
#include "StructureStart.h"
#include "StructureVillageStart.h"

namespace
{
// Java 1.6.4 MapGenStructureIO static block (StructureMineshaftPieces.func_143048_a,
// StructureVillagePieces.func_143016_a, StructureNetherBridgePieces.func_143049_a,
// StructureStrongholdPieces.func_143046_a, ComponentScatteredFeaturePieces.func_143045_a).
struct PieceId
{
	const std::type_info *type;
	const char *id;
};

const PieceId kPieceIds[] = {
	{&typeid(ComponentMineshaftCorridor), "MSCorridor"},
	{&typeid(ComponentMineshaftCross), "MSCrossing"},
	{&typeid(ComponentMineshaftRoom), "MSRoom"},
	{&typeid(ComponentMineshaftStairs), "MSStairs"},
	{&typeid(ComponentVillageHouse1), "ViBH"},
	{&typeid(ComponentVillageField), "ViDF"},
	{&typeid(ComponentVillageField2), "ViF"},
	{&typeid(ComponentVillageTorch), "ViL"},
	{&typeid(ComponentVillageHall), "ViPH"},
	{&typeid(ComponentVillageHouse4_Garden), "ViSH"},
	{&typeid(ComponentVillageWoodHut), "ViSmH"},
	{&typeid(ComponentVillageChurch), "ViST"},
	{&typeid(ComponentVillageHouse2), "ViS"},
	{&typeid(ComponentVillageStartPiece), "ViStart"},
	{&typeid(ComponentVillagePathGen), "ViSR"},
	{&typeid(ComponentVillageHouse3), "ViTRH"},
	{&typeid(ComponentVillageWell), "ViW"},
	{&typeid(ComponentNetherBridgeCrossing3), "NeBCr"},
	{&typeid(ComponentNetherBridgeEnd), "NeBEF"},
	{&typeid(ComponentNetherBridgeStraight), "NeBS"},
	{&typeid(ComponentNetherBridgeCorridor3), "NeCCS"},
	{&typeid(ComponentNetherBridgeCorridor4), "NeCTB"},
	{&typeid(ComponentNetherBridgeEntrance), "NeCE"},
	{&typeid(ComponentNetherBridgeCrossing2), "NeSCSC"},
	{&typeid(ComponentNetherBridgeCorridor), "NeSCLT"},
	{&typeid(ComponentNetherBridgeCorridor5), "NeSC"},
	{&typeid(ComponentNetherBridgeCorridor2), "NeSCRT"},
	{&typeid(ComponentNetherBridgeNetherStalkRoom), "NeCSR"},
	{&typeid(ComponentNetherBridgeThrone), "NeMT"},
	{&typeid(ComponentNetherBridgeCrossing), "NeRC"},
	{&typeid(ComponentNetherBridgeStairs), "NeSR"},
	{&typeid(ComponentNetherBridgeStartPiece), "NeStart"},
	{&typeid(ComponentStrongholdChestCorridor), "SHCC"},
	{&typeid(ComponentStrongholdCorridor), "SHFC"},
	{&typeid(ComponentStrongholdCrossing), "SH5C"},
	{&typeid(ComponentStrongholdLeftTurn), "SHLT"},
	{&typeid(ComponentStrongholdLibrary), "SHLi"},
	{&typeid(ComponentStrongholdPortalRoom), "SHPR"},
	{&typeid(ComponentStrongholdPrison), "SHPH"},
	{&typeid(ComponentStrongholdRightTurn), "SHRT"},
	{&typeid(ComponentStrongholdRoomCrossing), "SHRC"},
	{&typeid(ComponentStrongholdStairs), "SHSD"},
	{&typeid(ComponentStrongholdStairs2), "SHStart"},
	{&typeid(ComponentStrongholdStraight), "SHS"},
	{&typeid(ComponentStrongholdStairsStraight), "SHSSD"},
	{&typeid(ComponentScatteredFeatureDesertPyramid), "TeDP"},
	{&typeid(ComponentScatteredFeatureJunglePyramid), "TeJP"},
	{&typeid(ComponentScatteredFeatureSwampHut), "TeSH"},
};

template <class T>
bool isExactly(const StructureComponent *component)
{
	return typeid(*component) == typeid(T);
}

// Java writes EnumDoor.name() and reads it back with EnumDoor.valueOf.
const char *doorName(EnumDoor door)
{
	switch (door)
	{
	case EnumDoor::WOOD_DOOR: return "WOOD_DOOR";
	case EnumDoor::GRATES: return "GRATES";
	case EnumDoor::IRON_DOOR: return "IRON_DOOR";
	case EnumDoor::OPENING:
	default: return "OPENING";
	}
}

EnumDoor doorFromName(const jstring &name)
{
	if (name == "WOOD_DOOR") return EnumDoor::WOOD_DOOR;
	if (name == "GRATES") return EnumDoor::GRATES;
	if (name == "IRON_DOOR") return EnumDoor::IRON_DOOR;
	return EnumDoor::OPENING;
}

std::vector<int_t> boxToInts(const StructureBoundingBox &box)
{
	return {box.minX, box.minY, box.minZ, box.maxX, box.maxY, box.maxZ};
}

// Java StructureBoundingBox(int[]): only a 6-int array sets the box.
bool intsToBox(const std::vector<int_t> &v, std::unique_ptr<StructureBoundingBox> &out)
{
	if (v.size() != 6)
		return false;
	out = std::make_unique<StructureBoundingBox>(v[0], v[1], v[2], v[3], v[4], v[5]);
	return true;
}
}

const char *MapGenStructureIO::componentId(const StructureComponent *component)
{
	if (component == nullptr)
		return nullptr;
	const std::type_info &type = typeid(*component);
	for (const PieceId &entry : kPieceIds)
	{
		if (*entry.type == type)
			return entry.id;
	}
	return nullptr;
}

NBTTagCompound *MapGenStructureIO::writeComponent(const StructureComponent *component)
{
	// StructureComponent.func_143010_b
	const char *id = componentId(component);
	if (id == nullptr || component->boundingBox == nullptr)
		return nullptr;
	NBTTagCompound *tag = new NBTTagCompound();
	tag->setString("id", id);
	tag->setIntArray("BB", boxToInts(*component->boundingBox));
	tag->setInteger("O", component->coordBaseMode);
	tag->setInteger("GD", component->componentType);
	writeComponentFields(component, tag);
	return tag;
}

NBTTagCompound *MapGenStructureIO::writeStart(const char *startId, const StructureStart *start, int_t chunkX, int_t chunkZ)
{
	if (startId == nullptr || start == nullptr || start->boundingBox == nullptr)
		return nullptr;
	std::unique_ptr<NBTTagCompound> tag(new NBTTagCompound());
	tag->setString("id", startId);
	tag->setInteger("ChunkX", chunkX);
	tag->setInteger("ChunkZ", chunkZ);
	tag->setIntArray("BB", boxToInts(*start->boundingBox));
	NBTTagList *children = new NBTTagList("Children");
	tag->setTag("Children", children);
	for (const StructureComponent *component : start->components)
	{
		NBTTagCompound *child = writeComponent(component);
		if (child == nullptr)
			return nullptr;
		children->appendTag(child);
	}
	// StructureVillageStart.func_143022_a
	if (const StructureVillageStart *village = dynamic_cast<const StructureVillageStart *>(start))
		tag->setBoolean("Valid", village->hasMoreThanTwoComponents);
	return tag.release();
}

bool MapGenStructureIO::restoreStart(StructureStart *start, NBTTagCompound *tag)
{
	// getTagList hands back a new, unowned empty list for a missing key.
	if (start == nullptr || tag == nullptr || !tag->hasKey("Children"))
		return false;
	NBTTagList *children = tag->getTagList("Children");
	if (children == nullptr || children->tagCount() != static_cast<int_t>(start->components.size()))
		return false;
	// Check every piece first so a mismatch leaves the rebuilt start untouched.
	for (int_t i = 0; i < children->tagCount(); ++i)
	{
		NBTTagCompound *child = dynamic_cast<NBTTagCompound *>(children->tagAt(i));
		const char *id = componentId(start->components[static_cast<std::size_t>(i)]);
		if (child == nullptr || id == nullptr || child->getString("id") != id)
			return false;
	}

	if (tag->hasKey("BB"))
		intsToBox(tag->getIntArray("BB"), start->boundingBox);
	for (int_t i = 0; i < children->tagCount(); ++i)
	{
		NBTTagCompound *child = static_cast<NBTTagCompound *>(children->tagAt(i));
		StructureComponent *component = start->components[static_cast<std::size_t>(i)];
		// StructureComponent.func_143009_a
		if (child->hasKey("BB"))
			intsToBox(child->getIntArray("BB"), component->boundingBox);
		component->coordBaseMode = child->getInteger("O");
		component->componentType = child->getInteger("GD");
		readComponentFields(component, child);
	}
	if (StructureVillageStart *village = dynamic_cast<StructureVillageStart *>(start))
		village->hasMoreThanTwoComponents = tag->getBoolean("Valid");
	return true;
}

// Each block below is the func_143012_a of that Java 1.6.4 class, base fields
// first as Java's super calls do. C++ keeps some fields under older MCP names;
// the NBT keys are Java's.
void MapGenStructureIO::writeComponentFields(const StructureComponent *c, NBTTagCompound *t)
{
	// Mineshaft
	if (isExactly<ComponentMineshaftCorridor>(c))
	{
		auto *p = static_cast<const ComponentMineshaftCorridor *>(c);
		t->setBoolean("hr", p->hasRails);
		t->setBoolean("sc", p->hasSpiders);
		t->setBoolean("hps", p->spawnerPlaced);
		t->setInteger("Num", p->sectionCount);
		return;
	}
	if (isExactly<ComponentMineshaftCross>(c))
	{
		auto *p = static_cast<const ComponentMineshaftCross *>(c);
		t->setBoolean("tf", p->isMultipleFloors);
		t->setInteger("D", p->corridorDirection);
		return;
	}
	if (isExactly<ComponentMineshaftRoom>(c))
	{
		auto *p = static_cast<const ComponentMineshaftRoom *>(c);
		NBTTagList *entrances = new NBTTagList("Entrances");
		for (const auto &box : p->childStructures)
		{
			if (box != nullptr)
				entrances->appendTag(new NBTTagIntArray(boxToInts(*box)));
		}
		t->setTag("Entrances", entrances);
		return;
	}

	// Nether fortress
	if (isExactly<ComponentNetherBridgeCorridor>(c))
	{
		t->setBoolean("Chest", static_cast<const ComponentNetherBridgeCorridor *>(c)->hasChest);
		return;
	}
	if (isExactly<ComponentNetherBridgeCorridor2>(c))
	{
		t->setBoolean("Chest", static_cast<const ComponentNetherBridgeCorridor2 *>(c)->hasChest);
		return;
	}
	if (isExactly<ComponentNetherBridgeEnd>(c))
	{
		t->setInteger("Seed", static_cast<const ComponentNetherBridgeEnd *>(c)->fillSeed);
		return;
	}
	if (isExactly<ComponentNetherBridgeThrone>(c))
	{
		t->setBoolean("Mob", static_cast<const ComponentNetherBridgeThrone *>(c)->hasSpawner);
		return;
	}

	// Temples: ComponentScatteredFeature base, then the subclass.
	if (const ComponentScatteredFeature *f = dynamic_cast<const ComponentScatteredFeature *>(c))
	{
		t->setInteger("Width", f->scatteredFeatureSizeX);
		t->setInteger("Height", f->scatteredFeatureSizeY);
		t->setInteger("Depth", f->scatteredFeatureSizeZ);
		t->setInteger("HPos", f->field_74936_d);
		if (isExactly<ComponentScatteredFeatureDesertPyramid>(c))
		{
			auto *p = static_cast<const ComponentScatteredFeatureDesertPyramid *>(c);
			t->setBoolean("hasPlacedChest0", p->chestsPlaced[0]);
			t->setBoolean("hasPlacedChest1", p->chestsPlaced[1]);
			t->setBoolean("hasPlacedChest2", p->chestsPlaced[2]);
			t->setBoolean("hasPlacedChest3", p->chestsPlaced[3]);
		}
		else if (isExactly<ComponentScatteredFeatureJunglePyramid>(c))
		{
			auto *p = static_cast<const ComponentScatteredFeatureJunglePyramid *>(c);
			t->setBoolean("placedMainChest", p->placedMainChest);
			t->setBoolean("placedHiddenChest", p->placedHiddenChest);
			t->setBoolean("placedTrap1", p->placedTrap1);
			t->setBoolean("placedTrap2", p->placedTrap2);
		}
		else if (isExactly<ComponentScatteredFeatureSwampHut>(c))
		{
			t->setBoolean("Witch", static_cast<const ComponentScatteredFeatureSwampHut *>(c)->hasWitch);
		}
		return;
	}

	// Stronghold: ComponentStronghold writes "EntryDoor" for every piece. The
	// port keeps the door in each subclass; pieces without one (corridor,
	// portal room) keep Java's default, OPENING.
	if (dynamic_cast<const ComponentStronghold *>(c) != nullptr)
	{
		EnumDoor door = EnumDoor::OPENING;
		if (isExactly<ComponentStrongholdChestCorridor>(c))
		{
			auto *p = static_cast<const ComponentStrongholdChestCorridor *>(c);
			door = p->doorType;
			t->setBoolean("Chest", p->hasMadeChest);
		}
		else if (isExactly<ComponentStrongholdCorridor>(c))
		{
			t->setInteger("Steps", static_cast<const ComponentStrongholdCorridor *>(c)->field_35052_a);
		}
		else if (isExactly<ComponentStrongholdCrossing>(c))
		{
			auto *p = static_cast<const ComponentStrongholdCrossing *>(c);
			door = p->doorType;
			t->setBoolean("leftLow", p->field_35042_b);
			t->setBoolean("leftHigh", p->field_35043_c);
			t->setBoolean("rightLow", p->field_35040_d);
			t->setBoolean("rightHigh", p->field_35041_e);
		}
		else if (isExactly<ComponentStrongholdLeftTurn>(c) || isExactly<ComponentStrongholdRightTurn>(c))
		{
			door = static_cast<const ComponentStrongholdLeftTurn *>(c)->doorType;
		}
		else if (isExactly<ComponentStrongholdLibrary>(c))
		{
			auto *p = static_cast<const ComponentStrongholdLibrary *>(c);
			door = p->doorType;
			t->setBoolean("Tall", p->isLargeRoom);
		}
		else if (isExactly<ComponentStrongholdPortalRoom>(c))
		{
			t->setBoolean("Mob", static_cast<const ComponentStrongholdPortalRoom *>(c)->hasSpawner);
		}
		else if (isExactly<ComponentStrongholdPrison>(c))
		{
			door = static_cast<const ComponentStrongholdPrison *>(c)->doorType;
		}
		else if (isExactly<ComponentStrongholdRoomCrossing>(c))
		{
			auto *p = static_cast<const ComponentStrongholdRoomCrossing *>(c);
			door = p->doorType;
			t->setInteger("Type", p->roomType);
		}
		else if (isExactly<ComponentStrongholdStairs>(c) || isExactly<ComponentStrongholdStairs2>(c))
		{
			auto *p = static_cast<const ComponentStrongholdStairs *>(c);
			door = p->doorType;
			t->setBoolean("Source", p->field_35036_a);
		}
		else if (isExactly<ComponentStrongholdStairsStraight>(c))
		{
			door = static_cast<const ComponentStrongholdStairsStraight *>(c)->doorType;
		}
		else if (isExactly<ComponentStrongholdStraight>(c))
		{
			auto *p = static_cast<const ComponentStrongholdStraight *>(c);
			door = p->doorType;
			t->setBoolean("Left", p->expandsX);
			t->setBoolean("Right", p->expandsZ);
		}
		t->setString("EntryDoor", doorName(door));
		return;
	}

	// Village: ComponentVillage writes HPos (the ground level the piece settled
	// on, -1 until its first chunk is populated), VCount and Desert. The port
	// keeps HPos as each subclass's averageGroundLevel; the road piece's own
	// averageGroundLevel is its length ("Length") and its HPos stays -1 as in Java.
	if (const ComponentVillage *v = dynamic_cast<const ComponentVillage *>(c))
	{
		int_t hpos = -1;
		if (isExactly<ComponentVillageChurch>(c)) hpos = static_cast<const ComponentVillageChurch *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageField>(c)) hpos = static_cast<const ComponentVillageField *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageField2>(c)) hpos = static_cast<const ComponentVillageField2 *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageHall>(c)) hpos = static_cast<const ComponentVillageHall *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageHouse1>(c)) hpos = static_cast<const ComponentVillageHouse1 *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageHouse2>(c)) hpos = static_cast<const ComponentVillageHouse2 *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageHouse3>(c)) hpos = static_cast<const ComponentVillageHouse3 *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageHouse4_Garden>(c)) hpos = static_cast<const ComponentVillageHouse4_Garden *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageTorch>(c)) hpos = static_cast<const ComponentVillageTorch *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageWell>(c) || isExactly<ComponentVillageStartPiece>(c))
			hpos = static_cast<const ComponentVillageWell *>(c)->averageGroundLevel;
		else if (isExactly<ComponentVillageWoodHut>(c)) hpos = static_cast<const ComponentVillageWoodHut *>(c)->averageGroundLevel;
		t->setInteger("HPos", hpos);
		t->setInteger("VCount", v->villagersSpawned);
		t->setBoolean("Desert", v->isDesertVillage());

		if (isExactly<ComponentVillageField>(c))
		{
			auto *p = static_cast<const ComponentVillageField *>(c);
			t->setInteger("CA", p->cropTypeA);
			t->setInteger("CB", p->cropTypeB);
			t->setInteger("CC", p->cropTypeC);
			t->setInteger("CD", p->cropTypeD);
		}
		else if (isExactly<ComponentVillageField2>(c))
		{
			auto *p = static_cast<const ComponentVillageField2 *>(c);
			t->setInteger("CA", p->cropTypeA);
			t->setInteger("CB", p->cropTypeB);
		}
		else if (isExactly<ComponentVillageHouse2>(c))
		{
			t->setBoolean("Chest", static_cast<const ComponentVillageHouse2 *>(c)->hasMadeChest);
		}
		else if (isExactly<ComponentVillageHouse4_Garden>(c))
		{
			t->setBoolean("Terrace", static_cast<const ComponentVillageHouse4_Garden *>(c)->isRoofAccessible);
		}
		else if (isExactly<ComponentVillagePathGen>(c))
		{
			t->setInteger("Length", static_cast<const ComponentVillagePathGen *>(c)->averageGroundLevel);
		}
		else if (isExactly<ComponentVillageWoodHut>(c))
		{
			auto *p = static_cast<const ComponentVillageWoodHut *>(c);
			t->setInteger("T", p->tablePosition);
			t->setBoolean("C", p->isTallHouse);
		}
	}
}

// func_143011_b of each class, the mirror of writeComponentFields. Fields the
// rebuilt piece already has from the seed (crop types, room shapes...) are
// read too so the start ends up exactly as Java would load it.
void MapGenStructureIO::readComponentFields(StructureComponent *c, NBTTagCompound *t)
{
	if (isExactly<ComponentMineshaftCorridor>(c))
	{
		auto *p = static_cast<ComponentMineshaftCorridor *>(c);
		p->hasRails = t->getBoolean("hr");
		p->hasSpiders = t->getBoolean("sc");
		p->spawnerPlaced = t->getBoolean("hps");
		p->sectionCount = t->getInteger("Num");
		return;
	}
	if (isExactly<ComponentMineshaftCross>(c))
	{
		auto *p = static_cast<ComponentMineshaftCross *>(c);
		p->isMultipleFloors = t->getBoolean("tf");
		p->corridorDirection = t->getInteger("D");
		return;
	}
	if (isExactly<ComponentMineshaftRoom>(c))
	{
		auto *p = static_cast<ComponentMineshaftRoom *>(c);
		if (!t->hasKey("Entrances"))
			return;
		NBTTagList *entrances = t->getTagList("Entrances");
		std::vector<std::unique_ptr<StructureBoundingBox>> boxes;
		for (int_t i = 0; i < entrances->tagCount(); ++i)
		{
			NBTTagIntArray *ints = dynamic_cast<NBTTagIntArray *>(entrances->tagAt(i));
			std::unique_ptr<StructureBoundingBox> box;
			if (ints != nullptr && intsToBox(ints->intArray, box))
				boxes.push_back(std::move(box));
		}
		p->childStructures = std::move(boxes);
		return;
	}

	if (isExactly<ComponentNetherBridgeCorridor>(c))
	{
		static_cast<ComponentNetherBridgeCorridor *>(c)->hasChest = t->getBoolean("Chest");
		return;
	}
	if (isExactly<ComponentNetherBridgeCorridor2>(c))
	{
		static_cast<ComponentNetherBridgeCorridor2 *>(c)->hasChest = t->getBoolean("Chest");
		return;
	}
	if (isExactly<ComponentNetherBridgeEnd>(c))
	{
		static_cast<ComponentNetherBridgeEnd *>(c)->fillSeed = t->getInteger("Seed");
		return;
	}
	if (isExactly<ComponentNetherBridgeThrone>(c))
	{
		static_cast<ComponentNetherBridgeThrone *>(c)->hasSpawner = t->getBoolean("Mob");
		return;
	}

	if (ComponentScatteredFeature *f = dynamic_cast<ComponentScatteredFeature *>(c))
	{
		f->scatteredFeatureSizeX = t->getInteger("Width");
		f->scatteredFeatureSizeY = t->getInteger("Height");
		f->scatteredFeatureSizeZ = t->getInteger("Depth");
		f->field_74936_d = t->getInteger("HPos");
		if (isExactly<ComponentScatteredFeatureDesertPyramid>(c))
		{
			auto *p = static_cast<ComponentScatteredFeatureDesertPyramid *>(c);
			p->chestsPlaced[0] = t->getBoolean("hasPlacedChest0");
			p->chestsPlaced[1] = t->getBoolean("hasPlacedChest1");
			p->chestsPlaced[2] = t->getBoolean("hasPlacedChest2");
			p->chestsPlaced[3] = t->getBoolean("hasPlacedChest3");
		}
		else if (isExactly<ComponentScatteredFeatureJunglePyramid>(c))
		{
			auto *p = static_cast<ComponentScatteredFeatureJunglePyramid *>(c);
			p->placedMainChest = t->getBoolean("placedMainChest");
			p->placedHiddenChest = t->getBoolean("placedHiddenChest");
			p->placedTrap1 = t->getBoolean("placedTrap1");
			p->placedTrap2 = t->getBoolean("placedTrap2");
		}
		else if (isExactly<ComponentScatteredFeatureSwampHut>(c))
		{
			static_cast<ComponentScatteredFeatureSwampHut *>(c)->hasWitch = t->getBoolean("Witch");
		}
		return;
	}

	if (dynamic_cast<ComponentStronghold *>(c) != nullptr)
	{
		const EnumDoor door = doorFromName(t->getString("EntryDoor"));
		if (isExactly<ComponentStrongholdChestCorridor>(c))
		{
			auto *p = static_cast<ComponentStrongholdChestCorridor *>(c);
			p->doorType = door;
			p->hasMadeChest = t->getBoolean("Chest");
		}
		else if (isExactly<ComponentStrongholdCorridor>(c))
		{
			static_cast<ComponentStrongholdCorridor *>(c)->field_35052_a = t->getInteger("Steps");
		}
		else if (isExactly<ComponentStrongholdCrossing>(c))
		{
			auto *p = static_cast<ComponentStrongholdCrossing *>(c);
			p->doorType = door;
			p->field_35042_b = t->getBoolean("leftLow");
			p->field_35043_c = t->getBoolean("leftHigh");
			p->field_35040_d = t->getBoolean("rightLow");
			p->field_35041_e = t->getBoolean("rightHigh");
		}
		else if (isExactly<ComponentStrongholdLeftTurn>(c) || isExactly<ComponentStrongholdRightTurn>(c))
		{
			static_cast<ComponentStrongholdLeftTurn *>(c)->doorType = door;
		}
		else if (isExactly<ComponentStrongholdLibrary>(c))
		{
			auto *p = static_cast<ComponentStrongholdLibrary *>(c);
			p->doorType = door;
			p->isLargeRoom = t->getBoolean("Tall");
		}
		else if (isExactly<ComponentStrongholdPortalRoom>(c))
		{
			static_cast<ComponentStrongholdPortalRoom *>(c)->hasSpawner = t->getBoolean("Mob");
		}
		else if (isExactly<ComponentStrongholdPrison>(c))
		{
			static_cast<ComponentStrongholdPrison *>(c)->doorType = door;
		}
		else if (isExactly<ComponentStrongholdRoomCrossing>(c))
		{
			auto *p = static_cast<ComponentStrongholdRoomCrossing *>(c);
			p->doorType = door;
			p->roomType = t->getInteger("Type");
		}
		else if (isExactly<ComponentStrongholdStairs>(c) || isExactly<ComponentStrongholdStairs2>(c))
		{
			auto *p = static_cast<ComponentStrongholdStairs *>(c);
			p->doorType = door;
			p->field_35036_a = t->getBoolean("Source");
		}
		else if (isExactly<ComponentStrongholdStairsStraight>(c))
		{
			static_cast<ComponentStrongholdStairsStraight *>(c)->doorType = door;
		}
		else if (isExactly<ComponentStrongholdStraight>(c))
		{
			auto *p = static_cast<ComponentStrongholdStraight *>(c);
			p->doorType = door;
			p->expandsX = t->getBoolean("Left");
			p->expandsZ = t->getBoolean("Right");
		}
		return;
	}

	if (ComponentVillage *v = dynamic_cast<ComponentVillage *>(c))
	{
		// "Desert" is not read back: the rebuilt piece derives it from its
		// start piece, which the seed rebuilds identically.
		v->villagersSpawned = t->getInteger("VCount");
		const int_t hpos = t->getInteger("HPos");
		if (isExactly<ComponentVillageChurch>(c)) static_cast<ComponentVillageChurch *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageField>(c)) static_cast<ComponentVillageField *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageField2>(c)) static_cast<ComponentVillageField2 *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageHall>(c)) static_cast<ComponentVillageHall *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageHouse1>(c)) static_cast<ComponentVillageHouse1 *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageHouse2>(c)) static_cast<ComponentVillageHouse2 *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageHouse3>(c)) static_cast<ComponentVillageHouse3 *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageHouse4_Garden>(c)) static_cast<ComponentVillageHouse4_Garden *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageTorch>(c)) static_cast<ComponentVillageTorch *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageWell>(c) || isExactly<ComponentVillageStartPiece>(c))
			static_cast<ComponentVillageWell *>(c)->averageGroundLevel = hpos;
		else if (isExactly<ComponentVillageWoodHut>(c)) static_cast<ComponentVillageWoodHut *>(c)->averageGroundLevel = hpos;

		if (isExactly<ComponentVillageField>(c))
		{
			auto *p = static_cast<ComponentVillageField *>(c);
			p->cropTypeA = t->getInteger("CA");
			p->cropTypeB = t->getInteger("CB");
			p->cropTypeC = t->getInteger("CC");
			p->cropTypeD = t->getInteger("CD");
		}
		else if (isExactly<ComponentVillageField2>(c))
		{
			auto *p = static_cast<ComponentVillageField2 *>(c);
			p->cropTypeA = t->getInteger("CA");
			p->cropTypeB = t->getInteger("CB");
		}
		else if (isExactly<ComponentVillageHouse2>(c))
		{
			static_cast<ComponentVillageHouse2 *>(c)->hasMadeChest = t->getBoolean("Chest");
		}
		else if (isExactly<ComponentVillageHouse4_Garden>(c))
		{
			static_cast<ComponentVillageHouse4_Garden *>(c)->isRoofAccessible = t->getBoolean("Terrace");
		}
		else if (isExactly<ComponentVillagePathGen>(c))
		{
			static_cast<ComponentVillagePathGen *>(c)->averageGroundLevel = t->getInteger("Length");
		}
		else if (isExactly<ComponentVillageWoodHut>(c))
		{
			auto *p = static_cast<ComponentVillageWoodHut *>(c);
			p->tablePosition = t->getInteger("T");
			p->isTallHouse = t->getBoolean("C");
		}
	}
}
