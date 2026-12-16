#ifndef RENDERLIVING_H
#define RENDERLIVING_H

#include "Render.h"

class ModelBase;
class EntityLivingBase;
class FontRenderer;

class RenderLiving : public Render {
public:
    RenderLiving(ModelBase* modelbase, float f);
    ~RenderLiving() override;

    void setRenderPassModel(ModelBase* modelbase);

    virtual void doRenderLiving(EntityLivingBase* entityliving, double d, double d1, double d2, float f, float f1);

    virtual void doRender(Entity* entity, double d, double d1, double d2, float f, float f1) override;

protected:
    virtual void translateEntity(EntityLivingBase* entityliving, double d, double d1, double d2);
    virtual void rotateCorpse(EntityLivingBase* entityliving, float f, float f1, float f2);
    float getSwingProgress(EntityLivingBase* entityliving, float f);
    virtual float getTicksExisted(EntityLivingBase* entityliving, float f);
    virtual void renderEquippedItems(EntityLivingBase* entityliving, float f);
    virtual void renderModel(EntityLivingBase* entityliving, float f, float f1, float f2, float f3, float f4, float f5);
    virtual int inheritRenderPass(EntityLivingBase* entityliving, int i, float f);
    virtual int shouldRenderPass(EntityLivingBase* entityliving, int i, float f);
    virtual void renderArmorOverlay(EntityLivingBase* entityliving, int i, float f) { (void)entityliving; (void)i; (void)f; }
    virtual float getDeathMaxRotation(EntityLivingBase* entityliving);
    virtual int getColorMultiplier(EntityLivingBase* entityliving, float f, float f1);
    virtual void preRenderCallback(EntityLivingBase* entityliving, float f);
    virtual void passSpecialRender(EntityLivingBase* entityliving, double d, double d1, double d2);
    void renderLivingLabel(EntityLivingBase* entityliving, std::string s, double d, double d1, double d2, int i);

    ModelBase* mainModel;
    ModelBase* renderPassModel;
};

#endif
