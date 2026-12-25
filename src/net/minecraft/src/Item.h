#pragma once

#include <string>
#include <vector>
#include "java/Random.h"
#include "AttributeModifier.h"
#include "EnumAction.h"
#include "EnumRarity.h"

class ItemStack;
class EntityPlayer;
class World;
class EntityLivingBase;
class EntityLiving;
class Entity;
class Block;
class NBTTagCompound;
class MovingObjectPosition;
class CreativeTabs;

class Item {
public:
    Item(int id);
    virtual ~Item() = default;

    virtual Item* setIconIndex(int icon);
    virtual Item* setMaxStackSize(int size);
    virtual Item* setIconCoord(int x, int y);
    virtual int getIconFromDamage(int damage);
    // Virtual for Mojang 1.16.5 item model overrides (crossbow pull/charged).
    virtual int getIconIndex(ItemStack* itemstack);
    virtual bool onItemUse(ItemStack* itemstack, EntityPlayer* entityplayer, World* world, int i, int j, int k, int l);
    virtual float getStrVsBlock(ItemStack* itemstack, Block* block);
    virtual ItemStack* onItemRightClick(ItemStack* itemstack, World* world, EntityPlayer* entityplayer);
    virtual ItemStack* onFoodEaten(ItemStack* itemstack, World* world, EntityPlayer* entityplayer);
    virtual EnumAction getItemUseAction(ItemStack* itemstack);
    virtual int getMaxItemUseDuration(ItemStack* itemstack);
    virtual void onPlayerStoppedUsing(ItemStack* itemstack, World* world, EntityPlayer* entityplayer, int timeLeft);
    // from Mojang 1.16.5 Item.onUseTick (called every tick with the remaining
    // use ticks) and Item.useOnRelease (the use never completes by itself; only
    // the crossbow). 1.5.2 items: nothing, false.
    virtual void onUsingItemTick(ItemStack*, World*, EntityPlayer*, int) {}
    virtual bool useOnRelease(ItemStack*) { return false; }
    int getItemStackLimit();
    virtual int getMetadata(int damage);
    virtual int getPlacedBlockMetadata(int damage);
    bool getHasSubtypes();
    Item* setHasSubtypes(bool flag);
    int getMaxDamage();
    Item* setMaxDamage(int damage);
    bool isDamageable();
    bool isDamagable();
    virtual bool hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1);
    virtual bool onBlockDestroyed(ItemStack* itemstack, int i, int j, int k, int l, EntityLivingBase* entityliving);
    virtual int getDamageVsEntity(Entity* entity);
    virtual bool canHarvestBlock(Block* block);
    virtual void useItemOnEntity(ItemStack* itemstack, EntityLivingBase* entityliving);
    virtual void saddleEntity(ItemStack* itemstack, EntityLivingBase* entityliving);
    // Java 1.6.4 Item.getItemAttributeModifiers: weapon/tool attackDamage modifiers.
    virtual AttributeModifierList getItemAttributeModifiers() const;

    static const AttributeUuid field_111210_e;
    Item* setFull3D();
    virtual bool isFull3D();
    virtual bool shouldRotateAroundWhenRendering();
    Item* setItemName(const char* name);
    virtual std::string getItemName();
    virtual std::string getItemNameIS(ItemStack* itemstack);
    virtual std::string getLocalItemName(ItemStack* itemstack);
    virtual std::string getItemDisplayName(ItemStack* itemstack);
    virtual bool getIsRepairable(ItemStack* stack1, ItemStack* stack2);
    virtual void addInformation(ItemStack* itemstack, std::vector<std::string>& information);
    Item* setContainerItem(Item* item);
    Item* getContainerItem();
    virtual bool doesContainerItemLeaveCraftingGrid(ItemStack* itemstack);
    bool hasContainerItem();
    std::string getStatName();
    virtual int getColorFromDamage(int damage);
    virtual int getColorFromDamage(int damage, int renderPass);
    virtual int getColorFromItemStack(ItemStack* itemstack, int renderPass);
    virtual void onUpdate(ItemStack* itemstack, World* world, Entity* entity, int i, bool flag);
    virtual void onCreated(ItemStack* itemstack, World* world, EntityPlayer* entityplayer);
    virtual bool hasEffect(ItemStack* itemstack);
    virtual const EnumRarity& getRarity(ItemStack* itemstack);
    virtual bool isItemTool(ItemStack* itemstack);
    virtual int getItemEnchantability();
    virtual bool func_46056_k();
    virtual bool getShareTag() { return true; }
    Item* setPotionEffect(const std::string& effect);
    const std::string& getPotionEffect() const;
    bool isPotionIngredient() const;
    // Java 1.7.10 Item.getPotionEffect(ItemStack) / isPotionIngredient(ItemStack): the brewing
    // effect can depend on metadata (only the pufferfish, ItemFishFood, uses that).
    virtual std::string getPotionEffectFor(ItemStack *stack) const { (void)stack; return potionEffect; }
    bool isPotionIngredientFor(ItemStack *stack) const { return !getPotionEffectFor(stack).empty(); }
    virtual bool func_46058_c();
    virtual int func_46057_a(int damage, int renderPass);
    virtual const char *getCustomIconTexture() const { return nullptr; }
    virtual const char *getTextureFile() const { return textureFile; }
    Item *setTextureFile(const char *file) { textureFile = file; return this; }

    CreativeTabs *tabToDisplayOn = nullptr;
    const char *textureFile = "/gui/items.png";
    Item *setCreativeTab(CreativeTabs *tab);
    virtual CreativeTabs *getCreativeTab() const;
    virtual void getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list);

    static void initItems();
    static void cleanup();

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
    static constexpr int ITEM_LIST_SIZE = 4096;
