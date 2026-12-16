#pragma once

#include <memory>

#include "Brain1165.h"
#include "EntityMob.h"

class EntityItem;
class EntityPlayer;
class ItemStack;

// from Mojang 1.16.5 net.minecraft.world.entity.monster.piglin: AbstractPiglin,
// Piglin, PiglinBrute, PiglinAi, PiglinBruteAi and their behaviours and
// sensors (buzon 166 step 3). NewFeatures only: they spawn in the 1.16.5
// Nether biomes and from their spawn eggs, both only in a NewFeatures world.
//
// The 1.5.2 EntityLiving has no equipment (it is the 1.2.5 entity with
// getHeldItem). 1.16.5 Mob keeps two hands and four armour slots with drop
// chances, picks items up and wears what it picks; the piglins depend on all
// of that (bartering in the off hand, crossbow or sword in the main hand,
// golden armour), so AbstractPiglin carries the Mob equipment itself, saved
// as HandItems/ArmorItems/HandDropChances/ArmorDropChances like 1.16.5.
class EntityAbstractPiglin : public EntityMob, public B1165::BrainMob
{
public:
    // EquipmentSlot.values() order.
    enum Slot { MAINHAND = 0, OFFHAND, FEET, LEGS, CHEST, HEAD, SLOT_COUNT };

    explicit EntityAbstractPiglin(World *world);
    ~EntityAbstractPiglin() override;

    // BrainMob
    B1165::Brain &getBrain() override { return *brain; }
    float getWalkTargetValue(int x, int y, int z) override;
    bool doHurtTarget(Entity *target) override;
    ItemStack *mainHandItem() override { return equipment[MAINHAND]; }
    bool isHoldingItem(Item *item) override;
    void strafe(float forwards, float right) override;
    void swingMainHand() override;
    void setAggressive(bool a) override { aggressive = a; }
    bool lastDamage(Entity *&attacker) override;

    bool isAIEnabled() override { return true; }
    ItemStack *getHeldItem() override { return equipment[MAINHAND]; }
    int_t getTotalArmorValue() const override;
    float getEyeHeight() override;
    double getYOffset() override;
    double getMountedYOffset() override;
    bool getCanSpawnHere() override;
    void knockBack(Entity *entity, float damage, double dx, double dz) override;
    void onUpdate() override;
    void playLivingSound() override;
    void writeEntityToNBT(NBTTagCompound *tag) override;
    void readEntityFromNBT(NBTTagCompound *tag) override;

    ItemStack *getItemBySlot(int slot) const { return equipment[slot]; }
    // Mob.setItemSlot: takes ownership of `stack` (nullptr empties the slot).
    void setItemSlot(int slot, ItemStack *stack);
    ItemStack *offhandItem() const { return equipment[OFFHAND]; }
    bool isAggressive() const { return aggressive; }
    bool isAdult() { return !isChild(); }
    bool isConverting();
    void setImmuneToZombification(bool immune);
    void setPersistenceRequired() { persistenceRequired = true; }
    virtual bool canHunt() const = 0;
    // PiglinArmPose.
    enum ArmPose { ATTACKING_WITH_MELEE_WEAPON, CROSSBOW_HOLD, CROSSBOW_CHARGE, ADMIRING_ITEM, DANCING, DEFAULT };
    virtual ArmPose getArmPose() = 0;
    bool isHoldingMeleeWeapon();
    // getSoundVolume/getSoundPitch are protected in EntityLiving; PiglinAi plays
    // the activity sounds from outside the class (getVoicePitch in 1.16.5).
    float voiceVolume() { return getSoundVolume(); }
    float voicePitch() { return getSoundPitch(); }

protected:
    void entityInit() override;
    void updateAITasks() override;
    bool canDespawn() override { return !persistenceRequired; }
    void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
    void dropRareDrop(int_t) override {}
    void onLivingUpdate() override;
    void playStepSound(int_t x, int_t y, int_t z, int_t blockId) override;

    virtual void customServerAiStep();
    virtual void finishConversion();
    virtual const char *convertedSound() const = 0;
    // Mob.populateDefaultEquipmentEnchantments with DifficultyInstance.getSpecialMultiplier.
    void populateDefaultEquipmentEnchantments();
    // Mob.equipItemIfPossible / canReplaceCurrentItem / setItemSlotAndDropWhenKilled.
    bool equipItemIfPossible(ItemStack *stack);
    virtual bool canReplaceCurrentItem(ItemStack *candidate, ItemStack *current);
    bool canReplaceEqualItem(ItemStack *candidate, ItemStack *current);
    void setItemSlotAndDropWhenKilled(int slot, ItemStack *stack);
    void setGuaranteedDrop(int slot) { dropChances[slot] = 2.0f; }
    // Entity.spawnAtLocation(stack): takes ownership.
    void spawnStack(ItemStack *stack);
    // Mob.aiStep looting: canPickUpLoot and the mobGriefing rule.
    virtual void pickUpItem(EntityItem *item) = 0;
    void onItemPickupFx(EntityItem *item);
    void updateSwingTime();
    // A saved ANGRY_AT player is only found once it is in the world again.
    void resolvePendingAnger();

    std::unique_ptr<B1165::Brain> brain;
    ItemStack *equipment[SLOT_COUNT] = {};
    float dropChances[SLOT_COUNT];
    int timeInOverworld = 0;
    bool persistenceRequired = false;
    bool aggressive = false;
    float baseSpeed = 0.35f;
    float attackDamage = 5.0f;
    // LivingEntity.swing / updateSwingTime (the 1.5.2 EntityLiving only swings
    // for players); drives swingProgress, the model's attackTime.
    bool swinging = false;
    int swingTime = 0;
    // LivingEntity.lastHurtByMob / getLastDamageSource for HurtBySensor (the
    // 1.5.2 entity keeps neither).
    int lastHurtStamp = -1000;
    int lastHurtById = -1;
    jstring pendingAngryAt;
    long_t pendingAngryTtl = 0;
};

