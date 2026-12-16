#include "RenderPlayer.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "ItemCrossbow.h"
#include "ItemRenderer.h"
#include "ItemShield.h"
#include "ModelBiped.h"
#include "ModelPlayer.h"
#include "RenderEngine.h"
#include "skin/SkinManager.h"
#include "ItemStack.h"
#include "Item.h"
#include "ItemArmor.h"
#include "Block.h"
#include "RenderBlocks.h"
#include "RenderManager.h"
#include "ItemRenderer.h"
#include "EntityLivingBase.h"
#include "Entity.h"
#include "EnumAction.h"
#include "FontRenderer.h"
#include "Tessellator.h"
#include "World.h"
#include "scoreboard/Score.h"
#include "scoreboard/ScoreObjective.h"
#include "scoreboard/ScorePlayerTeam.h"
#include "scoreboard/Scoreboard.h"
#include "client/Minecraft.h"
#include "platform/RenderAPI.h"


#include "InventoryPlayer.h"
#include "NewFeatures.h"
#include "ModelRenderer.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "TileEntitySkullRenderer.h"

RenderPlayer::RenderPlayer() : RenderLiving(new ModelBiped(0.0f), 0.5f) {
    modelBipedMain = (ModelBiped*)mainModel;
    modelClassic = modelBipedMain;
    modelPlayerWide = new ModelPlayer(0.0f, false);
    modelPlayerSlim = new ModelPlayer(0.0f, true);
    modelArmorChestplate = new ModelBiped(1.0f);
    modelArmor = new ModelBiped(0.5f);
    field_208_f = 0;
}

RenderPlayer::~RenderPlayer()
{
    // RenderLiving deletes mainModel: make sure it is the classic one.
    mainModel = modelClassic;
    modelBipedMain = modelClassic;
    delete modelPlayerWide;
    delete modelPlayerSlim;
    modelPlayerWide = nullptr;
    modelPlayerSlim = nullptr;
    delete modelArmorChestplate;
    delete modelArmor;
    modelArmorChestplate = nullptr;
    modelArmor = nullptr;
    renderPassModel = nullptr;
}

int RenderPlayer::setArmorModel(EntityPlayer* entityPlayer, int i, float)
{
    if (entityPlayer == nullptr || entityPlayer->inventory == nullptr || i < 0 || i > 3)
        return -1;
    ItemStack* stack = entityPlayer->inventory->armorItemInSlot(3 - i);
    if (stack == nullptr)
        return -1;
    ItemArmor* armor = dynamic_cast<ItemArmor*>(stack->getItem());
    if (armor == nullptr)
        return -1;

    static const char* const armorFilenamePrefix[] = {"cloth", "chain", "iron", "diamond", "gold"};
    if (const char* custom = armor->getCustomArmorTexture(i != 2 ? 1 : 2))
    {
        loadTexture(custom);
    }
    else if (armor->renderIndex >= 5)
    {
        // From erluza 997144c6: copper (5) and netherite (6) worn armor textures.
        const int texture = NewFeatures::armorTextureForRenderIndex(armor->renderIndex, i == 2);
        if (texture <= 0)
            return -1;
        renderBindTexture(texture);
    }
    else
    {
        if (armor->renderIndex < 0 || armor->renderIndex >= 5)
            return -1;
        std::string texture = std::string("/armor/") + armorFilenamePrefix[armor->renderIndex] + "_" + (i != 2 ? "1" : "2") + ".png";
        loadTexture(texture);
    }

    ModelBiped* model = i != 2 ? modelArmorChestplate : modelArmor;
    model->bipedHead->showModel = i == 0;
    model->bipedHeadwear->showModel = i == 0;
    model->bipedBody->showModel = i == 1 || i == 2;
    model->bipedRightArm->showModel = i == 1;
    model->bipedLeftArm->showModel = i == 1;
    model->bipedRightLeg->showModel = i == 2 || i == 3;
    model->bipedLeftLeg->showModel = i == 2 || i == 3;
    model->onGround = mainModel->onGround;
    model->isRiding = mainModel->isRiding;
    model->isChild = mainModel->isChild;
    setRenderPassModel(model);
    if (armor->material == EnumArmorMaterial::CLOTH)
    {
        const int color = armor->getColor(stack);
        const float r = static_cast<float>((color >> 16) & 255) / 255.0f;
        const float g = static_cast<float>((color >> 8) & 255) / 255.0f;
        const float b = static_cast<float>(color & 255) / 255.0f;
        renderColor3f(r, g, b);
        return stack->isItemEnchanted() ? 31 : 16;
    }
    renderColor3f(1.0f, 1.0f, 1.0f);
    return stack->isItemEnchanted() ? 15 : 1;
}

