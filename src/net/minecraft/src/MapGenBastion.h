#pragma once

#include <cstdint>

#include "MapGenStructure.h"
#include "StructureComponent.h"
#include "StructureStart.h"
#include "StructureTemplate1165.h"

namespace Nether1165
{
class Generator;
}

// Mojang 1.16.5 BastionFeature / BastionPieces / JigsawPlacement (max depth 6,
// 167 templates, 60 pools, 4 variants: housing units, hoglin stables, treasure
// room, bridge). Active only in NewFeatures worlds (Nether1165::Generator != null).
class ComponentBastionPiece : public StructureComponent
{
public:
    ComponentBastionPiece(
        std::uint8_t templateId,
        Structures1165::BastionProcessor1165 processor,
        Structures1165::Rot1165 rot,
        int_t originX,
        int_t originY,
        int_t originZ);

    bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

private:
    std::uint8_t templateId;
    Structures1165::BastionProcessor1165 processor;
    Structures1165::Rot1165 rot;
    int_t originX;
    int_t originY;
    int_t originZ;
};

class StructureBastionStart : public StructureStart
{
public:
    StructureBastionStart(World *world, Random &random, int_t chunkX, int_t chunkZ);
};

class MapGenBastion : public MapGenStructure
{
public:
    explicit MapGenBastion(const Nether1165::Generator *modernGen);

protected:
    bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
    StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
    const Nether1165::Generator *modernGenerator;
};
