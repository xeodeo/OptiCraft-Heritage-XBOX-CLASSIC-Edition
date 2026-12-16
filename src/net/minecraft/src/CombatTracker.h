#pragma once

#include <string>
#include <vector>

#include "CombatEntry.h"
#include "java/Type.h"

class DamageSource;
class EntityLivingBase;

// net.minecraft.src.CombatTracker (Java 1.5.2)
class CombatTracker
{
public:
	explicit CombatTracker(EntityLivingBase *fighter);

	void updateFallState();
	void recordDamage(const DamageSource &source, float healthBefore, float damage);
	std::string getDeathMessage();
	EntityLivingBase *getBestAttacker() const;
	void reset();

private:
	const CombatEntry *getBestCombatEntry() const;
	static std::string getFallSuffixOrGeneric(const CombatEntry *entry);
	void resetFallSuffix();
	void resetCombatIfExpired();

	std::vector<CombatEntry> combatEntries;
	EntityLivingBase *fighter;
	int_t lastDamageTime;
	bool inCombat;
	bool takingDamage;
	std::string fallSuffix;
};
