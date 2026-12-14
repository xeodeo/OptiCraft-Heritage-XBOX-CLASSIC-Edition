#ifndef RENDERBIPED_H
#define RENDERBIPED_H

#include "RenderLiving.h"

class ModelBiped;
class EntityLiving;
class ItemStack;

class RenderBiped : public RenderLiving {
public:
    RenderBiped(ModelBiped* modelBiped, float f);
    RenderBiped(ModelBiped* modelBiped, float f, ModelBiped* armorChestplate, ModelBiped* armorLegs);
    ~RenderBiped() override;

    void doRenderLiving(EntityLiving* entityLiving, double d, double d1, double d2, float f, float f1) override;

    ModelBiped* modelBipedMain;

protected:
    int shouldRenderPass(EntityLiving* entityLiving, int pass, float partialTick) override;
    void renderArmorOverlay(EntityLiving* entityLiving, int pass, float partialTick) override;
    void renderEquippedItems(EntityLiving* entityLiving, float f) override;
    virtual void renderEquippedItemTranslate();

    // Java 1.5.2 RenderBiped.java:8-9 - shared per-renderer armor models (zero per-mob/per-frame allocations).
    ModelBiped* modelArmorChestplate;
    ModelBiped* modelArmor;
    bool ownsArmorModels;
};

#endif
