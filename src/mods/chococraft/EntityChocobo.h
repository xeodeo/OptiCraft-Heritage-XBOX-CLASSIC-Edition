#pragma once

#include "net/minecraft/src/EntityAnimal.h"
#include "net/minecraft/src/IInventory.h"
#include <string>

class World;
class EntityPlayer;
class ItemStack;
class NBTTagCompound;

// ChocoCraft 4.1.5 (1.7.10) 9 chocobo colours
enum class ChocoboColor : int
{
    Yellow = 0, // Classic runner
    Green  = 1, // Climbs (stepHeight 2.0 when ridden)
    Blue   = 2, // Fast swimmer, floats on water, Water Breathing buff
    White  = 3, // Climbs, swims fast, high jump
    Black  = 4, // Fast, climbs, crosses water, high jump, Night Vision buff
    Gold   = 5, // Flies (A = up, L3 = down in air), climbs, swims, no fall dmg
    Pink   = 6, // Painted Gold: fastest flyer, climbs, swims, no fall dmg
    Red    = 7, // Painted Gold: fastest flyer, climbs, swims, no fall dmg
    Purple = 8  // Nether Chocobo: flies, fire & lava immune, Fire Resistance buff
};

enum class ChocoboAiMode : int
{
    Wander = 0,
    Follow = 1,
    Stay   = 2
};

class InventoryChocoboSaddlebag : public IInventory
{
public:
    static constexpr int_t SADDLEBAG_SLOTS = 27;
    static constexpr int_t PACKBAG_SLOTS   = 54;
    static constexpr int_t MAX_SLOTS       = 54;

    explicit InventoryChocoboSaddlebag(const std::string &title = "Chocobo Saddlebags", int_t slotCount = SADDLEBAG_SLOTS);
    ~InventoryChocoboSaddlebag() override;

    void setTitle(const std::string &title) { m_title = title; }
    void setSlotCount(int_t count);
    ItemStack *getStackInSlot(int_t slot) override;
    ItemStack *decrStackSize(int_t slot, int_t amount) override;
    ItemStack *getStackInSlotOnClosing(int_t slot) override;
    void setInventorySlotContents(int_t slot, ItemStack *stack) override;
    int_t getSizeInventory() override { return m_slotCount; }
    std::string getInvName() override { return m_title; }
    int_t getInventoryStackLimit() override { return 64; }
    void onInventoryChanged() override {}
    bool canInteractWith(EntityPlayer *player) override;

    void writeToNBT(NBTTagCompound *nbt) const;
    void readFromNBT(NBTTagCompound *nbt);
    void dropAllContents(World *world, double x, double y, double z);

private:
    std::string m_title;
    int_t m_slotCount;
    ItemStack *m_slots[MAX_SLOTS];
};

class EntityChocobo : public EntityAnimal
{
public:
    explicit EntityChocobo(World *world);
    ~EntityChocobo() override = default;

    // Colour & abilities (ChocoCraft 4.1.5)
    ChocoboColor getColor() const { return m_color; }
    void setColor(ChocoboColor color);
    static const char *getColorName(ChocoboColor color, bool spanish);
    static const char *getColorAbility(ChocoboColor color, bool spanish);
    static const char *getColorTextureFile(ChocoboColor color, bool isChicobo);
    // Riding controls for this colour (menu line, or the longer chat line on mounting).
    std::string getRideHelp(bool spanish, bool longForm) const;

    bool canClimb() const;
    bool canCrossWater() const;
    bool canJumpHigh() const;
    bool canFly() const;

    bool isMale() const { return m_isMale; }
    void setMale(bool male) { m_isMale = male; }

    bool isTamed() const { return m_tamed; }
    void setTamed(bool tamed) { m_tamed = tamed; }
    const std::string &getOwnerName() const { return m_ownerName; }
    void setOwnerName(const std::string &name) { m_ownerName = name; }

    bool isSaddled() const { return m_saddled; }
    void setSaddled(bool saddled);

    bool hasSaddlebags() const { return m_saddlebags; }
    void setSaddlebags(bool bags);

    bool hasPackbags() const { return m_packbags; }
    void setPackbags(bool pack);

    bool isHidename() const { return m_hidename; }
    void setHidename(bool hide) { m_hidename = hide; }

    const std::string &getCustomName() const { return m_customName; }
    void setCustomName(const std::string &name);

    ChocoboAiMode getAiMode() const { return m_aiMode; }
    void setAiMode(ChocoboAiMode mode) { m_aiMode = mode; }
    // EntityAnimalChocobo.toggleFollowWanderStay: follow -> stay -> wander -> follow.
    void toggleFollowWanderStay();
    // Chocopedia: owner check, change owner, drop saddle and bags (ChocoboDropGear).
    bool isOwner(const EntityPlayer *player) const;
    void changeOwner(const std::string &newOwner);
    void dropGear();
    // Name shown in the Chocopedia / menu: the chocobo's name, or "Chocobo <colour>".
    std::string getDisplayName(bool spanish) const;
    // ChocoboNames.getRandomName
    static const char *getRandomName(bool male, Random &rng);