int RenderPlayer::shouldRenderPass(EntityLivingBase* entityLiving, int i, float f)
{
    return setArmorModel(static_cast<EntityPlayer*>(entityLiving), i, f);
}

void RenderPlayer::renderArmorOverlay(EntityLivingBase* entityLiving, int i, float)
{
    EntityPlayer* entityPlayer = static_cast<EntityPlayer*>(entityLiving);
    if (entityPlayer == nullptr || entityPlayer->inventory == nullptr || i < 0 || i > 3)
        return;
    ItemStack* stack = entityPlayer->inventory->armorItemInSlot(3 - i);
    if (stack == nullptr)
        return;
    ItemArmor* armor = dynamic_cast<ItemArmor*>(stack->getItem());
    if (armor == nullptr || armor->material != EnumArmorMaterial::CLOTH)
        return;
    std::string overlayTex = std::string("/armor/cloth_") + (i != 2 ? "1" : "2") + "_b.png";
    loadTexture(overlayTex);
    renderColor3f(1.0f, 1.0f, 1.0f);
}

ModelBiped* RenderPlayer::selectSkinModel(EntityPlayer* entityPlayer)
{
    if (entityPlayer == nullptr || renderManager == nullptr || renderManager->renderEngine == nullptr)
        return modelClassic;
    RenderEngine* re = renderManager->renderEngine;
    const char* tex = entityPlayer->getEntityTexture();
    skinPathScratch.assign(tex != nullptr ? tex : ""); // reuses its buffer, no per-frame allocation
    // The same texture RenderLiving binds for this player.
    const int_t texId = re->getTextureForDownloadableImage(entityPlayer->skinUrl, skinPathScratch);
    int_t w = 0, h = 0;
    if (texId < 0 || !re->getTextureDimensions(texId, &w, &h) || w <= 0 || w != h)
        return modelClassic; // 64x32 skin (or still loading): classic ModelBiped
    if (!entityPlayer->skinUrl.empty() && texId != re->getTexture(skinPathScratch))
        return modelPlayerWide; // downloaded skin URL image
    return SkinManager::isSlimSkinTexture(skinPathScratch) ? modelPlayerSlim : modelPlayerWide;
}

