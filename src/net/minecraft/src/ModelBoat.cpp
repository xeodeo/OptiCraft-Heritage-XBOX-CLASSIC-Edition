#include "ModelBoat.h"

#include "EntityBoat.h"
#include "MathHelper.h"
#include "ModelRenderer.h"

ModelBoat::~ModelBoat()
{
	for (int i = 0; i < 5; i++)
	{
		delete boatSides[i];
		delete modernParts[i];
	}
	delete paddles[0];
	delete paddles[1];
	delete waterPatch;
}

ModelBoat::ModelBoat()
{
	boatSides[0] = new ModelRenderer(0, 8);
	boatSides[1] = new ModelRenderer(0, 0);
	boatSides[2] = new ModelRenderer(0, 0);
	boatSides[3] = new ModelRenderer(0, 0);
	boatSides[4] = new ModelRenderer(0, 0);
	int_t byte0 = 24;
	int_t byte1 = 6;
	int_t byte2 = 20;
	int_t byte3 = 4;
	boatSides[0]->addBox(-byte0 / 2, -byte2 / 2 + 2, -3.0f, byte0, byte2 - 4, 4, 0.0f);
	boatSides[0]->setRotationPoint(0.0f, 0 + byte3, 0.0f);
	boatSides[1]->addBox(-byte0 / 2 + 2, -byte1 - 1, -1.0f, byte0 - 4, byte1, 2, 0.0f);
	boatSides[1]->setRotationPoint(-byte0 / 2 + 1, 0 + byte3, 0.0f);
	boatSides[2]->addBox(-byte0 / 2 + 2, -byte1 - 1, -1.0f, byte0 - 4, byte1, 2, 0.0f);
	boatSides[2]->setRotationPoint(byte0 / 2 - 1, 0 + byte3, 0.0f);
	boatSides[3]->addBox(-byte0 / 2 + 2, -byte1 - 1, -1.0f, byte0 - 4, byte1, 2, 0.0f);
	boatSides[3]->setRotationPoint(0.0f, 0 + byte3, -byte2 / 2 + 1);
	boatSides[4]->addBox(-byte0 / 2 + 2, -byte1 - 1, -1.0f, byte0 - 4, byte1, 2, 0.0f);
	boatSides[4]->setRotationPoint(0.0f, 0 + byte3, byte2 / 2 - 1);
	boatSides[0]->rotateAngleX = 1.5707964f;
	boatSides[1]->rotateAngleY = 4.712389f;
	boatSides[2]->rotateAngleY = 1.5707964f;
	boatSides[3]->rotateAngleY = 3.1415927f;

	// Java 1.16.5 BoatModel constructor.
	const int_t texU[5] = {0, 0, 0, 0, 0};
	const int_t texV[5] = {0, 19, 27, 35, 43};
	for (int i = 0; i < 5; i++)
	{
		modernParts[i] = new ModelRenderer(texU[i], texV[i]);
		modernParts[i]->setTextureSize(128, 64);
	}
	modernParts[0]->addBox(-14.0f, -9.0f, -3.0f, 28, 16, 3, 0.0f);
	modernParts[0]->setRotationPoint(0.0f, 3.0f, 1.0f);
	modernParts[1]->addBox(-13.0f, -7.0f, -1.0f, 18, 6, 2, 0.0f);
	modernParts[1]->setRotationPoint(-15.0f, 4.0f, 4.0f);
	modernParts[2]->addBox(-8.0f, -7.0f, -1.0f, 16, 6, 2, 0.0f);
	modernParts[2]->setRotationPoint(15.0f, 4.0f, 0.0f);
	modernParts[3]->addBox(-14.0f, -7.0f, -1.0f, 28, 6, 2, 0.0f);
	modernParts[3]->setRotationPoint(0.0f, 4.0f, -9.0f);
	modernParts[4]->addBox(-14.0f, -7.0f, -1.0f, 28, 6, 2, 0.0f);
	modernParts[4]->setRotationPoint(0.0f, 4.0f, 9.0f);
	modernParts[0]->rotateAngleX = 1.5707964f;
	modernParts[1]->rotateAngleY = 4.712389f;
	modernParts[2]->rotateAngleY = 1.5707964f;
	modernParts[3]->rotateAngleY = 3.1415927f;
	paddles[0] = makePaddle(true);
	paddles[0]->setRotationPoint(3.0f, -5.0f, 9.0f);
	paddles[1] = makePaddle(false);
	paddles[1]->setRotationPoint(3.0f, -5.0f, -9.0f);
	paddles[1]->rotateAngleY = 3.1415927f;
	paddles[0]->rotateAngleZ = 0.19634955f;
	paddles[1]->rotateAngleZ = 0.19634955f;
	waterPatch = new ModelRenderer(0, 0);
	waterPatch->setTextureSize(128, 64);
	waterPatch->addBox(-14.0f, -9.0f, -3.0f, 28, 16, 3, 0.0f);
	waterPatch->setRotationPoint(0.0f, -3.0f, 1.0f);
	waterPatch->rotateAngleX = 1.5707964f;
}

// Java 1.16.5 BoatModel.makePaddle: an 18-long shaft and the blade.
ModelRenderer *ModelBoat::makePaddle(bool left)
{
	ModelRenderer *paddle = new ModelRenderer(62, left ? 0 : 20);
	paddle->setTextureSize(128, 64);
	paddle->addBox(-1.0f, 0.0f, -5.0f, 2, 2, 18);
	paddle->addBox(left ? -1.001f : 0.001f, -3.0f, 8.0f, 1, 6, 7);
	return paddle;
}

// Java 1.16.5 BoatModel.animatePaddle.
void ModelBoat::animatePaddle(EntityBoat *boat, int side, float partialTicks)
{
	const float rowing = boat->getRowingTime(side, partialTicks);
	ModelRenderer *paddle = paddles[side];
	auto clampedLerp = [](double from, double to, double t) {
		return t < 0.0 ? from : (t > 1.0 ? to : from + (to - from) * t);
	};
	paddle->rotateAngleX = (float)clampedLerp(-1.0471976f, -0.2617994f, (double)((MathHelper::sin(-rowing) + 1.0f) / 2.0f));
	paddle->rotateAngleY = (float)clampedLerp(-0.7853982f, 0.7853982f, (double)((MathHelper::sin(-rowing + 1.0f) + 1.0f) / 2.0f));
	if (side == 1)
	{
		paddle->rotateAngleY = 3.1415927f - paddle->rotateAngleY;
	}
}

void ModelBoat::renderModern(EntityBoat *boat, float partialTicks, float scale)
{
	animatePaddle(boat, 0, partialTicks);
	animatePaddle(boat, 1, partialTicks);
	for (int i = 0; i < 5; i++)
	{
		modernParts[i]->render(scale);
	}
	paddles[0]->render(scale);
	paddles[1]->render(scale);
}

void ModelBoat::renderWaterPatch(float scale)
{
	waterPatch->render(scale);
}

void ModelBoat::render(float f, float f1, float f2, float f3, float f4, float f5)
{
	for (int_t i = 0; i < 5; i++)
	{
		boatSides[i]->render(f5);
	}
}

void ModelBoat::setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5)
{
}
