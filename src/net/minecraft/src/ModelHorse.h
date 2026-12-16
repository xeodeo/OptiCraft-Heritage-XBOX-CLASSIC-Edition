#pragma once

#include "ModelBase.h"

class Entity;
class EntityLivingBase;
class ModelRenderer;

// net.minecraft.src.ModelHorse (Java 1.6.4): horse, donkey, mule, zombie and
// skeleton horse, all on one 128x128 texture. Saddle, bridle and reins, donkey
// chests and the long mule/donkey ears are parts of the same model, shown by
// what IHorse says. Field names are Java 1.6.4's (several are still func_/field_
// there); the comments say what each obfuscated part is.
class ModelHorse : public ModelBase
{
public:
    ModelHorse();
    ~ModelHorse() override;

    void render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    void setLivingAnimations(EntityLivingBase *entityliving, float f, float f1, float f2) override;

private:
    static void func_110682_a(ModelRenderer *part, float x, float y, float z);
    // Java: interpolate between two yaws through the short way round.
    static float func_110683_a(float from, float to, float partialTicks);

    ModelRenderer *head;
    ModelRenderer *mouthTop;
    ModelRenderer *mouthBottom;
    ModelRenderer *horseLeftEar;
    ModelRenderer *horseRightEar;
    ModelRenderer *field_110703_f; // long (donkey/mule) left ear
    ModelRenderer *field_110704_g; // long (donkey/mule) right ear
    ModelRenderer *neck;
    ModelRenderer *field_110717_i; // bridle around the face (saddled)
    ModelRenderer *mane;
    ModelRenderer *body;
    ModelRenderer *tailBase;
    ModelRenderer *tailMiddle;
    ModelRenderer *tailTip;
    ModelRenderer *backLeftLeg;
    ModelRenderer *backLeftShin;
    ModelRenderer *backLeftHoof;
    ModelRenderer *backRightLeg;
    ModelRenderer *backRightShin;
    ModelRenderer *backRightHoof;
    ModelRenderer *frontRightLeg;  // Java name; it is the +X (left) front leg
    ModelRenderer *frontLeftShin;
    ModelRenderer *frontLeftHoof;
    ModelRenderer *field_110684_D; // -X (right) front leg
    ModelRenderer *frontRightShin;
    ModelRenderer *frontRightHoof;
    ModelRenderer *field_110687_G; // donkey chest, left
    ModelRenderer *field_110695_H; // donkey chest, right
    ModelRenderer *field_110696_I; // saddle seat
    ModelRenderer *field_110697_J; // saddle front
    ModelRenderer *field_110698_K; // saddle back
    ModelRenderer *field_110691_L; // left stirrup rope
    ModelRenderer *field_110692_M; // left stirrup
    ModelRenderer *field_110693_N; // right stirrup rope
    ModelRenderer *field_110694_O; // right stirrup
    ModelRenderer *field_110700_P; // left bit (mouth metal)
    ModelRenderer *field_110699_Q; // right bit
    ModelRenderer *field_110702_R; // left rein (only while ridden)
    ModelRenderer *field_110701_S; // right rein
};