void RenderPlayer::renderPlayer(EntityPlayer* entityPlayer, double d, double d1, double d2, float f, float f1) {
    modelBipedMain = selectSkinModel(entityPlayer);
    mainModel = modelBipedMain;
    ItemStack* itemStack = entityPlayer->inventory->getCurrentItem();
    int heldItemRight = itemStack != nullptr ? 1 : 0;
    bool aimedBow = false;
    const bool usingMain = itemStack != nullptr && entityPlayer->getItemInUse() == itemStack &&
                           !entityPlayer->isUsingOffhand() && entityPlayer->getItemInUseCount() > 0;
    if (usingMain) {
        EnumAction action = itemStack->getItemUseAction();
        if (ItemShield::isShield(itemStack)) {
            heldItemRight = 4;
        } else if (action == EnumAction::block) {
            heldItemRight = 3;
        } else if (action == EnumAction::bow) {
            aimedBow = true;
        }
    }
    // from Mojang 1.16.5 PlayerRenderer.getArmPose: CROSSBOW_CHARGE while
    // loading, CROSSBOW_HOLD for a charged crossbow when not swinging.
    int crossbowPose = 0;
    bool crossbowLeft = false;
    float crossbowCharge = 0.0f;
    if (ItemCrossbow::isCrossbow(itemStack)) {
        if (usingMain) {
            crossbowPose = 1;
            const float charge = static_cast<float>(ItemCrossbow::getChargeDuration(itemStack));
            float used = static_cast<float>(entityPlayer->getItemInUseDuration());
            if (used < 0.0f) used = 0.0f;
            if (used > charge) used = charge;
            crossbowCharge = used / charge;
        } else if (!entityPlayer->isSwinging && ItemCrossbow::isCharged(itemStack)) {
            crossbowPose = 2;
        }
        if (crossbowPose != 0)
            heldItemRight = 0;
    }

    // from Mojang 1.16.5 PlayerRenderer.setModelProperties: left-arm pose for
    // the offhand item (zero work when offhandInventory is empty).
    ItemStack* offStack = entityPlayer->inventory->getOffhandItem();
    int heldItemLeft = 0;
    bool aimedBowLeft = false;
    if (offStack != nullptr) {
        heldItemLeft = 1;
        const bool mainTwoHanded = aimedBow || crossbowPose != 0;
        if (!mainTwoHanded) {
            const bool usingOff = entityPlayer->getItemInUse() == offStack &&
                                  entityPlayer->isUsingOffhand() && entityPlayer->getItemInUseCount() > 0;
            if (usingOff) {
                EnumAction offAction = offStack->getItemUseAction();
                if (ItemShield::isShield(offStack)) {
                    heldItemLeft = 4;
                } else if (offAction == EnumAction::block) {
                    heldItemLeft = 3;
                } else if (offAction == EnumAction::bow) {
                    aimedBowLeft = true;
                }
            }
            if (ItemCrossbow::isCrossbow(offStack)) {
                if (usingOff) {
                    crossbowPose = 1;
                    crossbowLeft = true;
                    const float charge = static_cast<float>(ItemCrossbow::getChargeDuration(offStack));
                    float used = static_cast<float>(entityPlayer->getItemInUseDuration());
                    if (used < 0.0f) used = 0.0f;
                    if (used > charge) used = charge;
                    crossbowCharge = used / charge;
                } else if (ItemCrossbow::isCharged(offStack)) {
                    crossbowPose = 2;
                    crossbowLeft = true;
                }
                if (crossbowPose != 0)
                    heldItemLeft = 0;
            }
        }
    }

    modelArmorChestplate->crossbowPose = modelArmor->crossbowPose = modelBipedMain->crossbowPose = crossbowPose;
    modelArmorChestplate->crossbowLeft = modelArmor->crossbowLeft = modelBipedMain->crossbowLeft = crossbowLeft;
    modelArmorChestplate->crossbowCharge = modelArmor->crossbowCharge = modelBipedMain->crossbowCharge = crossbowCharge;

    modelArmorChestplate->heldItemRight = modelArmor->heldItemRight = modelBipedMain->heldItemRight = heldItemRight;
    modelArmorChestplate->heldItemLeft = modelArmor->heldItemLeft = modelBipedMain->heldItemLeft = heldItemLeft;
    modelArmorChestplate->aimedBow = modelArmor->aimedBow = modelBipedMain->aimedBow = aimedBow;
    modelArmorChestplate->aimedBowLeft = modelArmor->aimedBowLeft = modelBipedMain->aimedBowLeft = aimedBowLeft;
    // No crouched torso on a mount (1.7.10 sneaking dismounts; here L3 is "go down" in flight).
    modelArmorChestplate->isSneak = modelArmor->isSneak = modelBipedMain->isSneak =
        entityPlayer->isSneaking() && entityPlayer->ridingEntity == nullptr;
    double renderY = d1 - static_cast<double>(entityPlayer->yOffset);
    if (entityPlayer->isSneaking() && dynamic_cast<EntityPlayerSP*>(entityPlayer) == nullptr) {
        renderY -= 0.125;
    }

    RenderLiving::doRenderLiving(entityPlayer, d, renderY, d2, f, f1);

    modelArmorChestplate->aimedBow = modelArmor->aimedBow = modelBipedMain->aimedBow = false;
    modelArmorChestplate->aimedBowLeft = modelArmor->aimedBowLeft = modelBipedMain->aimedBowLeft = false;
    modelArmorChestplate->isSneak = modelArmor->isSneak = modelBipedMain->isSneak = false;
    modelArmorChestplate->heldItemRight = modelArmor->heldItemRight = modelBipedMain->heldItemRight = 0;
    modelArmorChestplate->heldItemLeft = modelArmor->heldItemLeft = modelBipedMain->heldItemLeft = 0;
    modelArmorChestplate->crossbowPose = modelArmor->crossbowPose = modelBipedMain->crossbowPose = 0;
    modelArmorChestplate->crossbowLeft = modelArmor->crossbowLeft = modelBipedMain->crossbowLeft = false;
    modelBipedMain = modelClassic;
    mainModel = modelClassic;
}

