#pragma once

#include <memory>

#include "Brain1165.h"
#include "EntityMob.h"

// from Mojang 1.16.5 net.minecraft.world.entity.monster.Zoglin (Monster,
// Enemy, HoglinBase). NewFeatures only (buzon 166 step 3): a hoglin that
// stays 15 s outside the Nether turns into one; also from its spawn egg.
class EntityZoglin : public EntityMob, public B1165::BrainMob
{
public:
    explicit EntityZoglin(World *world);
    ~EntityZoglin() override;

    // BrainMob
    B1165::Brain &getBrain() override { return *brain; }
    int mobKind() const override;
    double knockbackResistance() const override { return 0.6; }
    float movementSpeed() const override;
    bool isBabyMob() const override { return baby(); }
    float getWalkTargetValue(int x, int y, int z) override;
    bool doHurtTarget(Entity *target) override;
    void strafe(float, float) override {}
    void swingMainHand() override {}
    void setAggressive(bool a) override { aggressive = a; }

    bool isAIEnabled() override { return true; }
    // Java 1.6.4 / Mojang 1.16.5: max health is the generic.maxHealth attribute.
    void applyEntityAttributes() override;
    bool isChild() override { return baby(); }
    void setBaby(bool baby);
    void setPersistenceRequired() { persistenceRequired = true; }
    EnumCreatureAttribute getCreatureAttribute() const override;
    bool attackEntityFrom(Entity *entity, float damage) override;
    bool attackEntityFrom(const DamageSource &source, float damage) override;
    void knockBack(Entity *entity, float damage, double dx, double dz) override;
    void onLivingUpdate() override;
    void onUpdate() override;
    void handleHealthUpdate(byte_t id) override;
    void writeEntityToNBT(NBTTagCompound *tag) override;
    void readEntityFromNBT(NBTTagCompound *tag) override;
    const char *getEntityTexture() override { return "/mob/zoglin.png"; }
    int getAttackAnimationRemainingTicks() const { return attackAnimationRemainingTicks; }

protected:
    void entityInit() override;
    void updateAITasks() override;
    bool canDespawn() override { return !persistenceRequired; }
    int_t getExperiencePoints(EntityPlayer *player) override { return 5; }
    jstring getLivingSound() override;
    jstring getHurtSound() override;
    jstring getDeathSound() override;
    void playStepSound(int_t x, int_t y, int_t z, int_t blockId) override;
    void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
    void dropRareDrop(int_t) override {}

private:
    bool baby() const;
    void customServerAiStep();
    void updateActivity();

    std::unique_ptr<B1165::Brain> brain;
    int attackAnimationRemainingTicks = 0;
    bool persistenceRequired = false;
    bool aggressive = false;
    bool lastSizeBaby = false;
};
