#include "ItemShield.h"

#include "Block.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "ModelBase.h"
#include "ModelRenderer.h"
#include "NewFeature1165Items.h"
#include "NewFeatures.h"
#include "RenderEngine.h"
#include "platform/RenderAPI.h"

namespace
{
// from Mojang 1.16.5 ShieldModel (64x64): plate (-6,-11,-2, 12x22x1) at (0,0)
// and handle (-1,-3,-1, 2x6x6) at (26,0).
class ModelShield : public ModelBase
{
public:
    ModelRenderer *plate;
    ModelRenderer *handle;

    ModelShield()
    {
        textureWidth = 64;
        textureHeight = 64;
        plate = new ModelRenderer(this, 0, 0);
        plate->setTextureSize(64, 64);
        plate->addBox(-6.0f, -11.0f, -2.0f, 12, 22, 1, 0.0f);
        handle = new ModelRenderer(this, 26, 0);
        handle->setTextureSize(64, 64);
        handle->addBox(-1.0f, -3.0f, -1.0f, 2, 6, 6, 0.0f);
    }

    ~ModelShield() override
    {
        delete plate;
        delete handle;
    }

    void renderShield(float scale)
    {
        handle->render(scale);
        plate->render(scale);
    }
};

// Keys of the NewFeatures planks blocks (NewFeaturesData.h) for ItemTags.PLANKS.
const char *const kNewFeaturePlankKeys[] = {
    "crimson_planks", "warped_planks", "mangrove_planks", "cherry_planks",
    "bamboo_planks",  "acacia_planks", "dark_oak_planks", "pale_oak_planks",
    "poplar_planks",
};
}

// from Mojang 1.16.5 assets/minecraft/models/item/shield.json
const ItemTransform1165 ItemShield::kFirstPersonRight = {
    0.0f, 180.0f, 5.0f, -10.0f / 16.0f, 2.0f / 16.0f, -10.0f / 16.0f, 1.25f};
const ItemTransform1165 ItemShield::kFirstPersonLeft = {
    0.0f, 180.0f, 5.0f, 10.0f / 16.0f, 0.0f / 16.0f, -10.0f / 16.0f, 1.25f};
const ItemTransform1165 ItemShield::kThirdPersonRight = {
    0.0f, 90.0f, 0.0f, 10.0f / 16.0f, 6.0f / 16.0f, -4.0f / 16.0f, 1.0f};
const ItemTransform1165 ItemShield::kThirdPersonLeft = {
    0.0f, 90.0f, 0.0f, 10.0f / 16.0f, 6.0f / 16.0f, 12.0f / 16.0f, 1.0f};
const ItemTransform1165 ItemShield::kGui = {
    15.0f, -25.0f, -5.0f, 2.0f / 16.0f, 3.0f / 16.0f, 0.0f, 0.65f};
const ItemTransform1165 ItemShield::kGround = {
    0.0f, 0.0f, 0.0f, 4.0f / 16.0f, 4.0f / 16.0f, 2.0f / 16.0f, 0.25f};
const ItemTransform1165 ItemShield::kFixed = {
    0.0f, 180.0f, 0.0f, -2.0f / 16.0f, 4.0f / 16.0f, -5.0f / 16.0f, 0.5f};

// from Mojang 1.16.5 assets/minecraft/models/item/shield_blocking.json
const ItemTransform1165 ItemShield::kFirstPersonRightBlocking = {
    0.0f, 180.0f, -5.0f, -15.0f / 16.0f, 5.0f / 16.0f, -11.0f / 16.0f, 1.25f};
const ItemTransform1165 ItemShield::kFirstPersonLeftBlocking = {
    0.0f, 180.0f, -5.0f, 5.0f / 16.0f, 5.0f / 16.0f, -11.0f / 16.0f, 1.25f};
const ItemTransform1165 ItemShield::kThirdPersonRightBlocking = {
    45.0f, 135.0f, 0.0f, 3.51f / 16.0f, 11.0f / 16.0f, -2.0f / 16.0f, 1.0f};