void RenderPlayer::drawFirstPersonHand(EntityPlayer* player)
{
	ModelBiped* model = player != nullptr ? selectSkinModel(player) : modelClassic;
	model->onGround = 0.0f;
	// The model keeps the flags of the last third-person render: while riding,
	// isRiding would tilt the first-person arm 36 degrees and break it in two.
	const bool wasRiding = model->isRiding;
	model->isRiding = false;
	model->isSneak = false;
	model->heldItemRight = 0;
	model->heldItemLeft = 0;
	model->aimedBow = false;
	model->aimedBowLeft = false;
	model->crossbowPose = 0;
	model->crossbowLeft = false;
	model->setRotationAngles(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0625f);
	model->isRiding = wasRiding;
	if (model != modelClassic)
		static_cast<ModelPlayer*>(model)->renderRightArm(0.0625f);
	else
	{
		model->bipedRightArm->render(0.0625f);
		// Draw 4J LCE custom right-arm boxes (Halo Doctor Halsey, Kat, Drone)
		// in first person too; otherwise their first-person hand is invisible.
		if (player != nullptr)
			SkinManager::renderLceSkinBoxes(skinPathScratch, model, 0.0625f, true);
	}
}

void RenderPlayer::doRenderLiving(EntityLivingBase* entityLiving, double d, double d1, double d2, float f, float f1) {
    renderPlayer((EntityPlayer*)entityLiving, d, d1, d2, f, f1);
}

void RenderPlayer::doRender(Entity* entity, double d, double d1, double d2, float f, float f1) {
    renderPlayer((EntityPlayer*)entity, d, d1, d2, f, f1);
}

