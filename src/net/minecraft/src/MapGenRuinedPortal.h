#pragma once

#include <cstdint>

#include "MapGenStructure.h"
#include "StructureComponent.h"
#include "StructureStart.h"
#include "StructureTemplate1165.h"

// Mojang 1.16.5 RuinedPortalFeature / RuinedPortalPiece for Overworld and Nether.
// Only active in NewFeatures worlds (NewFeatures::enabledForWorld).
enum RuinedPortalType1165 : std::uint8_t
{
    RP_TYPE_STANDARD = 0,
    RP_TYPE_DESERT = 1,
    RP_TYPE_JUNGLE = 2,
    RP_TYPE_SWAMP = 3,
    RP_TYPE_MOUNTAIN = 4,
    RP_TYPE_OCEAN = 5,
    RP_TYPE_NETHER = 6
};

enum RuinedPortalVertical1165 : std::uint8_t
{
    RP_VERT_ON_LAND_SURFACE = 0,
    RP_VERT_PARTLY_BURIED = 1,
    RP_VERT_ON_OCEAN_FLOOR = 2,
    RP_VERT_IN_MOUNTAIN = 3,
    RP_VERT_UNDERGROUND = 4,
    RP_VERT_IN_NETHER = 5
};

struct RuinedPortalProps1165
{
    bool airPocket = false;
    bool overgrown = false;
    bool vines = false;
    bool replaceWithBlackstone = false;
    bool cold = false;
    float mossiness = 0.2f;
};

class ComponentRuinedPortal : public StructureComponent
{
public:
    ComponentRuinedPortal(
        std::uint8_t templateId,
        RuinedPortalType1165 portalType,
        RuinedPortalVertical1165 verticalPlacement,
        const RuinedPortalProps1165 &props,
        Structures1165::Mirror1165 mirror,
        Structures1165::Rot1165 rot,
        int_t originX,
        int_t originZ);

    bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

private:
    int_t resolvePlacedY(World *world, const StructureBoundingBox &chunkBounds);
    void applyPostProcessing(World *world, Random &random, const StructureBoundingBox &chunkBounds,
                             const StructureBoundingBox &tplBounds);

    std::uint8_t templateId;
    RuinedPortalType1165 portalType;
    RuinedPortalVertical1165 verticalPlacement;
    RuinedPortalProps1165 props;
    Structures1165::Mirror1165 mirror;
    Structures1165::Rot1165 rot;
    int_t originX;
    int_t originZ;
    int_t pivotX;
    int_t pivotZ;
    int_t placedY; // -1 until first addComponentParts measures loaded terrain
};

class StructureRuinedPortalStart : public StructureStart
{
public:
    StructureRuinedPortalStart(World *world, Random &random, int_t chunkX, int_t chunkZ, bool isNether);
};

class MapGenRuinedPortal : public MapGenStructure
{
public:
    explicit MapGenRuinedPortal(bool isNether);

protected:
    bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
    StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
    bool isNether;
};
