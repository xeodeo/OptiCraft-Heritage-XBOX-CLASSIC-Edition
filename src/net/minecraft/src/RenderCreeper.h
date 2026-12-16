#ifndef RENDERCREEPER_H
#define RENDERCREEPER_H

#include "RenderLiving.h"

class EntityCreeper;
class ModelBase;
class ModelCreeper;

class RenderCreeper : public RenderLiving {
public:
    RenderCreeper();
    ~RenderCreeper() override;

protected:
    void updateCreeperScale(EntityCreeper* entityCreeper, float f);

    int updateCreeperColorMultiplier(EntityCreeper* entityCreeper, float f, float f1);

    int shouldRenderCreeperPass(EntityCreeper* entityCreeper, int i, float f);

    int inheritCreeperRenderPass(EntityCreeper* entityCreeper, int i, float f);

    virtual void preRenderCallback(EntityLivingBase* entityLiving, float f) override;

    virtual int getColorMultiplier(EntityLivingBase* entityLiving, float f, float f1) override;

    virtual int shouldRenderPass(EntityLivingBase* entityLiving, int i, float f) override;

    virtual int inheritRenderPass(EntityLivingBase* entityLiving, int i, float f) override;

private:
    ModelBase* chargedCreeperModel;
};

#endif