void RenderPlayer::renderName(EntityPlayer* entityPlayer, double d, double d1, double d2) {
    // livingPlayer is still null on the first frame in a world, when the HUD
    // animated character is drawn before the world (crash 23-11 on console).
    if (!Minecraft::isGuiEnabled() || entityPlayer == nullptr || renderManager->livingPlayer == nullptr ||
        entityPlayer == renderManager->livingPlayer) {
        return;
    }

    float distance = entityPlayer->getDistanceToEntity(renderManager->livingPlayer);
    float maxDistance = entityPlayer->isSneaking() ? 32.0f : 64.0f;
    if (distance >= maxDistance) {
        return;
    }

    Scoreboard *board = (entityPlayer->worldObj != nullptr) ? entityPlayer->worldObj->getScoreboard() : nullptr;
    ScorePlayerTeam *team = (board != nullptr) ? board->getPlayersTeam(entityPlayer->username) : nullptr;
    const std::string name = ScorePlayerTeam::formatPlayerName(team, entityPlayer->username);
    if (!entityPlayer->isSneaking()) {
        double labelY = entityPlayer->isPlayerSleeping() ? d1 - 1.5 : d1;
        if (distance < 10.0f && board != nullptr) {
            ScoreObjective *belowObj = board->getObjectiveInDisplaySlot(Scoreboard::DISPLAY_SLOT_BELOW_NAME);
            if (belowObj != nullptr) {
                Score *score = board->getValueFromObjective(entityPlayer->username, belowObj);
                const std::string belowText = std::to_string(score->getScorePoints()) + " " + belowObj->getDisplayName();
                renderLivingLabel(entityPlayer, belowText, d, labelY, d2, 64);
                labelY += static_cast<double>(9.0f * 1.15f * 0.02666667f);
            }
        }
        renderLivingLabel(entityPlayer, name, d, labelY, d2, 64);
        return;
    }

    FontRenderer* fontRenderer = getFontRendererFromRenderManager();
    float scale = 0.01666667f * 1.6f;
    renderPushMatrix();
    renderTranslate((float)d, (float)d1 + 2.3f, (float)d2);
    renderNormal3f(0.0f, 1.0f, 0.0f);
    renderRotate(-renderManager->playerViewY, 0.0f, 1.0f, 0.0f);
    renderRotate(renderManager->playerViewX, 1.0f, 0.0f, 0.0f);
    renderScale(-scale, -scale, scale);
    renderDisable(RenderCapability::Lighting);
    renderTranslate(0.0f, 0.25f / scale, 0.0f);
    renderDepthMask(false);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    Tessellator* tessellator = &Tessellator::instance;
    renderDisable(RenderCapability::Texture2D);
    tessellator->startDrawingQuads();
    int halfWidth = fontRenderer->getStringWidth(name) / 2;
    tessellator->setColorRGBA_F(0.0f, 0.0f, 0.0f, 0.25f);
    tessellator->addVertex(-halfWidth - 1, -1.0f, 0.0f);
    tessellator->addVertex(-halfWidth - 1, 8.0f, 0.0f);
    tessellator->addVertex(halfWidth + 1, 8.0f, 0.0f);
    tessellator->addVertex(halfWidth + 1, -1.0f, 0.0f);
    tessellator->draw();
    renderEnable(RenderCapability::Texture2D);
    renderDepthMask(true);
    fontRenderer->drawString(name, -fontRenderer->getStringWidth(name) / 2, 0, 0x20ffffff);
    renderEnable(RenderCapability::Lighting);
    renderDisable(RenderCapability::Blend);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderPopMatrix();
}

void RenderPlayer::passSpecialRender(EntityLivingBase* entityLiving, double d, double d1, double d2) {
    renderName((EntityPlayer*)entityLiving, d, d1, d2);
}

