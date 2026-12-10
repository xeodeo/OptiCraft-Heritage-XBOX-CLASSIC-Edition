#pragma once

#include "EntityAnimal.h"

class EntityAITempt;
class EntityPlayer;
class ItemStack;
class NBTTagCompound;
class World;

// From Mojang 1.16.5 net.minecraft.world.entity.monster.Strider (buzon 178).
// Peaceful Nether lava-striding creature (MobCategory.CREATURE) active only in
// NewFeatures worlds. Uses lightweight classic AI goals (no Brain) so Xbox/PS2
// tick cost and RAM stay minimal.
class EntityStrider : public EntityAnimal
{
public:
    explicit EntityStrider(World *world);

    bool isAIEnabled() override { return true; }
    int_t getMaxHealth() const override { return 20; }
    bool isBurning() override { return false; }
    bool canBeSteered() override;
    bool getCanSpawnHere() override;
    void initCreature() override;

    void onUpdate() override;
    void onLivingUpdate() override;
    void moveEntityWithHeading(float strafe, float forward) override;
    void fall(float distance) override;
    double getMountedYOffset() override;
    bool turnsRiderView() const override { return false; }

    bool isWheat(ItemStack *stack) const override;
    bool interact(EntityPlayer *player) override;
    EntityAnimal *spawnBabyAnimal(EntityAnimal *mate) override;

    void writeEntityToNBT(NBTTagCompound *tag) override;
    void readEntityFromNBT(NBTTagCompound *tag) override;

    // Saddle & cold (shivering outside lava) state synced via DataWatcher 16.
    bool getSaddled() const;
    void setSaddled(bool saddled);
    bool isSaddleable() const;
    void equipSaddle(bool playSound);

    bool isCold() const;
    void setCold(bool cold);

    // ItemBasedSteering boost triggered by ItemWarpedFungusOnAStick.
    bool boost();
    bool isStandingOnLava() const;
    bool isPanicking() const { return panicTicks > 0; }
    bool isBeingTempted() const;

    float getMoveSpeed1165() const;
    float getSteeringSpeed1165() const;

    // Safe world query that never forces loading unloaded neighbour chunks.
    bool isLavaBlockSafe(int_t x, int_t y, int_t z) const;

protected:
    void entityInit() override;
    void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
    jstring getLivingSound() override;
    jstring getHurtSound() override;
    jstring getDeathSound() override;
    void playStepSound(int_t x, int_t y, int_t z, int_t blockId) override;

private:
    void floatStrider();
    void updateColdState();
    void moveOnLavaSurface(float strafe, float forward, float moveFactor);
    void spawnStriderJockey();

    EntityAITempt *temptFungus = nullptr;
    EntityAITempt *temptStick = nullptr;

    // ItemBasedSteering state (1.16.5 boost duration: 140..980 ticks).
    bool boosting = false;
    int_t boostTime = 0;
    int_t boostTimeTotal = 0;
    int_t panicTicks = 0;
    bool lastSizeChild = false;
};