const ItemTransform1165 ItemShield::kThirdPersonLeftBlocking = {
    45.0f, 135.0f, 0.0f, 13.51f / 16.0f, 3.0f / 16.0f, 5.0f / 16.0f, 1.0f};

ItemShield::ItemShield(int id) : Item(id)
{
    // from Mojang 1.16.5 Items.SHIELD: stacksTo(1), durability(336).
    maxStackSize = 1;
    setMaxDamage(336);
    // Wooden splinter icon in /gui/items.png for EntityBreakingFX ("iconcrack_")
    // when the shield breaks; the item itself renders via ModelShield.
    setIconCoord(5, 3);
}

EnumAction ItemShield::getItemUseAction(ItemStack *)
{
    return EnumAction::block;
}

int ItemShield::getMaxItemUseDuration(ItemStack *)
{
    // from Mojang 1.16.5 ShieldItem.getUseDuration.
    return 72000;
}

ItemStack *ItemShield::onItemRightClick(ItemStack *itemstack, World *, EntityPlayer *player)
{
    // from Mojang 1.16.5 ShieldItem.use + ItemCooldowns check (Minecraft.startUseItem).
    if (player != nullptr && !player->isShieldOnCooldown())
        player->setItemInUse(itemstack, getMaxItemUseDuration(itemstack));
    return itemstack;
}

bool ItemShield::isPlanksBlockId(int blockId)
{
    if (Block::planks != nullptr && blockId == Block::planks->blockID)
        return true;
    for (const char *key : kNewFeaturePlankKeys)
    {
        Block *plank = NewFeatures::findBlockByKey(key);
        if (plank != nullptr && blockId == plank->blockID)
            return true;
    }
    return false;
}

bool ItemShield::getIsRepairable(ItemStack *stack1, ItemStack *stack2)
{
    // from Mojang 1.16.5 ShieldItem.isValidRepairItem: ItemTags.PLANKS.
    if (stack2 != nullptr && isPlanksBlockId(stack2->itemID))
        return true;
    return Item::getIsRepairable(stack1, stack2);
}

bool ItemShield::isShield(const ItemStack *itemstack)
{
    return itemstack != nullptr && Mojang1165Items::shield != nullptr &&
           itemstack->itemID == Mojang1165Items::shield->shiftedIndex;
}

void ItemShield::renderModel(RenderEngine *renderEngine, const ItemTransform1165 &display, bool leftHand)
{
    // Lazy-allocated once so worlds without shields pay nothing and teardown
    // never touches a closed graphics device at process exit.
    static ModelShield *s_model = nullptr;
    if (s_model == nullptr)
        s_model = new ModelShield();

    const int shieldTex = NewFeatures::entityTextureId(NewFeatures::ENTITY_SHIELD);
    if (shieldTex > 0)
        renderBindTexture(shieldTex);
    else if (renderEngine != nullptr)
        renderBindTexture(renderEngine->getTexture("/terrain.png"));

    renderPushMatrix();
    // from Mojang 1.16.5 ItemTransform.apply(leftHand, pose): left hand negates
    // tx, rotY and rotZ; rotation order is X, Y, Z (Quaternion(x, y, z, true)).
    const float sign = leftHand ? -1.0f : 1.0f;
    renderTranslate(sign * display.tx, display.ty, display.tz);
    renderRotate(display.rotX, 1.0f, 0.0f, 0.0f);
    renderRotate(sign * display.rotY, 0.0f, 1.0f, 0.0f);
    renderRotate(sign * display.rotZ, 0.0f, 0.0f, 1.0f);
    renderScale(display.scale, display.scale, display.scale);
    // from Mojang 1.16.5 ItemRenderer.render + BlockEntityWithoutLevelRenderer.renderByItem:
    // center offset (-0.5,-0.5,-0.5) followed by scale(1,-1,-1) (preserves winding).
    renderTranslate(-0.5f, -0.5f, -0.5f);
    renderScale(1.0f, -1.0f, -1.0f);
    s_model->renderShield(0.0625f);
    renderPopMatrix();
}