void RenderPlayer::renderSpecials(EntityPlayer* entityPlayer, float f) {
    // Helmet blocks (pumpkins etc.) and 1.5.2 skulls render attached to the head.
    ItemStack* helmet = entityPlayer->inventory->armorItemInSlot(3);
    if (helmet != nullptr && helmet->getItem() != nullptr) {
        renderPushMatrix();
        modelBipedMain->bipedHead->postRender(0.0625f);
        if (helmet->getItem()->shiftedIndex < 256) {
            if (Block::blocksList[helmet->itemID] != nullptr && RenderBlocks::renderItemIn3d(Block::blocksList[helmet->itemID]->getRenderType())) {
                float scale = 0.625f;
                renderTranslate(0.0f, -0.25f, 0.0f);
                renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
                renderScale(scale, -scale, scale);
            }
            renderManager->itemRenderer->renderItem(entityPlayer, helmet);
        } else if (Item::skull != nullptr && helmet->getItem()->shiftedIndex == Item::skull->shiftedIndex &&
                   TileEntitySkullRenderer::skullRenderer != nullptr) {
            float scale = 1.0625f;
            renderScale(scale, -scale, -scale);
            std::string skullOwner;
            if (helmet->hasTagCompound() && helmet->getTagCompound()->hasKey("SkullOwner")) {
                skullOwner = helmet->getTagCompound()->getString("SkullOwner");
            }
            TileEntitySkullRenderer::skullRenderer->renderSkull(-0.5f, 0.0f, -0.5f, 1, 180.0f, helmet->getItemDamage(), skullOwner);
        }
        renderPopMatrix();
    }

    // The original special ears for the deadmau5 account.
    if (entityPlayer->username == "deadmau5" &&
        loadDownloadableImageTexture(entityPlayer->skinUrl, "")) {
        for (int i = 0; i < 2; ++i) {
            float yaw = (entityPlayer->prevRotationYaw + (entityPlayer->rotationYaw - entityPlayer->prevRotationYaw) * f)
                      - (entityPlayer->prevRenderYawOffset + (entityPlayer->renderYawOffset - entityPlayer->prevRenderYawOffset) * f);
            float pitch = entityPlayer->prevRotationPitch + (entityPlayer->rotationPitch - entityPlayer->prevRotationPitch) * f;
            renderPushMatrix();
            renderRotate(yaw, 0.0f, 1.0f, 0.0f);
            renderRotate(pitch, 1.0f, 0.0f, 0.0f);
            renderTranslate(0.375f * (float)(i * 2 - 1), 0.0f, 0.0f);
            renderTranslate(0.0f, -0.375f, 0.0f);
            renderRotate(-pitch, 1.0f, 0.0f, 0.0f);
            renderRotate(-yaw, 0.0f, 1.0f, 0.0f);
            renderScale(4.0f / 3.0f, 4.0f / 3.0f, 4.0f / 3.0f);
            modelBipedMain->renderEars(0.0625f);
            renderPopMatrix();
        }
    }

    // Cape/cloak physics from Beta 1.7.3.
    if (!entityPlayer->playerCloakUrl.empty() &&
        loadDownloadableImageTexture(entityPlayer->playerCloakUrl, "")) {
        renderPushMatrix();
        renderTranslate(0.0f, 0.0f, 0.125f);
        const float dx = static_cast<float>(
            (entityPlayer->field_20066_r + (entityPlayer->field_20063_u - entityPlayer->field_20066_r) * static_cast<double>(f))
            - (entityPlayer->prevPosX + (entityPlayer->posX - entityPlayer->prevPosX) * static_cast<double>(f)));
        const float dy = static_cast<float>(
            (entityPlayer->field_20065_s + (entityPlayer->field_20062_v - entityPlayer->field_20065_s) * static_cast<double>(f))
            - (entityPlayer->prevPosY + (entityPlayer->posY - entityPlayer->prevPosY) * static_cast<double>(f)));
        const float dz = static_cast<float>(
            (entityPlayer->field_20064_t + (entityPlayer->field_20061_w - entityPlayer->field_20064_t) * static_cast<double>(f))
            - (entityPlayer->prevPosZ + (entityPlayer->posZ - entityPlayer->prevPosZ) * static_cast<double>(f)));
        const float bodyYaw = entityPlayer->prevRenderYawOffset +
            (entityPlayer->renderYawOffset - entityPlayer->prevRenderYawOffset) * f;
        const float sinYaw = MathHelper::sin((bodyYaw * 3.1415927f) / 180.0f);
        const float negCosYaw = -MathHelper::cos((bodyYaw * 3.1415927f) / 180.0f);
        float vertical = dy * 10.0f;
        if (vertical < -6.0f) vertical = -6.0f;
        if (vertical > 32.0f) vertical = 32.0f;
        float forward = (dx * sinYaw + dz * negCosYaw) * 100.0f;
        float sideways = (dx * negCosYaw - dz * sinYaw) * 100.0f;
        if (forward < 0.0f) forward = 0.0f;
        float cameraBobbing = entityPlayer->field_775_e + (entityPlayer->field_774_f - entityPlayer->field_775_e) * f;
        vertical += MathHelper::sin((entityPlayer->prevDistanceWalkedModified +
                    (entityPlayer->distanceWalkedModified - entityPlayer->prevDistanceWalkedModified) * f) * 6.0f)
                    * 32.0f * cameraBobbing;
        if (entityPlayer->isSneaking()) vertical += 25.0f;
        renderRotate(6.0f + forward / 2.0f + vertical, 1.0f, 0.0f, 0.0f);
        renderRotate(sideways / 2.0f, 0.0f, 0.0f, 1.0f);
        renderRotate(-sideways / 2.0f, 0.0f, 1.0f, 0.0f);
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        modelBipedMain->renderCloak(0.0625f);
        renderPopMatrix();
    }

    ItemStack* held = entityPlayer->inventory->getCurrentItem();
    ItemStack fishingStick(Item::stick);
    if (held != nullptr && entityPlayer->fishEntity != nullptr) {
        held = &fishingStick;
    }
    renderHeldItem(entityPlayer, held, false);

    // from Mojang 1.16.5 ItemInHandLayer: draw the offhand item on the left arm
    // (also covers the inventory mannequin). No-op when offhand is empty.
    ItemStack* offhand = entityPlayer->inventory->getOffhandItem();
    if (offhand != nullptr) {
        renderHeldItem(entityPlayer, offhand, true);
    }
}

