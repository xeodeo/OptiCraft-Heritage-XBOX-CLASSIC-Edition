#pragma once

#include <string>

#include "java/Type.h"

class EntityLivingBase;

// net.minecraft.src.BossStatus: values are copied, never an entity pointer, so a boss that dies or
// unloads between its render and the HUD cannot leave a dangling reference.
class BossStatus
{
public:
	static float healthScale;
	static int_t statusBarLength;
	static std::string bossName;
	static bool field_82825_d;   // darken the sky (Wither)

	static void func_82824_a(int_t bossHealth, int_t maxHealth, const std::string &name, bool darkenSky);

	// Java 1.6.4 BossStatus.setBossStatus(IBossDisplayData, boolean): float
	// health over max health, and the boss's name tag when it has one.
	// `legacyWatcherHealth` is the 1.5.2 int health of watcher slot 16, still
	// the only health a protocol-61 server (1.5.2 or any translator) sends for
	// the dragon and the Wither; a 1.6.4 server and single player fill the
	// float health slot instead.
	static void setBossStatus(EntityLivingBase *boss, int_t legacyWatcherHealth,
		const std::string &defaultName, bool darkenSky);
};
