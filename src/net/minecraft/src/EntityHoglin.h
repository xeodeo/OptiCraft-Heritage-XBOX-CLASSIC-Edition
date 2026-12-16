#pragma once

#include <memory>

#include "Brain1165.h"
#include "EntityAnimal.h"
#include "IMob.h"

// from Mojang 1.16.5 net.minecraft.world.entity.monster.hoglin.Hoglin
// (Animal, Enemy, HoglinBase) and HoglinAi. NewFeatures only (buzon 166
// step 3): it spawns in the crimson forest of the 1.16.5 Nether and from
// its spawn egg, both only in a NewFeatures world.
class EntityHoglin : public EntityAnimal, public IMob, public B1165::BrainMob
{
public:
    explicit EntityHoglin(World *world);
    ~EntityHoglin() override;

    // BrainMob
    B1165::Brain &getBrain() override { return *brain; }
    int mobKind() const override;
    double knockbackResistance() const override { return 0.6; }
    float movementSpeed() const override;
    bool isBabyMob() const override;
    float getWalkTargetValue(int x, int y, int z) override;
    bool doHurtTarget(Entity *target) override;
    void strafe(float, float) override {}
    void swingMainHand() override {}
    void setAggressive(bool a) override { aggressive = a; }
    bool isInLoveMob() const override { return isInLove(); }
    bool canMateWith(EntityLivingBase *other) const override;
    void spawnChildFromBreeding(EntityLivingBase *partner) override;

    bool isAIEnabled() override { return true; }
    bool getCanSpawnHere() override;
    void initCreature() override;
    // Java 1.6.4 / Mojang 1.16.5: max health is the generic.maxHealth attribute.
    void applyEntityAttributes() override;
    bool attackEntityFrom(Entity *entity, float damage) override;
    bool attackEntityFrom(const DamageSource &source, float damage) override;
    void knockBack(Entity *entity, float damage, double dx, double dz) override;
    bool interact(EntityPlayer *player) override;
    void onLivingUpdate() override;
    void handleHealthUpdate(byte_t id) override;
    void writeEntityToNBT(NBTTagCompound *tag) override;
    void readEntityFromNBT(NBTTagCompound *tag) override;
    bool isWheat(ItemStack *stack) const override;
    EntityAnimal *spawnBabyAnimal(EntityAnimal *mate) override;
    const char *getEntityTexture() override { return "/mob/hoglin.png"; }
    bool shouldDropExperience() override { return true; }
    int_t getTalkInterval() override { return 120; }

    int getAttackAnimationRemainingTicks() const { return attackAnimationRemainingTicks; }
    bool isAdult() { return !isChild(); }
    bool isConverting();
    bool canBeHunted() { return isAdult() && !cannotBeHunted; }
    void setImmuneToZombification(bool immune);
    void setCannotBeHunted(bool v) { cannotBeHunted = v; }
    // Mob.setPersistenceRequired (bred, fed).
    void setPersistenceRequired() { persistenceRequired = true; }
    bool isPacified() const;
    // HoglinAi.onHitTarget / wasHurtBy, used by the piglins too.
    void onHitTarget(EntityLivingBase *target);

protected:
    void entityInit() override;
    void updateAITasks() override;
    bool canDespawn() override { return !persistenceRequired; }
    int_t getExperiencePoints(EntityPlayer *player) override;
    jstring getLivingSound() override;
    jstring getHurtSound() override;
    jstring getDeathSound() override;
    void playStepSound(int_t x, int_t y, int_t z, int_t blockId) override;
    void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
    void dropRareDrop(int_t) override {}

private:
    void customServerAiStep();
    void updateActivity();
    const char *soundForCurrentActivity();
    void playActivitySound(const char *event);
    bool isImmuneToZombification();
    bool canFallInLove() const;
    void ageUp(int seconds, bool forced);
    void finishConversion();
    void wasHurtBy(EntityLivingBase *attacker);

    std::unique_ptr<B1165::Brain> brain;
    int attackAnimationRemainingTicks = 0;
    int timeInOverworld = 0;
    bool cannotBeHunted = false;
    bool persistenceRequired = false;
    bool aggressive = false;
    int forcedAge = 0;
    int forcedAgeTimer = 0;
};