void RenderPlayer::renderHeldItem(EntityPlayer* entityPlayer, ItemStack* held, bool leftHand) {
    if (held == nullptr || !held->isValid()) {
        return;
    }

    Item* item = held->getItem();
    if (item == nullptr) {
        return;
    }

    const float side = leftHand ? -1.0f : 1.0f;
    const bool usingThisHand = entityPlayer->getItemInUse() == held && entityPlayer->getItemInUseCount() > 0 &&
                               (entityPlayer->isUsingOffhand() == leftHand);

    renderPushMatrix();
    (leftHand ? modelBipedMain->bipedLeftArm : modelBipedMain->bipedRightArm)->postRender(0.0625f);

    if (ItemShield::isShield(held)) {
        // from Mojang 1.16.5 ItemInHandLayer.renderArmWithItem + shield.json / shield_blocking.json.
        renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        renderTranslate(leftHand ? -0.0625f : 0.0625f, 0.125f, -0.625f);
        const ItemTransform1165& transform = usingThisHand
            ? (leftHand ? ItemShield::kThirdPersonLeftBlocking : ItemShield::kThirdPersonRightBlocking)
            : (leftHand ? ItemShield::kThirdPersonLeft : ItemShield::kThirdPersonRight);
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        ItemShield::renderModel(renderManager->renderEngine, transform, leftHand);
        renderPopMatrix();
        return;
    }

    if (ItemCrossbow::isCrossbow(held)) {
        // from Mojang 1.16.5 ItemInHandLayer.renderArmWithItem: rotate X -90,
        // Y 180, translate((left?-1:1)/16, 0.125, -0.625) and draw with crossbow.json.
        renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        renderTranslate(leftHand ? -0.0625f : 0.0625f, 0.125f, -0.625f);
        renderManager->itemRenderer->renderItem(entityPlayer, held, 0, &ItemRenderer::kCrossbowThirdPersonRight, leftHand);
        renderPopMatrix();
        return;
    }

    renderTranslate(-0.0625f * side, 0.4375f, 0.0625f);

    EnumAction action = EnumAction::none;
    if (usingThisHand) {
        action = held->getItemUseAction();
    }

    if (held->itemID >= 0 && held->itemID < 256 && Block::blocksList[held->itemID] != nullptr &&
        RenderBlocks::renderItemIn3d(Block::blocksList[held->itemID]->getRenderType())) {
        float scale = 0.5f;
        renderTranslate(0.0f, 0.1875f, -0.3125f);
        scale *= 0.75f;
        renderRotate(20.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f * side, 0.0f, 1.0f, 0.0f);
        renderScale(scale, -scale, scale);
    } else if (Item::bow != nullptr && held->itemID == Item::bow->shiftedIndex) {
        float scale = 0.625f;
        renderTranslate(0.0f, 0.125f, 0.3125f);
        renderRotate(-20.0f * side, 0.0f, 1.0f, 0.0f);
        renderScale(scale, -scale, scale);
        renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f * side, 0.0f, 1.0f, 0.0f);
    } else if (item->isFull3D()) {
        float scale = 0.625f;
        if (item->shouldRotateAroundWhenRendering()) {
            renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
            renderTranslate(0.0f, -0.125f, 0.0f);
        }
        if (usingThisHand && action == EnumAction::block) {
            renderTranslate(0.05f * side, 0.0f, -0.1f);
            renderRotate(-50.0f * side, 0.0f, 1.0f, 0.0f);
            renderRotate(-10.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(-60.0f * side, 0.0f, 0.0f, 1.0f);
        }
        renderTranslate(0.0f, 0.1875f, 0.0f);
        renderScale(scale, -scale, scale);
        renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f * side, 0.0f, 1.0f, 0.0f);
    } else {
        float scale = 0.375f;
        renderTranslate(0.25f * side, 0.1875f, -0.1875f);
        renderScale(scale, scale, scale);
        renderRotate(60.0f * side, 0.0f, 0.0f, 1.0f);
        renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(20.0f * side, 0.0f, 0.0f, 1.0f);
    }

    if (item->func_46058_c()) {
        for (int renderPass = 0; renderPass <= 1; ++renderPass) {
            int color = item->getColorFromItemStack(held, renderPass);
            float red = static_cast<float>(color >> 16 & 0xff) / 255.0f;
            float green = static_cast<float>(color >> 8 & 0xff) / 255.0f;
            float blue = static_cast<float>(color & 0xff) / 255.0f;
            renderColor4f(red, green, blue, 1.0f);
            renderManager->itemRenderer->renderItem(entityPlayer, held, renderPass, nullptr, leftHand);
        }
    } else {
        renderManager->itemRenderer->renderItem(entityPlayer, held, 0, nullptr, leftHand);
    }

    renderPopMatrix();
}

