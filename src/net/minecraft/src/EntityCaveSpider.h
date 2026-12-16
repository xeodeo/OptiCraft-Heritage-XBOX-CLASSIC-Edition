#pragma once

#include "EntitySpider.h"

// net.minecraft.src.EntityCaveSpider
class EntityCaveSpider : public EntitySpider
{
public:
	explicit EntityCaveSpider(World *world);

	void applyEntityAttributes() override;
	float spiderScaleAmount() override;
	bool attackEntityAsMob(Entity *target) override;
};
