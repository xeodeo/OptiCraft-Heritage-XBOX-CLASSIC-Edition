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
	// Java 1.6.4 EntityCaveSpider.onSpawnWithEgg returns the data untouched without calling super:
	// cave spiders (spawner only) get no jockey, no hard-difficulty effect and no follow-range bonus.
	void onSpawnWithEgg(EntityLivingData &data) override { (void)data; }
	using EntitySpider::onSpawnWithEgg;
};