class EntityPiglin : public EntityAbstractPiglin
{
public:
    explicit EntityPiglin(World *world);
    ~EntityPiglin() override;

    int mobKind() const override;
    float movementSpeed() const override;
    bool isBabyMob() const override { return baby(); }
    bool canFireProjectileWeapon(Item *item) const override;
    bool wantsToPickUp(ItemStack *stack) override;
    void startUsingCrossbow() override;
    bool isUsingItemNow() const override { return usingItem; }
    int ticksUsingItem() const override;
    void releaseUsingItem() override;
    void stopUsingItem() override;
    void setChargingCrossbow(bool c) override;
    void performRangedAttack(EntityLivingBase *target) override;
    void setCrossbowCharged(bool charged) override;

    bool isChild() override { return baby(); }
    void setBaby(bool baby);
    // Java 1.6.4 / Mojang 1.16.5: max health is the generic.maxHealth attribute.
    void applyEntityAttributes() override;
    bool canHunt() const override { return !cannotHunt; }
    ArmPose getArmPose() override;
    bool isDancing();
    void setDancing(bool dancing);
    bool isChargingCrossbow();
    int crossbowUseTicks() const { return ticksUsingItem(); }
    void initCreature() override;
    bool interact(EntityPlayer *player) override;
    bool attackEntityFrom(Entity *entity, float damage) override;
    bool attackEntityFrom(const DamageSource &source, float damage) override;
    void onUpdate() override;
    bool startRidingEntity(Entity *vehicle) override;
    void writeEntityToNBT(NBTTagCompound *tag) override;
    void readEntityFromNBT(NBTTagCompound *tag) override;
    const char *getEntityTexture() override { return "/mob/piglin.png"; }

    // Piglin inventory (SimpleContainer(8)).
    ItemStack *addToInventory(ItemStack *stack);
    bool canAddToInventory(ItemStack *stack);
    void holdInMainHand(ItemStack *stack);
    void holdInOffHand(ItemStack *stack);
    bool canReplaceCurrentItem(ItemStack *candidate);
    bool equipIfPossible(ItemStack *stack) { return equipItemIfPossible(stack); }
    void spawnAtLocation(ItemStack *stack) { spawnStack(stack); }
    void setCannotHunt(bool v) { cannotHunt = v; }
    void swingOffHand() { swingMainHand(); }

protected:
    void entityInit() override;
    void onLivingUpdate() override;
    void customServerAiStep() override;
    void finishConversion() override;
    const char *convertedSound() const override { return "entity.piglin.converted_to_zombified"; }
    bool canReplaceCurrentItem(ItemStack *candidate, ItemStack *current) override;
    void pickUpItem(EntityItem *item) override;
    void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
    int_t getExperiencePoints(EntityPlayer *player) override { return 5; }
    jstring getLivingSound() override;
    jstring getHurtSound() override { return "entity.piglin.hurt"; }
    jstring getDeathSound() override { return "entity.piglin.death"; }

private:
    bool baby() const;
    void updateUsingItem();

    ItemStack *inventory[8] = {};
    bool cannotHunt = false;
    bool usingItem = false;
    int useItemRemaining = 0;
    bool lastSizeBaby = false;
};

class EntityPiglinBrute : public EntityAbstractPiglin
{
public:
    explicit EntityPiglinBrute(World *world);

    int mobKind() const override;
    float movementSpeed() const override;
    bool isBabyMob() const override { return false; }
    bool wantsToPickUp(ItemStack *stack) override;

    // Java 1.6.4 / Mojang 1.16.5: max health is the generic.maxHealth attribute.
    void applyEntityAttributes() override;
    bool canHunt() const override { return false; }
    ArmPose getArmPose() override;
    void initCreature() override;
    bool attackEntityFrom(Entity *entity, float damage) override;
    bool attackEntityFrom(const DamageSource &source, float damage) override;
    const char *getEntityTexture() override { return "/mob/piglin_brute.png"; }

protected:
    void customServerAiStep() override;
    const char *convertedSound() const override { return "entity.piglin_brute.converted_to_zombified"; }
    void pickUpItem(EntityItem *item) override;
    int_t getExperiencePoints(EntityPlayer *player) override;
    jstring getLivingSound() override { return "entity.piglin_brute.ambient"; }
    jstring getHurtSound() override { return "entity.piglin_brute.hurt"; }
    jstring getDeathSound() override { return "entity.piglin_brute.death"; }
};

// from Mojang 1.16.5 PiglinAi (the parts other classes call).
namespace PiglinAi
{
bool isLovedItem(int itemId);
bool isWearingGold(EntityLivingBase *e);
// Piglins within 16 blocks get angry at a player who opens a chest, an ender
// chest or a chest minecart (requireLineOfSight) or breaks a guarded block.
void angerNearbyPiglins(EntityPlayer *player, bool requireLineOfSight);
// Block.playerWillDestroy: BlockTags.GUARDED_BY_PIGLINS.
void onPlayerWillDestroy(World *world, EntityPlayer *player, int blockId);
// PiglinAi.maybeRetaliate (PiglinBruteAi.wasHurtBy uses it too).
void maybeRetaliate(EntityAbstractPiglin *piglin, EntityLivingBase *attacker);
}
