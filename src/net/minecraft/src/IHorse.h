#pragma once

class Entity;

// What ModelHorse, RenderHorse, ContainerHorseInventory and
// GuiScreenHorseInventory read from a horse (Java 1.6.4 EntityHorse).
//
// Why an interface and not EntityHorse itself: the 1.6.4 port was split in two
// (buzon-xbox 204). The model, renderer, textures, items, sounds and the
// inventory screens came first, while EntityHorse waits for the
// EntityLivingBase + attributes refactor (phase 1). EntityHorse (part B) only
// has to inherit this and return its own data watcher values:
//
//   class EntityHorse : public EntityAnimal, public IInvBasic, public IHorse
//
// Method names are the Java 1.6.4 MCP ones, so the Java code ports line by line.
// The obfuscated ones keep their func_ name and say what they are.
class IHorse
{
public:
    virtual ~IHorse() = default;

    // Java 1.6.4 data watcher 19: 0 horse, 1 donkey, 2 mule, 3 zombie, 4 skeleton.
    virtual int getHorseType() = 0;
    // Data watcher 20: low byte = coat colour (0..6), next byte = markings (0..4).
    virtual int getHorseVariant() = 0;
    virtual bool isAdultHorse() = 0;
    virtual bool isTame() = 0;
    virtual bool isHorseSaddled() = 0;
    // Donkeys and mules with a chest on (the 15 slot inventory).
    virtual bool isChested() = 0;
    // func_110241_cb: data watcher 22, armour worn: 0 none, 1 iron, 2 gold, 3 diamond.
    virtual int func_110241_cb() = 0;
    // getHorseSize: 0.5..1, grows with the age of a foal.
    virtual float getHorseSize() = 0;
    // Partial-tick interpolated animation amounts, 0..1 (Java prev + (cur - prev) * f).
    virtual float getGrassEatingAmount(float partialTicks) = 0;
    virtual float getRearingAmount(float partialTicks) = 0;
    // func_110201_q: how open the mouth is.
    virtual float func_110201_q(float partialTicks) = 0;
    // field_110278_bp != 0: the tail is wagging (ModelHorse swings it).
    virtual bool isTailWagging() = 0;

    // func_110259_cr: only plain horses (type 0) wear armour.
    bool func_110259_cr() { return getHorseType() == 0; }
    // func_110229_cs: donkeys and mules can carry a chest.
    bool func_110229_cs() { int t = getHorseType(); return t == 1 || t == 2; }
    // func_110239_cn: Java builds a layered texture (coat + markings + armour)
    // for horses and for anything wearing armour; the rest use one plain PNG.
    bool func_110239_cn() { return getHorseType() == 0 || func_110241_cb() > 0; }

    // The horse behind an Entity, or nullptr. Until part B there is no class
    // that implements this, so every call returns nullptr and the callers
    // draw/do nothing instead of crashing.
    static IHorse *from(Entity *entity);

    // Java 1.6.4 EntityHorse.func_110211_v: is this item id a horse armour.
    static bool func_110211_v(int itemId);
    // Java 1.6.4 EntityHorse.getHorseArmorIndex: armour index of an item id
    // (0 none, 1 iron, 2 gold, 3 diamond), what func_110241_cb stores.
    static int getHorseArmorIndex(int itemId);
    // Java 1.6.4 EntityHorse.armorValues: armour points per armour index.
    static int armorValue(int armorIndex);
};
