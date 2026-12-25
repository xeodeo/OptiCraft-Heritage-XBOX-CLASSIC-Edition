#pragma once

#include "ModelBase.h"

class ModelRenderer;
class EntityBoat;

// net.minecraft.src.ModelBoat
//
// boatSides is the 1.6.4 boat (64x32 /item/boat.png), still drawn when the
// modern texture is missing (an old assets.pak). The rest is Java 1.16.5
// BoatModel (mcp-diff/src1165c/net/minecraft/client/model/BoatModel.java, same
// numbers in LCE Wii U Reborn BoatModel.cpp): five hull parts and two paddles on
// the 128x64 entity/boat/oak.png, plus the water patch that keeps the water
// surface out of the hull.
class ModelBoat : public ModelBase
{
public:
	ModelBoat();
	~ModelBoat() override;

	void render(float f, float f1, float f2, float f3, float f4, float f5) override;
	void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;

	// Java 1.16.5 BoatModel.setupAnim + renderToBuffer.
	void renderModern(EntityBoat *boat, float partialTicks, float scale);
	// Java 1.16.5 BoatModel.waterPatch (drawn depth-only by the renderer).
	void renderWaterPatch(float scale);

	ModelRenderer *boatSides[5];

private:
	ModelRenderer *makePaddle(bool left);
	void animatePaddle(EntityBoat *boat, int side, float partialTicks);

	ModelRenderer *modernParts[5];
	ModelRenderer *paddles[2];
	ModelRenderer *waterPatch;
};