    // ChocoCraft hunger (EntityAnimalChocobo.timeUntilHunger). In 4.1.5 it is off
    // (DEFAULT_HUNGER_ENABLED = false, "hunger not yet active"), so isHungry() is always
    // false; the timer is kept and saved as in the original.
    static constexpr bool HUNGER_ENABLED = false;
    int_t getTimeUntilHunger() const { return m_timeUntilHunger; }
    bool isHungry() const { return HUNGER_ENABLED && m_timeUntilHunger <= 0; }
    void feeding();

    bool isFlying() const { return m_flying; }
    void setFlying(bool flying) { m_flying = flying; }

    float getWingRotation() const { return m_wingRotation; }
    float getDestPos() const { return m_destPos; }

    std::string getChocoboTexturePath();
    InventoryChocoboSaddlebag *getSaddlebagInventory() { return &m_inventory; }

    void mountChocobo(EntityPlayer *player);
    void dismountChocobo(EntityPlayer *player);
    bool teleportToOwner(EntityPlayer *owner);

    // EntityLiving / EntityAnimal overrides
    void applyEntityAttributes() override;
    // ModChocoCraft.wildCanDespawn = false: wild flocks stay (ChocoboSpawner keeps them scarce).
    bool canDespawn() override { return false; }
    bool isAIEnabled() override { return false; }
    bool canBreatheUnderwater() override;
    // Chocobos keep their rider in water (1.5.2 port behaviour), unlike Java 1.6.4 horses.
    bool canBeRiddenInWater() const override { return true; }
    void updatePlayerActionState() override;
    void onLivingUpdate() override;
    void moveEntityWithHeading(float strafe, float forward) override;
    void moveEntity(double x, double y, double z) override;
    void onUpdate() override;
    void jump() override;
    // ChocoCraft 4.1.5 / 1.7.10 Entity.canRiderInteract: the rider cannot aim at
    // (and so cannot hit or re-click) the chocobo it is sitting on.
    bool canRiderInteract() override { return false; }
    void updateRiderPosition() override;
    double getMountedYOffset() override { return isChild() ? 0.65 : 1.65; }
    void fall(float dist) override;
    bool interact(EntityPlayer *player) override;
    bool isWheat(ItemStack *itemstack) const override;
    EntityAnimal *spawnBabyAnimal(EntityAnimal *mate) override;
    int_t getDropItemId() override;
    void onDeath(Entity *entity) override;
    void onDeath(const DamageSource &source) override;
    void writeEntityToNBT(NBTTagCompound *nbt) override;
    void readEntityFromNBT(NBTTagCompound *nbt) override;

protected:
    jstring getLivingSound() override;
    jstring getHurtSound() override;
    jstring getDeathSound() override;
    float getSoundVolume() override { return 0.65f; }
    float getSoundPitch() override;

private:
    static ChocoboColor breedColor(ChocoboColor a, ChocoboColor b, bool bothFedGold, Random &rng);
    // ChocoCraft 4.1.5 Constants: CHOCOBO_<COLOUR>_{LAND,WATER,AIR}SPEEDFACT / 100
    float getLandSpeedFactor() const;
    float getWaterSpeedFactor() const;
    float getAirSpeedFactor() const;
    void readRiderInput(EntityPlayer *rider);
    void applyMountedStepHeight(bool mounted);
    void applyRiderBuffs(EntityPlayer *rider);
    void doStrawHealing();
    void updateChocoboMaxHealth();
    void dropAllGearAndBags();
    void spawnParticles(const char *name, int count);
    void growUpToAdult();

    ChocoboColor m_color;
    bool m_isMale;
    bool m_tamed;
    bool m_saddled;
    bool m_saddlebags;
    bool m_packbags;
    bool m_hidename;
    bool m_fedGold;
    bool m_wasChild;
    bool m_flying;
    bool m_isHighJumping;
    bool m_gearDropped;
    ChocoboAiMode m_aiMode;
    std::string m_ownerName;
    std::string m_customName;
    InventoryChocoboSaddlebag m_inventory;
    float m_wingRotation;
    float m_destPos;
    float m_wingRotDelta;
    int_t m_timeUntilNextFeather;
    int_t m_flyParticleCooldown;
    // Rider input of this tick (ChocoCraft RiderActionState)
    float m_riderForward;
    float m_riderStrafe;
    bool m_riderJump;
    bool m_riderSneak;
    // Sneak only dismounts on a fresh press: a sneak still held (or toggled on)
    // from opening the chocobo menu must not throw the rider off.
    bool m_sneakArmed;
    // EntityLivingBase.jumpMovementFactor as ChocoCraft leaves it (air/water factor)
    float m_jumpMoveFactor;
    int_t m_timeUntilHunger;
};