#else
    static constexpr int ITEM_LIST_SIZE = 32000;
#endif
    static Item* itemsList[ITEM_LIST_SIZE];
    static Random itemRand;

    static Item* shovelSteel;
    static Item* pickaxeSteel;
    static Item* axeSteel;
    static Item* flintAndSteel;
    static Item* appleRed;
    static Item* bow;
    static Item* arrow;
    static Item* coal;
    static Item* diamond;
    static Item* ingotIron;
    static Item* ingotGold;
    static Item* swordSteel;
    static Item* swordWood;
    static Item* shovelWood;
    static Item* pickaxeWood;
    static Item* axeWood;
    static Item* swordStone;
    static Item* shovelStone;
    static Item* pickaxeStone;
    static Item* axeStone;
    static Item* swordDiamond;
    static Item* shovelDiamond;
    static Item* pickaxeDiamond;
    static Item* axeDiamond;
    static Item* stick;
    static Item* bowlEmpty;
    static Item* bowlSoup;
    static Item* swordGold;
    static Item* shovelGold;
    static Item* pickaxeGold;
    static Item* axeGold;
    static Item* silk;
    static Item* feather;
    static Item* gunpowder;
    static Item* hoeWood;
    static Item* hoeStone;
    static Item* hoeSteel;
    static Item* hoeDiamond;
    static Item* hoeGold;
    static Item* seeds;
    static Item* wheat;
    static Item* bread;
    static Item* helmetLeather;
    static Item* plateLeather;
    static Item* legsLeather;
    static Item* bootsLeather;
    static Item* helmetChain;
    static Item* plateChain;
    static Item* legsChain;
    static Item* bootsChain;
    static Item* helmetSteel;
    static Item* plateSteel;
    static Item* legsSteel;
    static Item* bootsSteel;
    static Item* helmetDiamond;
    static Item* plateDiamond;
    static Item* legsDiamond;
    static Item* bootsDiamond;
    static Item* helmetGold;
    static Item* plateGold;
    static Item* legsGold;
    static Item* bootsGold;
    static Item* flint;
    static Item* porkRaw;
    static Item* porkCooked;
    static Item* painting;
    static Item* appleGold;
    static Item* sign;
    static Item* doorWood;
    static Item* bucketEmpty;
    static Item* bucketWater;
    static Item* bucketLava;
    static Item* minecartEmpty;
    static Item* saddle;
    static Item* doorSteel;
    static Item* redstone;
    static Item* snowball;
    static Item* boat;
    static Item* leather;
    static Item* bucketMilk;
    static Item* brick;
    static Item* clay;
    static Item* reed;
    static Item* paper;
    static Item* book;
    static Item* writableBook;
    static Item* writtenBook;
    static Item* enchantedBook;
    static Item* emptyMap;
    static Item* carrotOnAStick;
    static Item* itemFrame;
    static Item* slimeBall;
    static Item* minecartCrate;
    static Item* minecartPowered;
    static Item* egg;
    static Item* compass;
    static Item* fishingRod;
    static Item* pocketSundial;
    static Item* lightStoneDust;
    static Item* fishRaw;
    static Item* fishCooked;
    static Item* dyePowder;
    static Item* bone;
    static Item* sugar;
    static Item* cake;
    static Item* bed;
    static Item* redstoneRepeater;
    static Item* cookie;
    static Item* mapItem;
    static inline Item*& map = mapItem;
    static Item* shears;
    static Item* melon;
    static Item* pumpkinSeeds;
    static Item* melonSeeds;
    static Item* netherStalkSeeds;
    static Item* beefRaw;
    static Item* beefCooked;
    static Item* chickenRaw;
    static Item* chickenCooked;
    static Item* rottenFlesh;
    static Item* enderPearl;
    static Item* blazeRod;
    static Item* ghastTear;
    static Item* goldNugget;
    static Item* potion;
    static Item* glassBottle;
    static Item* spiderEye;
    static Item* fermentedSpiderEye;
    static Item* blazePowder;
    static Item* magmaCream;
    static Item* brewingStand;
    static Item* cauldron;
    static Item* eyeOfEnder;
    static Item* speckledMelon;
    static Item* monsterPlacer;
    static Item* expBottle;
    static Item* fireballCharge;
    static Item* emerald;
    static Item* carrot;
    static Item* potato;
    static Item* bakedPotato;
    static Item* poisonousPotato;
    static Item* goldenCarrot;
    static Item* pumpkinPie;
    static Item* firework;
    static Item* fireworkCharge;
    static Item* netherrackBrick;
    static Item* netherQuartz;
    static Item* flowerPot;
    static Item* skull;
    static Item* netherStar;
    static Item* minecartTnt;
    static Item* comparator;
    static Item* minecartHopper;
    // Vagoneta con generador (id 422, Java 1.5.2). Lleva un spawner que
    // arranca con pigzombie y se cambia con huevos de generar. Solo mapas de
    // aventura; sin receta, solo /give o bloque de comandos.
    static Item* minecartMobSpawner;
    static Item* minecartCommandBlock; // Java 1.7.10 command_block_minecart (422)
    static Item* record13;
    static Item* recordCat;
    static Item* recordBlocks;
    static Item* recordChirp;
    static Item* recordFar;
    static Item* recordMall;
    static Item* recordMellohi;
    static Item* recordStal;
    static Item* recordStrad;
    static Item* recordWard;
    static Item* record11;
    // Java 1.5.2 Item.java:203 - 12th music disc ("wait", shiftedIndex 2267).
    static Item* recordWait;
    // Java 1.6.4 Item.java:309-323 - horse armour (ids 417/418/419, stack of 1,
    // misc tab). Only worn by EntityHorse (IHorse::func_110211_v); not craftable
    // in 1.6.4, it comes from dungeon/temple chests.
    static Item* horseArmorIron;
    static Item* horseArmorGold;
    static Item* horseArmorDiamond;
    static Item* leash;   // Java 1.6.4 id 420
    static Item* nameTag; // Java 1.6.4 id 421
    // Cells of gui/items.png that 1.5.2 left empty, filled with the 1.6.4 icons
    // by scripts/port164/add_horse_assets.py (also kept by downloaded packs:
    // TexDlTables::kNew152Items).
    static constexpr int HORSE_ARMOR_IRON_ICON = 192;
    static constexpr int HORSE_ARMOR_GOLD_ICON = 193;
    static constexpr int HORSE_ARMOR_DIAMOND_ICON = 194;
    // Java 1.6.4 lead / name_tag icons, in cells the 1.5.2 items.png left empty.
    static constexpr int LEASH_ICON = 195;
    static constexpr int NAME_TAG_ICON = 196;

    union
    {
        int shiftedIndex;
        int itemID;
    };

protected:
    int maxStackSize;
    int maxDamage;
    int iconIndex = 0;
    bool bFull3D;
    bool hasSubtypes;
    Item* containerItem;
    const char* itemName = nullptr;
    std::string potionEffect;

    MovingObjectPosition* getMovingObjectPositionFromPlayer(World* world, EntityPlayer* player, bool includeLiquids);
};
