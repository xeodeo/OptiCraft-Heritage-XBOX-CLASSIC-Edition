#pragma once

#include "Render.h"
#include "ModelLeashKnot.h"

class EntityLivingBase;

// net.minecraft.src.RenderLeashKnot (Java 1.6.4). Also holds the lead rope drawing that Java
// 1.6.4 has in RenderLiving.func_110827_b, so RenderLiving.cpp only gains one call.
class RenderLeashKnot : public Render
{
public:
    RenderLeashKnot() = default;
    ~RenderLeashKnot() override = default;

    void doRender(Entity *entity, double x, double y, double z, float yaw, float partialTicks) override;

    // Java RenderLiving.func_110827_b: the rope from a leashed mob to its holder. Does nothing
    // for players (not EntityLiving) or mobs without a lead.
    static void renderLeash(EntityLivingBase *entity, double x, double y, double z, float yaw, float partialTicks);

private:
    ModelLeashKnot leashKnotModel;
};