void RenderPlayer::renderModel(EntityLivingBase* entityliving, float f, float f1, float f2, float f3, float f4, float f5) {
    RenderLiving::renderModel(entityliving, f, f1, f2, f3, f4, f5);
    if (entityliving != nullptr && !entityliving->isInvisible() && modelBipedMain != nullptr)
        SkinManager::renderLceSkinBoxes(skinPathScratch, modelBipedMain, f5, false);
}

void RenderPlayer::renderEquippedItems(EntityLivingBase* entityLiving, float f) {
    renderSpecials((EntityPlayer*)entityLiving, f);
}

void RenderPlayer::translateEntity(EntityLivingBase* entityLiving, double d, double d1, double d2)
{
    EntityPlayer* player = static_cast<EntityPlayer*>(entityLiving);
    if (player->isEntityAlive() && player->isPlayerSleeping())
        RenderLiving::translateEntity(player, d + player->field_22063_x, d1 + player->field_22062_y, d2 + player->field_22061_z);
    else
        RenderLiving::translateEntity(player, d, d1, d2);
}

void RenderPlayer::rotateCorpse(EntityLivingBase* entityLiving, float f, float f1, float f2)
{
    EntityPlayer* player = static_cast<EntityPlayer*>(entityLiving);
    if (player->isEntityAlive() && player->isPlayerSleeping())
    {
        renderRotate(player->getBedOrientationInDegrees(), 0.0f, 1.0f, 0.0f);
        renderRotate(getDeathMaxRotation(player), 0.0f, 0.0f, 1.0f);
        renderRotate(270.0f, 0.0f, 1.0f, 0.0f);
    }
    else
    {
        RenderLiving::rotateCorpse(player, f, f1, f2);
    }
}

void RenderPlayer::preRenderCallback(EntityLivingBase* entityLiving, float f) {
    renderScale(0.9375f, 0.9375f, 0.9375f);
}
