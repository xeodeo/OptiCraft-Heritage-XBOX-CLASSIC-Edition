#include "BossStatus.h"

#include "EntityLivingBase.h"
#include "Packet.h"
#include "World.h"

float BossStatus::healthScale = 0.0f;
int_t BossStatus::statusBarLength = 0;
std::string BossStatus::bossName;
bool BossStatus::field_82825_d = false;

void BossStatus::func_82824_a(int_t bossHealth, int_t maxHealth, const std::string &name, bool darkenSky)
{
	healthScale = maxHealth > 0 ? static_cast<float>(bossHealth) / static_cast<float>(maxHealth) : 0.0f;
	statusBarLength = 100;
	bossName = name;
	field_82825_d = darkenSky;
}

void BossStatus::setBossStatus(EntityLivingBase *boss, int_t legacyWatcherHealth,
	const std::string &defaultName, bool darkenSky)
{
	if (boss == nullptr)
		return;
	const float maxHealth = boss->getMaxHealth();
	const bool proto61Server = boss->worldObj != nullptr && boss->worldObj->multiplayerWorld && !Packet::isWire78();
	const float health = proto61Server ? static_cast<float>(legacyWatcherHealth) : boss->getHealth();
	healthScale = maxHealth > 0.0f ? health / maxHealth : 0.0f;
	statusBarLength = 100;
	bossName = boss->hasCustomNameTag() ? boss->getCustomNameTag() : defaultName;
	field_82825_d = darkenSky;
}
