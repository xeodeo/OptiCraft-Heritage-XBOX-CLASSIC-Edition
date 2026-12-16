#include "ModelLeashKnot.h"

#include "ModelRenderer.h"

ModelLeashKnot::ModelLeashKnot()
{
    // Size first: ModelRenderer reads the texture size from its model.
    textureWidth = 32;
    textureHeight = 32;
    field_110723_a = new ModelRenderer(this, 0, 0);
    field_110723_a->addBox(-3.0f, -6.0f, -3.0f, 6, 8, 6, 0.0f);
    field_110723_a->setRotationPoint(0.0f, 0.0f, 0.0f);
}

ModelLeashKnot::~ModelLeashKnot()
{
    delete field_110723_a;
}

void ModelLeashKnot::render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    (void)entity;
    setRotationAngles(f, f1, f2, f3, f4, f5);
    field_110723_a->render(f5);
}

void ModelLeashKnot::setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5)
{
    ModelBase::setRotationAngles(f, f1, f2, f3, f4, f5);
    field_110723_a->rotateAngleY = f3 / (180.0f / 3.14159265f);
    field_110723_a->rotateAngleX = f4 / (180.0f / 3.14159265f);
}
