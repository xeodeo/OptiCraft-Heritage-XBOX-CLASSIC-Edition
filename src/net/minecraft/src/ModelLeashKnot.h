#pragma once

#include "ModelBase.h"

class ModelRenderer;

// net.minecraft.src.ModelLeashKnot (Java 1.6.4): one 6x8x6 box, texture 32x32.
class ModelLeashKnot : public ModelBase
{
public:
    ModelLeashKnot();
    ~ModelLeashKnot() override;

    void render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;

    ModelRenderer *field_110723_a;
};
