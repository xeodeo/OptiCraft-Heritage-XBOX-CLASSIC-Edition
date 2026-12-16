#pragma once

#include "EntityHanging.h"

class World;
class EntityPlayer;

// net.minecraft.src.EntityLeashKnot (Java 1.6.4): the knot a lead makes on a fence post.
// Never saved to the chunk (Java writeToNBTOptional returns false): the leashed mob keeps the
// fence position in its "Leash" tag and recreates the knot when it loads. Here that is done by
// leaving the class out of EntityList, so Entity::addEntityID finds no id and skips it.
class EntityLeashKnot : public EntityHanging
{
public:
    explicit EntityLeashKnot(World *world);
    EntityLeashKnot(World *world, int x, int y, int z);
    ~EntityLeashKnot() override = default;

    int func_82329_d() override { return 9; } // getWidthPixels
    int func_82330_g() override { return 9; } // getHeightPixels
    void dropItemStack() override {}           // Java onBroken: a knot drops nothing
    bool isInRangeToRenderDist(double distanceSq) override { return distanceSq < 1024.0; }
    void writeEntityToNBT(NBTTagCompound *nbt) override { (void)nbt; }
    void readEntityFromNBT(NBTTagCompound *nbt) override { (void)nbt; }
    bool interact(EntityPlayer *player) override; // Java interactFirst
    bool onValidSurface() override;

    // Java func_110129_a: spawn a knot on the fence at x,y,z.
    static EntityLeashKnot *createKnot(World *world, int x, int y, int z);
    static EntityLeashKnot *getKnotForBlock(World *world, int x, int y, int z);

protected:
    void entityInit() override;
};
