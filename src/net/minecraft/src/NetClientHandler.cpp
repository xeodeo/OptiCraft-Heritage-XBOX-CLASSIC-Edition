#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "xbox/system/XboxWatchdog.h"
#include "java/System.h"
#include "NetClientHandler.h"
#include "ChatComponent.h"
#include "GameRules.h"
#include "java/Arithmetic.h"
#include <algorithm>
#include <iostream>
#include <cctype>
#include <stdexcept>
#include "java/String.h"
#include "java/JavaNetwork.h"
#include "NetHandler.h"
#include "Minecraft.h"
#include "MapStorage.h"
#include "mods/ModManager.h"
#include "NetworkManager.h"
#include "WorldClient.h"
#include "WorldHeight.h"
#include "WorldProviderSurface.h"
#include "PlayerControllerMP.h"
#include "StatList.h"
#include "StatFileWriter.h"
#include "GuiDownloadTerrain.h"
#include "EntityItem.h"
#include "EntityItemFrame.h"
#include "EntityWitherSkull.h"
#include "EntityFireworkRocket.h"
#include "EntityXPOrb.h"
#include "ItemStack.h"
#include "EntityMinecart.h"
#include "EntityFish.h"
#include "EntityArrow.h"
#include "EntitySnowball.h"
#include "EntityFireball.h"
#include "EntityEgg.h"
#include "EntityEnderPearl.h"
#include "EntityEnderEye.h"
#include "EntitySmallFireball.h"
#include "EntityPotion.h"
#include "EntityExpBottle.h"
#include "EntityEnderCrystal.h"
#include "EntityBoat.h"
#include "EntityTNTPrimed.h"
#include "EntityFallingSand.h"
#include "Block.h"
#include "Entity.h"
#include "EntityLiving.h"
#include "EntityDragon.h"
#include "EntityDragonPart.h"
#include "EntityLightningBolt.h"
#include "EntityPainting.h"
#include "EntityOtherPlayerMP.h"
#include "InventoryPlayer.h"
#include "EntityPlayer.h"
#include "FoodStats.h"
#include "EntityPlayerSP.h"
#include "EntityClientPlayerMP.h"
#include "Chunk.h"
#include "GuiConnectFailed.h"
#include "Achievement.h"
#include "AchievementList.h"
#include "GuiAchievement.h"
#include "GuiAchievements.h"
#include "GuiChat.h"
#include "GuiStats.h"
#include "RenderGlobal.h"
#include "protocol/java17/Packets17.h"
#include "EntityPickupFX.h"
#include "EntityCrit2FX.h"
#include "EffectRenderer.h"
#include "GuiIngame.h"
#include "Session.h"
#include "EntityList.h"
#include "ChunkCoordinates.h"
#include "WorldInfo.h"
#include "WorldSettings.h"
#include "WorldType.h"
#include "NewFeatures.h"
#include "Explosion.h"
#include "InventoryBasic.h"
#include "Container.h"
#include "TileEntityFurnace.h"
#include "TileEntityDispenser.h"
#include "TileEntityBrewingStand.h"
#include "MathHelper.h"
#include "Slot.h"
#include "TileEntitySign.h"
#include "TileEntity.h"
#include "TileEntityMobSpawner.h"
#include "ItemMap.h"
#include "Item.h"
#include "MapData.h"
#include "StatList.h"
#include "DataWatcher.h"
#include "PotionEffect.h"
#include "GuiPlayerInfo.h"
#include "ChunkPosition.h"
#include "AxisAlignedBB.h"
#include "GuiWinGame.h"
#include "EntityHorse.h"
#include "AnimalChest.h"
#include "EntityLeashKnot.h"
#include "EntityLivingBase.h"
#include "AttributeInstance.h"
#include "BaseAttributeMap.h"
#include "StringTranslate.h"
#include "protocol/WireCodec.h"
#include "Packet44UpdateAttributes.h"
#include "Packet133TileEditorOpen.h"

// Packets
#include "Packet0KeepAlive.h"
#include "Packet.h"
#include "Packet1Login.h"
#include "Packet21PickupSpawn.h"
#include "Packet23VehicleSpawn.h"
#include "Packet71Weather.h"
#include "Packet25EntityPainting.h"
#include "Packet26EntityExpOrb.h"
#include "Packet28EntityVelocity.h"
#include "Packet40EntityMetadata.h"
#include "Packet41EntityEffect.h"
#include "Packet42RemoveEntityEffect.h"
#include "Packet43Experience.h"
#include "Packet20NamedEntitySpawn.h"
#include "Packet34EntityTeleport.h"
#include "Packet35EntityHeadRotation.h"
#include "Packet30Entity.h"
#include "Packet29DestroyEntity.h"
#include "Packet10Flying.h"
#include "Packet13PlayerLookMove.h"
#include "Packet50PreChunk.h"
#include "Packet52MultiBlockChange.h"
#include "Packet51MapChunk.h"
#include "Packet53BlockChange.h"
#include "Packet255KickDisconnect.h"
#include "Packet22Collect.h"
#include "Packet3Chat.h"
#include "Packet18Animation.h"
#include "Packet17Sleep.h"
#include "Packet2Handshake.h"
#include "Packet24MobSpawn.h"
#include "Packet4UpdateTime.h"
#include "Packet6SpawnPosition.h"
#include "Packet39AttachEntity.h"
#include "Packet38EntityStatus.h"
#include "ProtocolTranslator340.h"
#include "Packet8UpdateHealth.h"
#include "Packet9Respawn.h"
#include "Packet60Explosion.h"
#include "Packet100OpenWindow.h"
#include "Packet103SetSlot.h"
#include "Packet106Transaction.h"
#include "Packet104WindowItems.h"
#include "Packet130UpdateSign.h"
#include "Packet105UpdateProgressbar.h"
#include "Packet5PlayerInventory.h"
#include "Packet101CloseWindow.h"
#include "Packet54PlayNoteBlock.h"
#include "Packet70Bed.h"
#include "Packet131MapData.h"
#include "Packet132TileEntityData.h"
#include "Packet250CustomPayload.h"
#include "NpcMerchant.h"
#include "MerchantRecipe.h"
#include "MerchantRecipeList.h"
#include "TileEntityBeacon.h"
#include "TileEntityHopper.h"
#include "TileEntityDropper.h"
#include "TileEntityCommandBlock.h"
#include "TileEntityFlowerPot.h"
#include "TileEntitySkull.h"
#include "EncryptionAdapter_189.h"
#include "MicrosoftAccount.h"
#include "GameSettings.h"
#include "scoreboard/Scoreboard.h"
#include "scoreboard/Score.h"
#include "scoreboard/ScoreObjective.h"
#include "scoreboard/ScoreObjectiveCriteria.h"
#include "scoreboard/ScorePlayerTeam.h"
#include "Packet16BlockItemSwitch.h"
#include "Packet55BlockDestroy.h"
#include "Packet56MapChunks.h"
#include "Packet62LevelSound.h"
#include "Packet63WorldParticles.h"
#include "Packet203AutoComplete.h"
#include "Packet204ClientInfo.h"
#include "Packet205ClientCommand.h"
#include "Packet206SetObjective.h"
#include "Packet207SetScore.h"
#include "Packet208SetDisplayObjective.h"
#include "Packet209SetPlayerTeam.h"
#include "Packet252SharedKey.h"
#include "Packet253ServerAuthData.h"
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
#include <zlib.h>
#endif
#include <sstream>
#include "Packet61DoorChange.h"
#include "Packet200Statistic.h"
#include "Packet201PlayerInfo.h"
#include "Packet202PlayerAbilities.h"

// Networking uses the platform socket implementation selected by NetworkManager.

namespace
{
// A native 1.6.4 server (protocol 78) already sends the 1.6.4 layout, so this only applies
// to connections whose wire dialect is 61: native 1.5.2 servers and every translator
// (189/340/erluza), which emit 1.5.2 metadata. Java 1.5.2 EntityLiving
// watched 5=CustomName, 6=CustomNameVisible, 8=potion colour, 9=ambient, 10=arrows;
// Java 1.6.4 EntityLivingBase/EntityLiving moved them to 10, 11, 7, 8, 9 and put the
// float health in 6. Rename the incoming ids for living entities so name tags, potion
// swirls and stuck arrows keep working; 1.5.2 never sends 7, and nothing a 1.5.2 server
// sends lands on the float health slot. Wolf (18) and boss (16) health stay where they
// were; DataWatcher converts an int/short value arriving on a float slot.
const signed char *proto61LivingMetadataRemap(Entity *entity)
{
    static const signed char kRemap[32] = {
        0, 1, 2, 3, 4, 10, 11, -1, 7, 8, 9, -1, 12, 13, 14, 15,
        16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31};
    if (Packet::isWire78())
        return nullptr;
    // A translator that delivers horses (Packet::hasHorseWire) writes their metadata in the
    // 1.6.4 layout (health float in 6, name in 10/11): 1.5.2 had no horse to imitate.
    if (Packet::hasHorseWire() && dynamic_cast<EntityHorse *>(entity) != nullptr)
        return nullptr;
    return entity != nullptr && entity->isLiving() ? kRemap : nullptr;
}

// Chat JSON of protocol 78 names translation keys (chat.type.text, death.attack.*,
// multiplayer.player.joined...): look the pattern up in the game's .lang files, which carry
// every Java 1.6.4 language. "" lets the parser fall back to its built-in English table.
std::string chatPatternFromLang(const std::string &key)
{
    StringTranslate *st = StringTranslate::getInstance();
    if (st == nullptr || !st->containsTranslateKey(key))
        return std::string();
    return st->translateKey(key);
}

// Java 1.6.4 hands a fresh AnimalChest to the horse screen and lets the GC take it. The
// screen does not own it here, so keep the last one alive until the next horse window.
std::unique_ptr<AnimalChest> s_mpHorseChest;
}

NetClientHandler::NetClientHandler(Minecraft* minecraft, const std::string& host, int port, int protocolVersion)
{
    translator340::resetLocalOpLevel(); // new connection: not op until the server says so
    disconnected = false;
    terrainDownloaded = false;
    netManager = nullptr;
    mapStorage = new MapStorage(nullptr);
    serverStatistics = std::make_unique<StatFileWriter>();
    
    mc = minecraft;
    serverHostname = host;
    
    try
    {
        netManager = new NetworkManager(host, port, "Client", this, protocolVersion);
    }
    catch (...)
    {
        delete mapStorage;
        mapStorage = nullptr;
        throw;
    }
}

NetClientHandler::~NetClientHandler()
{
    disconnected = true;
    delete netManager;
    netManager = nullptr;
    delete mapStorage;
    mapStorage = nullptr;
}

void NetClientHandler::processReadPackets()
{
    if (!disconnected)
    {
        netManager->processReadPackets();
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
        // Packet51 bursts can move dozens of compressed columns into the deferred
        // cache in one dispatch. Trim once for the whole batch instead of doing a
        // full cache victim search after every individual map packet.
        if (worldClient != nullptr)
            worldClient->finishDeferredChunkPacketBatch();
#endif
    }
    netManager->wakeThreads();
}

void NetClientHandler::handleLogin(Packet1Login* packet)
{
    // 05-12: the PS2 died on the second 1.12.2 join of one boot right after "join game",
    // before GuiDownloadTerrain. These checkpoints (memory + step) show which step it was.
    platformMemoryCheckpoint("login start");
    delete mc->playerController;
    mc->playerController = new PlayerControllerMP(mc, this);
    playerControllerOwnsHandler = true;
    mc->statFileWriter->readStat(StatList::joinMultiplayerStat, 1);
    platformMemoryCheckpoint("login controller");
    
    WorldType::initialize();
    WorldSettings settings(0LL, packet->serverMode, false, packet->hardcoreMode, packet->terrainType != nullptr ? packet->terrainType : WorldType::DEFAULT);
    worldClient = new WorldClient(this, settings, packet->dimension, packet->difficultySetting);
    worldClient->multiplayerWorld = true;
    platformMemoryCheckpoint("login WorldClient");
    
    mc->changeWorld1(worldClient);
    // In multiplayer WorldInfo::isNewFeaturesEnabled() is false, so Minecraft::changeWorld1
    // skips newfeatures.pak. When connected through any multi-version translator (1.7..26.3,
    // including 1.12.2 Translator340Connection and Bedrock), translated blocks emit native
    // NewFeatures IDs (516..923) and require the newfeatures atlases before chunks render.
    if (netManager != nullptr && (netManager->usesProtocolAdapter() || netManager->usesTranslator340()) &&
        mc != nullptr && mc->renderEngine != nullptr)
    {
        NewFeatures::loadAssets(mc->renderEngine);
    }
    platformMemoryCheckpoint("login changeWorld done");
    mc->thePlayer->dimension = packet->dimension;
    mc->displayGuiScreen(new GuiDownloadTerrain(this));
    mc->thePlayer->entityId = packet->protocolVersion;
    currentServerMaxPlayers = static_cast<int_t>(static_cast<unsigned char>(packet->maxPlayers));
    static_cast<PlayerControllerMP *>(mc->playerController)->setCreative(packet->serverMode == 1);
    applyAdventure17(packet->serverMode);
    // Java 1.5.2 NetClientHandler.java:320: announce client settings and vanilla brand after login.
    sendClientSettings();
    const std::string brand = "vanilla";
    addToSendQueue(Packet250CustomPayload::make(
        "MC|Brand", std::vector<byte_t>(brand.begin(), brand.end())));
}

// Java 1.7.10 WorldSettings.GameType.configurePlayerCapabilities: in adventure the player only
// breaks what the tool in hand allows. Older servers keep correcting the client as before.
void NetClientHandler::applyAdventure17(int_t gameType)
{
    if (Packet::isJava17() && mc->thePlayer != nullptr)
        mc->thePlayer->capabilities.allowEdit = gameType != 2;
}

void NetClientHandler::sendClientSettings()
{
    const int_t renderDist = (mc->gameSettings != nullptr) ? mc->gameSettings->renderDistance : 1;
    const int_t diffSetting = (mc->gameSettings != nullptr) ? mc->gameSettings->difficulty : 2;
    Packet204ClientInfo *info = new Packet204ClientInfo("en_US", renderDist, 0, true, diffSetting, true);
    if (Packet::isJava17() && mc->gameSettings != nullptr)
    {
        // Java 1.7.10 GameSettings.sendSettingsToServer: the player's own language and distance.
        if (StringTranslate *translate = StringTranslate::getInstance())
            info->language = translate->getCurrentLanguage();
        info->renderDistanceChunks = std::max<int_t>(2, std::min<int_t>(16, mc->gameSettings->ofRenderDistanceFine / 16));
    }
    addToSendQueue(info);
}

void NetClientHandler::handlePickupSpawn(Packet21PickupSpawn* packet)
{
    double posX = (double)packet->xPosition / 32.0;
    double posY = (double)packet->yPosition / 32.0;
    double posZ = (double)packet->zPosition / 32.0;
    
    EntityItem* entityItem = new EntityItem(
        worldClient, posX, posY, posZ,
        new ItemStack(packet->itemID, packet->count, packet->itemDamage)
    );
    
    entityItem->motionX = (double)packet->rotation / 128.0;
    entityItem->motionY = (double)packet->pitch / 128.0;
    entityItem->motionZ = (double)packet->roll / 128.0;
    
    entityItem->serverPosX = packet->xPosition;
    entityItem->serverPosY = packet->yPosition;
    entityItem->serverPosZ = packet->zPosition;
    
    worldClient->addEntityToWorld(packet->entityId, entityItem);
}

void NetClientHandler::handleVehicleSpawn(Packet23VehicleSpawn* packet)
{
    double posX = (double)packet->xPosition / 32.0;
    double posY = (double)packet->yPosition / 32.0;
    double posZ = (double)packet->zPosition / 32.0;
    
    Entity* entity = nullptr;
    
    if (packet->type == 10)
    {
        // Java 1.5.2 (proto 61): type 10 spawns all minecart variants using throwerEntityId as subtype
        // (0=rideable, 1=chest, 2=furnace, 3=tnt, 4=spawner, 5=hopper).
        entity = EntityMinecart::createMinecart(worldClient, posX, posY, posZ, packet->throwerEntityId);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 11)
    {
        entity = new EntityMinecart(worldClient, posX, posY, posZ, 1);
    }
    else if (packet->type == 12)
    {
        entity = new EntityMinecart(worldClient, posX, posY, posZ, 2);
    }
    else if (packet->type == 2)
    {
        // Java 1.5.2 (proto 61): ground items spawn via Packet23(type=2) + Packet40(slot 10 = ItemStack).
        entity = new EntityItem(worldClient, posX, posY, posZ, new ItemStack(Block::stone->blockID, 1, 0));
    }
    else if (packet->type == 90)
    {
        entity = new EntityFish(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 60)
    {
        entity = new EntityArrow(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 61)
    {
        entity = new EntitySnowball(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 65)
    {
        entity = new EntityEnderPearl(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 72)
    {
        entity = new EntityEnderEye(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 63)
    {
        entity = new EntityFireball(
            worldClient, posX, posY, posZ,
            (double)packet->speedX / 8000.0,
            (double)packet->speedY / 8000.0,
            (double)packet->speedZ / 8000.0
        );
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 64)
    {
        entity = new EntitySmallFireball(
            worldClient, posX, posY, posZ,
            (double)packet->speedX / 8000.0,
            (double)packet->speedY / 8000.0,
            (double)packet->speedZ / 8000.0
        );
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 66)
    {
        entity = new EntityWitherSkull(
            worldClient, posX, posY, posZ,
            (double)packet->speedX / 8000.0,
            (double)packet->speedY / 8000.0,
            (double)packet->speedZ / 8000.0
        );
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 62)
    {
        entity = new EntityEgg(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 73)
    {
        entity = new EntityPotion(worldClient, posX, posY, posZ, packet->throwerEntityId);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 75)
    {
        entity = new EntityExpBottle(worldClient, posX, posY, posZ);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 76)
    {
        entity = new EntityFireworkRocket(worldClient, posX, posY, posZ, nullptr);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 1)
    {
        entity = new EntityBoat(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 50)
    {
        entity = new EntityTNTPrimed(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 51)
    {
        entity = new EntityEnderCrystal(worldClient, posX, posY, posZ);
    }
    else if (packet->type == 70)
    {
        // Java 1.5.2 (proto 61): data encodes blockId in low 16 bits and metadata in high 16 bits.
        const int_t fallingBlockId = (packet->throwerEntityId != 0) ? (packet->throwerEntityId & 0xFFFF) : Block::sand->blockID;
        const int_t fallingMeta = (packet->throwerEntityId != 0) ? (packet->throwerEntityId >> 16) : 0;
        entity = new EntityFallingSand(worldClient, posX, posY, posZ, fallingBlockId, fallingMeta);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 71)
    {
        // Java 1.5.2 (proto 61): type 71 is EntityItemFrame (replaces 1.2.5 falling gravel).
        entity = new EntityItemFrame(worldClient,
                                     static_cast<int>(posX), static_cast<int>(posY), static_cast<int>(posZ),
                                     packet->throwerEntityId);
        packet->throwerEntityId = 0;
    }
    else if (packet->type == 74)
    {
        entity = new EntityFallingSand(worldClient, posX, posY, posZ, Block::dragonEgg->blockID);
    }
    else if (packet->type == 77)
    {
        // Java 1.6.4 (protocol 78): lead knot on a fence post, sent in block coordinates.
        // floor as Java (MathHelper.floor_double): a plain cast put knots at negative
        // coordinates one block off, away from the fence.
        entity = new EntityLeashKnot(worldClient, MathHelper::floor_double(posX),
                                     MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
        packet->throwerEntityId = 0;
    }
    
    if (entity != nullptr)
    {
        entity->serverPosX = packet->xPosition;
        entity->serverPosY = packet->yPosition;
        entity->serverPosZ = packet->zPosition;
        if (packet->type != 71 && packet->type != 77)
        {
            entity->rotationPitch = static_cast<float>(packet->pitch * 360) / 256.0f;
            entity->rotationYaw = static_cast<float>(packet->yaw * 360) / 256.0f;
            // A 1.9+ server sends the modern boat yaw, 90 degrees off the 1.6.4 one
            // the boat keeps (EntityBoat.h); later packets go through setPositionAndRotation2.
            if (packet->type == 1 && Packet::clientDrivesVehicle())
                entity->rotationYaw = EntityBoat::legacyYawFromModern(entity->rotationYaw);
        }

        const std::vector<Entity *> parts = entity->getParts();
        if (!parts.empty())
        {
            const int_t idOffset = JavaArithmetic::intSub(packet->entityId, entity->entityId);
            for (Entity *part : parts)
            {
                if (part != nullptr)
                    part->entityId = JavaArithmetic::intAdd(part->entityId, idOffset);
            }
        }

        entity->entityId = packet->entityId;
        worldClient->addEntityToWorld(packet->entityId, entity);

        if (packet->throwerEntityId > 0)
        {
            if (packet->type == 60)
            {
                Entity* thrower = getEntityByID(packet->throwerEntityId);
                EntityLivingBase* throwerLiving = EntityLivingBase::asLivingBase(thrower);
                if (throwerLiving != nullptr)
                {
                    EntityArrow* arrow = (entity->getEntityClassID() == EntityArrow::CLASS_ID) ? static_cast<EntityArrow*>(entity) : nullptr;
                    if (arrow != nullptr)
                    {
                        arrow->setShootingEntity(throwerLiving);
                    }
                }
            }

            entity->setVelocity(
                (double)packet->speedX / 8000.0,
                (double)packet->speedY / 8000.0,
                (double)packet->speedZ / 8000.0
            );
        }
    }
}

void NetClientHandler::handleWeather(Packet71Weather* packet)
{
    double posX = (double)packet->posX / 32.0;
    double posY = (double)packet->posY / 32.0;
    double posZ = (double)packet->posZ / 32.0;
    
    EntityLightningBolt* lightningBolt = nullptr;
    
    if (packet->weatherType == 1)
    {
        lightningBolt = new EntityLightningBolt(worldClient, posX, posY, posZ);
    }
    
    if (lightningBolt != nullptr)
    {
        lightningBolt->serverPosX = packet->posX;
        lightningBolt->serverPosY = packet->posY;
        lightningBolt->serverPosZ = packet->posZ;
        lightningBolt->rotationYaw = 0.0f;
        lightningBolt->rotationPitch = 0.0f;
        lightningBolt->entityId = packet->entityId;
        
        worldClient->addWeatherEffect(lightningBolt);
    }
}

void NetClientHandler::handlePaintingSpawn(Packet25EntityPainting* packet)
{
    EntityPainting* painting = new EntityPainting(
        worldClient,
        packet->xPosition,
        packet->yPosition,
        packet->zPosition,
        packet->direction,
        packet->title
    );
    
    worldClient->addEntityToWorld(packet->entityId, painting);
}

void NetClientHandler::handleEntityExpOrb(Packet26EntityExpOrb* packet)
{
    if (packet == nullptr || worldClient == nullptr)
        return;

    EntityXPOrb *orb = new EntityXPOrb(worldClient, static_cast<double>(packet->posX), static_cast<double>(packet->posY), static_cast<double>(packet->posZ), packet->xpValue);
    orb->serverPosX = packet->posX;
    orb->serverPosY = packet->posY;
    orb->serverPosZ = packet->posZ;
    orb->rotationYaw = 0.0f;
    orb->rotationPitch = 0.0f;
    orb->entityId = packet->entityId;
    worldClient->addEntityToWorld(packet->entityId, orb);
}

void NetClientHandler::handleEntityVelocity(Packet28EntityVelocity* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity == nullptr)
    {
        return;
    }
    
    entity->setVelocity(
        (double)packet->motionX / 8000.0,
        (double)packet->motionY / 8000.0,
        (double)packet->motionZ / 8000.0
    );
}

void NetClientHandler::handleEntityMetadata(Packet40EntityMetadata* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity != nullptr)
    {
        auto metaList = packet->getMetadata();
        if (!metaList.empty())
            entity->getDataWatcher()->updateWatchedObjectsFromList(metaList, proto61LivingMetadataRemap(entity));
    }
}

void NetClientHandler::handleNamedEntitySpawn(Packet20NamedEntitySpawn* packet)
{
    double posX = (double)packet->xPosition / 32.0;
    double posY = (double)packet->yPosition / 32.0;
    double posZ = (double)packet->zPosition / 32.0;
    
    float yaw = (float)(packet->rotation * 360) / 256.0f;
    float pitch = (float)(packet->pitch * 360) / 256.0f;
    
    EntityOtherPlayerMP* otherPlayer = new EntityOtherPlayerMP(mc->theWorld, packet->name);
    
    otherPlayer->prevPosX = otherPlayer->lastTickPosX = otherPlayer->serverPosX = packet->xPosition;
    otherPlayer->prevPosY = otherPlayer->lastTickPosY = otherPlayer->serverPosY = packet->yPosition;
    otherPlayer->prevPosZ = otherPlayer->lastTickPosZ = otherPlayer->serverPosZ = packet->zPosition;
    
    int currentItem = packet->currentItem;
    
    if (currentItem == 0)
    {
        otherPlayer->inventory->mainInventory[otherPlayer->inventory->currentItem] = nullptr;
    }
    else
    {
        otherPlayer->inventory->mainInventory[otherPlayer->inventory->currentItem] = new ItemStack(currentItem, 1, 0);
    }
    
    otherPlayer->setPositionAndRotation(posX, posY, posZ, yaw, pitch);
    // 1.7.10 brings the skin in the profile. Before the player joins the world: that is
    // when its image is asked for.
    if (const auto *spawn17 = dynamic_cast<protocol::java17::PacketSpawnPlayer17 *>(packet))
    {
        const std::string skin = spawn17->skinUrl();
        if (!skin.empty())
            otherPlayer->skinUrl = skin;
    }
    worldClient->addEntityToWorld(packet->entityId, otherPlayer);
    auto meta = packet->getWatchedMetadata();
    if (!meta.empty())
        otherPlayer->getDataWatcher()->updateWatchedObjectsFromList(meta, proto61LivingMetadataRemap(otherPlayer));
}

void NetClientHandler::handleEntityTeleport(Packet34EntityTeleport* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity == nullptr)
    {
        return;
    }
    
    entity->serverPosX = packet->xPosition;
    entity->serverPosY = packet->yPosition;
    entity->serverPosZ = packet->zPosition;
    
    double posX = (double)entity->serverPosX / 32.0;
    double posY = (double)entity->serverPosY / 32.0 + 0.015625;
    double posZ = (double)entity->serverPosZ / 32.0;
    
    float yaw = (float)(packet->yaw * 360) / 256.0f;
    float pitch = (float)(packet->pitch * 360) / 256.0f;
    
    worldClient->applyNetworkPosition(entity, posX, posY, posZ, yaw, pitch);
}

void NetClientHandler::handleEntityMovement(Packet30Entity* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity == nullptr)
    {
        return;
    }
    
    entity->serverPosX += packet->xPosition;
    entity->serverPosY += packet->yPosition;
    entity->serverPosZ += packet->zPosition;
    
    double posX = (double)entity->serverPosX / 32.0;
    double posY = (double)entity->serverPosY / 32.0;
    double posZ = (double)entity->serverPosZ / 32.0;
    
    float yaw = packet->rotating ? (float)(packet->yaw * 360) / 256.0f : entity->rotationYaw;
    float pitch = packet->rotating ? (float)(packet->pitch * 360) / 256.0f : entity->rotationPitch;
    
    worldClient->applyNetworkPosition(entity, posX, posY, posZ, yaw, pitch);
}

void NetClientHandler::handleEntityHeadRotation(Packet35EntityHeadRotation* packet)
{
    if (packet == nullptr)
        return;
    Entity *entity = getEntityByID(packet->entityId);
    if (entity != nullptr)
        entity->func_48079_f(static_cast<float>(packet->headRotationYaw) * 360.0f / 256.0f);
}

void NetClientHandler::handleDestroyEntity(Packet29DestroyEntity* packet)
{
    if (packet == nullptr || worldClient == nullptr)
        return;
    for (int_t id : packet->entityIds)
        worldClient->removeEntityFromWorld(id);
}

void NetClientHandler::handleFlying(Packet10Flying* packet)
{
    EntityPlayerSP* playerSP = mc->thePlayer;
    EntityPlayer* player = playerSP;
    
    double posX = player->posX;
    double posY = player->posY;
    double posZ = player->posZ;
    float yaw = player->rotationYaw;
    float pitch = player->rotationPitch;
    
    if (packet->moving)
    {
        // Servers disagree on wire height order: 1.2.5 sends camera-first
        // (y=feet+1.62, stance=feet), while 1.8.9 translators send feet-first
        // (y=feet, stance=feet+1.62). The camera is never below the feet, so
        // the lower double is always the feet under either convention.
        const double wireFeet = packet->yPosition < packet->stance
            ? packet->yPosition
            : packet->stance;
        posX = packet->xPosition;
        posY = wireFeet + (double)player->yOffset;
        posZ = packet->zPosition;
    }
    
    if (packet->rotating)
    {
        yaw = packet->yaw;
        pitch = packet->pitch;
    }
    
    playerSP->ySize = 0.0f;
    playerSP->motionX = playerSP->motionY = playerSP->motionZ = 0.0;
    playerSP->setPositionAndRotation(posX, posY, posZ, yaw, pitch);
    worldClient->prioritizePlayerChunk(
        JavaArithmetic::intShr(MathHelper::floor_double(posX), 4),
        JavaArithmetic::intShr(MathHelper::floor_double(posZ), 4));

    // Java re-sends the received packet object back to the server. In C++ that
    // packet is owned by processReadPackets' unique_ptr (which deletes it after
    // this call), and addToSendQueue takes ownership too -> double free / crash
    // when deleting packet id 13. Send a fresh copy instead and let the received
    // packet be freed normally.
    netManager->addToSendQueue(new Packet13PlayerLookMove(
        player->posX,
        player->boundingBox->minY,
        player->posY,            // stance
        player->posZ,
        yaw,
        pitch,
        packet->onGround));
    
    if (!terrainDownloaded)
    {
        mc->thePlayer->prevPosX = mc->thePlayer->posX;
        mc->thePlayer->prevPosY = mc->thePlayer->posY;
        mc->thePlayer->prevPosZ = mc->thePlayer->posZ;
        terrainDownloaded = true;
        mc->displayGuiScreen(nullptr);
    }
}

void NetClientHandler::handlePreChunk(Packet50PreChunk* packet)
{
    if (packet->mode)
        preChunkLoadCount++;
    else
        preChunkUnloadCount++;

    worldClient->doPreChunk(packet->xPosition, packet->yPosition, packet->mode);
}

void NetClientHandler::handleMultiBlockChange(Packet52MultiBlockChange* packet)
{
    if (packet == nullptr || packet->metadataArray.size() < (size_t)packet->size * 4)
        return;

    const int_t baseX = JavaArithmetic::intMul(packet->xPosition, 16);
    const int_t baseZ = JavaArithmetic::intMul(packet->zPosition, 16);
    worldClient->ensureColumnUnparked(packet->xPosition, packet->zPosition);

#if PLATFORM_MP_DEFERRED_CHUNKS
    const bool keepChunk = worldClient->shouldKeepChunk(packet->xPosition, packet->zPosition);
#if PLATFORM_PS2
    const bool applyNow = keepChunk && worldClient->chunkExists(packet->xPosition, packet->zPosition);
#endif
#endif

    for (int_t i = 0; i < packet->size; ++i)
    {
        const size_t offset = (size_t)i * 4;
        const ushort_t coordinate = (ushort_t)(((ubyte_t)packet->metadataArray[offset] << 8) |
                                                (ubyte_t)packet->metadataArray[offset + 1]);
        const ushort_t blockData = (ushort_t)(((ubyte_t)packet->metadataArray[offset + 2] << 8) |
                                               (ubyte_t)packet->metadataArray[offset + 3]);

        const int_t localX = (coordinate >> 12) & 0xf;
        const int_t localZ = (coordinate >> 8) & 0xf;
        const int_t y = coordinate & 0xff;
        // Java 1.5.2 Anvil Packet52MultiBlockChange packs 12-bit blockId in bits 15..4 and
        // 4-bit metadata in bits 3..0 (ModernJavaAdapter uses Packet52 for all block updates
        // with id >= 256 as well as multi-block updates). Masking before >> 4 truncated ids
        // above 255 to 8 bits, corrupting NewFeatures blocks (516..923).
        const int_t blockId = (blockData >> 4) & 0x0fff;
        const int_t metadata = blockData & 0xf;

#if PLATFORM_MP_DEFERRED_CHUNKS
        worldClient->deferBlockChange(JavaArithmetic::intAdd(baseX, localX), y, JavaArithmetic::intAdd(baseZ, localZ), blockId, metadata);
#if PLATFORM_PS2
        if (!applyNow)
            continue;
#else
        if (!keepChunk)
            continue;
#endif
#endif

        worldClient->setBlockAndMetadataAndInvalidate(JavaArithmetic::intAdd(baseX, localX), y, JavaArithmetic::intAdd(baseZ, localZ), blockId, metadata);
    }
}

void NetClientHandler::handleMapChunk(Packet51MapChunk* packet)
{
    if (packet == nullptr || worldClient == nullptr)
        return;
    // Java 1.5.2 (proto 61, Packet51MapChunk): ground-up continuous with empty section mask
    // signals a chunk column unload (replaces protocol 29 Packet50PreChunk(mode=false)).
    if (packet->includeInitialize && (packet->yChMin & 0xffff) == 0)
    {
        XBOX_WATCHDOG_SUBPHASE("worldTick", "unloadChunk");
        preChunkUnloadCount++;
        worldClient->doPreChunk(packet->xCh, packet->zCh, false);
        return;
    }
    XBOX_WATCHDOG_SUBPHASE("worldTick", "mapChunk");
    mapChunkCount++;
    // Xbox parked far columns: a full column replaces the parked copy, a
    // section delta must land on the real data.
    if (packet->includeInitialize)
        worldClient->forgetParkedColumn(packet->xCh, packet->zCh);
    else
        worldClient->ensureColumnUnparked(packet->xCh, packet->zCh);
    // Java 1.5.2 (Packet51MapChunk.java:152 / Chunk.java:790) omits the skylight nibble plane
    // when worldProvider->hasNoSky (Nether/End). Legacy protocol-29 adapters and Translator340
    // always synthesize 3 nibble planes (zeroed skylight), so match the sender's plane layout.
    const bool worldHasSky = (worldClient->worldProvider == nullptr || !worldClient->worldProvider->hasNoSky);
    const bool legacyThreePlanes = (netManager != nullptr && (netManager->usesProtocolAdapter() || netManager->usesTranslator340()));
    const bool hasSkylight = legacyThreePlanes ? true : worldHasSky;
#if PLATFORM_MP_DEFERRED_CHUNKS
    // Keep the initialize packet plus subsequent section deltas compressed for
    // bounded console caches. This lets an evicted 1.2.5 column be reconstructed
    // without asking the server to resend a chunk it still considers loaded.
    const bool keepChunk = worldClient->shouldKeepChunk(packet->xCh, packet->zCh);
#if PLATFORM_PS2
    // On PS2, only decode immediately when the real column is already resident
    // (normal live block/section updates). Initial terrain stays compressed and
    // is materialized by WorldClient::promoteDeferredChunks() under its per-tick
    // budget instead of doing arbitrary zlib + chunk import work in network I/O.
    Chunk *chunk = worldClient->getChunkFromChunkCoords(packet->xCh, packet->zCh);
    const bool resident = chunk != nullptr && !chunk->isEmptyChunk();
    if (keepChunk && resident && !packet->ensureDecompressed())
    {
        netManager->networkShutdown("disconnect.genericReason", {"Invalid compressed chunk data"});
        return;
    }
#else
    // Preserve the original deferred-chunk path on other bounded platforms.
    if (keepChunk && !packet->ensureDecompressed())
    {
        netManager->networkShutdown("disconnect.genericReason", {"Invalid compressed chunk data"});
        return;
    }
#endif
    // 05-12 (real PS2, 1.12.2 server: black world, falling through the void): the 1.12.2
    // translator hands over decoded columns (Packet51MapChunk::setDecoded) with no
    // compressed copy, so the cache below stored empty entries that
    // promoteDeferredChunks() can never inflate and no terrain ever appeared. Xbox
    // imports the decoded column directly and never saw it.
    if (!packet->ensureCompressed())
    {
        netManager->networkShutdown("disconnect.genericReason", {"Invalid chunk data"});
        return;
    }
    worldClient->cacheCompressedChunk(
        packet->xCh, packet->zCh, packet->includeInitialize,
        packet->yChMin, packet->yChMax, packet->takeCompressedData(), hasSkylight);
#if PLATFORM_PS2
    if (!keepChunk || !resident)
        return;
#else
    if (!keepChunk)
        return;
#endif
#endif

    const int_t primaryMask = packet->yChMin & 0xffff;
    int_t yMinBlocks = 0;
    int_t yMaxBlocks = WorldHeight::HEIGHT;
    if (primaryMask != 0)
    {
        int_t lo = 0;
        while (((primaryMask >> lo) & 1) == 0) ++lo;
        int_t hi = 15;
        while (((primaryMask >> hi) & 1) == 0) --hi;
        yMinBlocks = JavaArithmetic::intShl(lo, 4);
        yMaxBlocks = std::min<int_t>(WorldHeight::HEIGHT, JavaArithmetic::intShl(hi + 1, 4));
    }

    worldClient->invalidateBlockReceiveRegion(
        JavaArithmetic::intShl(packet->xCh, 4), yMinBlocks, JavaArithmetic::intShl(packet->zCh, 4),
        JavaArithmetic::intAdd(JavaArithmetic::intShl(packet->xCh, 4), 15), yMaxBlocks,
        JavaArithmetic::intAdd(JavaArithmetic::intShl(packet->zCh, 4), 15));

#if !(PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS)
    Chunk *chunk = worldClient->getChunkFromChunkCoords(packet->xCh, packet->zCh);

    // Packet50PreChunk normally creates the client chunk before the map data
    // arrives. Match Java 1.2.5 and only materialize a column here when the
    // provider is still returning its EmptyChunk fallback; replacing an already
    // loaded chunk would discard entities/tile entities attached to it.
    if (packet->includeInitialize && (chunk == nullptr || chunk->isEmptyChunk()))
    {
        worldClient->doPreChunk(packet->xCh, packet->zCh, true);
        chunk = worldClient->getChunkFromChunkCoords(packet->xCh, packet->zCh);
    }
#endif

    if (chunk == nullptr || chunk->isEmptyChunk())
        return;

    if (!packet->ensureDecompressed() ||
        !chunk->func_48494_a(packet->chunkData.data(), packet->chunkData.size(),
                             packet->yChMin, packet->yChMax, packet->includeInitialize,
                             nullptr, hasSkylight))
    {
        netManager->networkShutdown("disconnect.genericReason", {"Invalid compressed chunk data"});
        return;
    }

    worldClient->markBlocksDirty(
        JavaArithmetic::intShl(packet->xCh, 4), yMinBlocks, JavaArithmetic::intShl(packet->zCh, 4),
        JavaArithmetic::intAdd(JavaArithmetic::intShl(packet->xCh, 4), 15), yMaxBlocks,
        JavaArithmetic::intAdd(JavaArithmetic::intShl(packet->zCh, 4), 15));

    if (!packet->includeInitialize || dynamic_cast<WorldProviderSurface *>(worldClient->worldProvider) == nullptr)
        chunk->resetRelightChecks();
}

void NetClientHandler::handleBlockChange(Packet53BlockChange* packet)
{
    worldClient->ensureColumnUnparked(JavaArithmetic::intShr(packet->xPosition, 4),
                                      JavaArithmetic::intShr(packet->zPosition, 4));
#if PLATFORM_MP_DEFERRED_CHUNKS
	worldClient->deferBlockChange(packet->xPosition, packet->yPosition,
		packet->zPosition, packet->type, packet->metadata);
#if PLATFORM_PS2
	const int_t chunkX = JavaArithmetic::intShr(packet->xPosition, 4);
	const int_t chunkZ = JavaArithmetic::intShr(packet->zPosition, 4);
	if (!worldClient->shouldKeepChunk(chunkX, chunkZ) || !worldClient->chunkExists(chunkX, chunkZ))
		return;
#else
	if (!worldClient->shouldKeepChunk(JavaArithmetic::intShr(packet->xPosition, 4), JavaArithmetic::intShr(packet->zPosition, 4)))
		return;
#endif
#endif
    worldClient->setBlockAndMetadataAndInvalidate(
        packet->xPosition,
        packet->yPosition,
        packet->zPosition,
        packet->type,
        packet->metadata
    );
}

void NetClientHandler::handleKickDisconnect(Packet255KickDisconnect* packet)
{
    netManager->networkShutdown("disconnect.kicked", {});
    disconnected = true;
    
    mc->changeWorld1(nullptr);
    mc->displayGuiScreen(new GuiConnectFailed(
        "disconnect.disconnected",
        "disconnect.genericReason",
        packet->reason
    ));
}

void NetClientHandler::handleErrorMessage(const std::string& message, const std::vector<std::string>& args)
{
    if (disconnected)
    {
        return;
    }
    
    disconnected = true;
    mc->changeWorld1(nullptr);
    mc->displayGuiScreen(new GuiConnectFailed("disconnect.lost", message, args.empty() ? std::string() : args[0]));
}

void NetClientHandler::quitWithPacket(Packet* packet)
{
    if (disconnected)
    {
        delete packet;
        return;
    }

    netManager->addToSendQueue(packet);
    netManager->serverShutdown();
}

void NetClientHandler::sendPacketAndFlush(Packet* packet)
{
    quitWithPacket(packet);
}

void NetClientHandler::addToSendQueue(Packet* packet)
{
    if (disconnected)
    {
        delete packet;
        return;
    }
    
    netManager->addToSendQueue(packet);
}

void NetClientHandler::handleCollect(Packet22Collect* packet)
{
    Entity* collected = getEntityByID(packet->collectedEntityId);
    Entity* collectorRaw = getEntityByID(packet->collectorEntityId);
    EntityLivingBase* collector = EntityLivingBase::asLivingBase(collectorRaw);
    
    if (collector == nullptr)
    {
        collector = mc->thePlayer;
    }
    
    if (collected != nullptr)
    {
        const char *pickupSound = dynamic_cast<EntityXPOrb *>(collected) != nullptr ? "random.orb" : "random.pop";
        worldClient->playSoundAtEntity(collected, pickupSound, 0.2f,
            (rand.nextFloatDifference() * 0.7f + 1.0f) * 2.0f);
        
        if (mc != nullptr && mc->effectRenderer != nullptr && mc->theWorld != nullptr && collector != nullptr)
        {
            mc->effectRenderer->addEffect(new EntityPickupFX(
                mc->theWorld, collected, collector, -0.5f
            ));
        }
        
        worldClient->removeEntityFromWorld(packet->collectedEntityId);
    }
}

#if XBOX_AUTOPILOT
bool autotest245Chat(const std::string &line); // xbox/system/XboxAutotest245.cpp
#endif

void NetClientHandler::handleChat(Packet3Chat* packet)
{
    // Mods see the line first (AutoLogin answers AuthMe prompts), from erluza 574be913.
    // Java 1.6.4 (protocol 78) chat is a ChatMessageComponent in JSON; earlier protocols and
    // the translators deliver ready-made text.
    if (!packet->message.empty() && packet->message[0] == '\x01')
    {
        // 1.7 servers (PreFlatteningAdapter case 0x02): the raw IChatComponent JSON. Mods
        // still get the flat text; the HUD gets the component so its click/hover events
        // work (Java 1.7.10 NetHandlerPlayClient.handleChat -> printChatMessage).
        const std::string json = packet->message.substr(1);
        packet->message = protocol::chatJsonToLegacy(json, &chatPatternFromLang);
#if XBOX_AUTOPILOT
        if (autotest245Chat(packet->message))
            return;
#endif
        ModManager::getInstance().onChatMessageReceived(packet->message);
        if (chat::ComponentPtr component = chat::fromJson(json))
            mc->ingameGUI->addChatComponent(component);
        else
            mc->ingameGUI->addChatMessage(packet->message);
        return;
    }
    if (Packet::isWire78())
        packet->message = protocol::chatJsonToLegacy(packet->message, &chatPatternFromLang);
    ModManager::getInstance().onChatMessageReceived(packet->message);
    mc->ingameGUI->addChatMessage(packet->message);
}

void NetClientHandler::handleArmAnimation(Packet18Animation* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity == nullptr)
    {
        return;
    }
    
    if (packet->animate == 1)
    {
        EntityPlayer* player = entity->isPlayer() ? static_cast<EntityPlayer*>(entity) : nullptr;
        if (player != nullptr)
        {
            player->swingItem();
        }
    }
    else if (packet->animate == 2)
    {
        entity->performHurtAnimation();
    }
    else if (packet->animate == 3)
    {
        EntityPlayer* player = entity->isPlayer() ? static_cast<EntityPlayer*>(entity) : nullptr;
        if (player != nullptr)
        {
            player->wakeUpPlayer(false, false, false);
        }
    }
    else if (packet->animate == 4)
    {
        EntityPlayer* player = entity->isPlayer() ? static_cast<EntityPlayer*>(entity) : nullptr;
        if (player != nullptr)
            player->func_6420_o();
    }
    else if (packet->animate == 6)
    {
        if (mc != nullptr && mc->effectRenderer != nullptr && mc->theWorld != nullptr && entity != nullptr)
            mc->effectRenderer->addEffect(new EntityCrit2FX(mc->theWorld, entity));
    }
    else if (packet->animate == 7)
    {
        if (mc != nullptr && mc->effectRenderer != nullptr && mc->theWorld != nullptr && entity != nullptr)
            mc->effectRenderer->addEffect(new EntityCrit2FX(mc->theWorld, entity, "magicCrit"));
    }
    // Animation 5 is intentionally ignored for EntityOtherPlayerMP in 1.2.5.
}

void NetClientHandler::handleSleep(Packet17Sleep* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity == nullptr)
    {
        return;
    }
    
    if (packet->sleepState == 0)
    {
        EntityPlayer* player = entity->isPlayer() ? static_cast<EntityPlayer*>(entity) : nullptr;
        if (player != nullptr)
        {
            player->sleepInBedAt(packet->bedX, packet->bedY, packet->bedZ);
        }
    }
}

void NetClientHandler::handleHandshake(Packet2Handshake* packet)
{
    if (packet == nullptr || mc == nullptr || mc->session == nullptr)
        return;

    // Minecraft 1.2.5 validates the server key before attempting session
    // authentication. "-" denotes an offline-mode server.
    bool validServerKey = !packet->username.empty();
    if (validServerKey && packet->username != "-")
    {
        try
        {
            size_t consumed = 0;
            (void)std::stoll(packet->username, &consumed, 16);
            validServerKey = consumed == packet->username.size();
        }
        catch (const std::exception &)
        {
            validServerKey = false;
        }
    }

    if (!validServerKey)
    {
        netManager->networkShutdown("disconnect.genericReason", {
            "The server responded with an invalid server key"
        });
        return;
    }

    if (packet->username == "-")
    {
        addToSendQueue(new Packet1Login(mc->session->username, 29));
        return;
    }

    try
    {
        const std::string url = "http://session.minecraft.net/game/joinserver.jsp?user="
                              + mc->session->username
                              + "&sessionId=" + mc->session->sessionId
                              + "&serverId=" + packet->username;

        std::vector<unsigned char> responseBytes;
        if (!JavaNetwork::readUrl(url, responseBytes))
            throw std::runtime_error("Unable to contact Minecraft session server");

        std::string response(responseBytes.begin(), responseBytes.end());
        const size_t lineEnd = response.find_first_of("\r\n");
        if (lineEnd != std::string::npos)
            response.resize(lineEnd);

        std::string responseLower = response;
        for (char &c : responseLower)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        if (responseLower == "ok")
            addToSendQueue(new Packet1Login(mc->session->username, 29));
        else
            netManager->networkShutdown("disconnect.loginFailedInfo", {response});
    }
    catch (const std::exception &e)
    {
        netManager->networkShutdown("disconnect.genericReason", {
            "Internal client error: " + std::string(e.what())
        });
    }
}

void NetClientHandler::disconnect()
{
    disconnected = true;
    netManager->wakeThreads();
    netManager->networkShutdown("disconnect.closed", {});
}

void NetClientHandler::handleKeepAlive(Packet0KeepAlive* packet)
{
    if (packet != nullptr)
        addToSendQueue(new Packet0KeepAlive(packet->randomId));
}

void NetClientHandler::handleMobSpawn(Packet24MobSpawn* packet)
{
    double posX = (double)packet->xPosition / 32.0;
    double posY = (double)packet->yPosition / 32.0;
    double posZ = (double)packet->zPosition / 32.0;
    
    float yaw = (float)(packet->yaw * 360) / 256.0f;
    float pitch = (float)(packet->pitch * 360) / 256.0f;
    
    Entity* entityCreated = EntityList::createEntity(packet->type, mc->theWorld);
    EntityLivingBase* entityLiving = EntityLivingBase::asLivingBase(entityCreated);
	if (entityLiving == nullptr)
	{
		delete entityCreated;
		return;
	}
    
    entityLiving->serverPosX = packet->xPosition;
    entityLiving->serverPosY = packet->yPosition;
    entityLiving->serverPosZ = packet->zPosition;
    entityLiving->rotationYawHead = (float)(packet->headYaw * 360) / 256.0f;

    // Multipart entities allocate IDs for their parts when constructed. Java
    // shifts those IDs by the same delta as the root entity before replacing
    // the root ID with the server-provided value. Keep this generic so future
    // multipart entities do not need special cases here.
    const std::vector<Entity *> parts = entityLiving->getParts();
    if (!parts.empty())
    {
        const int_t idOffset = JavaArithmetic::intSub(packet->entityId, entityLiving->entityId);
        for (Entity *part : parts)
        {
            if (part != nullptr)
                part->entityId = JavaArithmetic::intAdd(part->entityId, idOffset);
        }
    }

    entityLiving->entityId = packet->entityId;
    entityLiving->setPositionAndRotation(posX, posY, posZ, yaw, pitch);
    entityLiving->motionX = static_cast<double>(packet->velocityX) / 8000.0;
    entityLiving->motionY = static_cast<double>(packet->velocityY) / 8000.0;
    entityLiving->motionZ = static_cast<double>(packet->velocityZ) / 8000.0;
    entityLiving->isMultiplayerEntity = true;
    
    worldClient->addEntityToWorld(packet->entityId, entityLiving);
    
    auto metadata = packet->getMetadata();
    if (!metadata.empty())
    {
        entityLiving->getDataWatcher()->updateWatchedObjectsFromList(metadata, proto61LivingMetadataRemap(entityLiving));
    }
}

void NetClientHandler::handleUpdateTime(Packet4UpdateTime* packet)
{
    if (packet == nullptr || mc == nullptr || mc->theWorld == nullptr)
        return;
    mc->theWorld->func_82738_a(packet->worldAge);
    // Java 1.6.4 WorldClient.setWorldTime: a negative time means the server has
    // doDaylightCycle false; mirror the rule so the client clock stops too.
    long_t time = packet->time;
    if (time < 0)
    {
        time = -time;
        mc->theWorld->getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
    }
    else
    {
        mc->theWorld->getGameRules().setOrCreateGameRule("doDaylightCycle", "true");
    }
    mc->theWorld->setWorldTime(time);
}

void NetClientHandler::handleSpawnPosition(Packet6SpawnPosition* packet)
{
    ChunkCoordinates spawn(packet->xPosition, packet->yPosition, packet->zPosition);
    mc->thePlayer->setPlayerSpawnCoordinate(&spawn);
    
    mc->theWorld->getWorldInfo()->setSpawn(
        packet->xPosition,
        packet->yPosition,
        packet->zPosition
    );
}

void NetClientHandler::handleAttachEntity(Packet39AttachEntity* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    Entity* vehicle = getEntityByID(packet->vehicleEntityId);
    MC_LOG_INFO("net.attach", "attach entity=%d vehicle=%d state=%d found=%d/%d\n",
                (int)packet->entityId, (int)packet->vehicleEntityId, (int)packet->attachState,
                entity != nullptr ? 1 : 0, vehicle != nullptr ? 1 : 0);

    // Java 1.6.4 handleAttachEntity: attachState 1 is a lead (protocol 78 only), held by
    // the vehicle id, or untied when that is -1.
    if (packet->attachState == 1)
    {
        EntityLiving *living = (entity != nullptr && entity->isLiving()) ? dynamic_cast<EntityLiving *>(entity) : nullptr;
        if (living != nullptr)
        {
            if (vehicle != nullptr)
                living->setLeashedToEntity(vehicle, false);
            else
                living->clearLeashed(false, false);
        }
        return;
    }
    
    if (packet->entityId == mc->thePlayer->entityId)
    {
        entity = mc->thePlayer;
    }
    
    if (entity == nullptr)
    {
        return;
    }
    
    // 1.9+ servers (translator) send the whole passenger list each time, so the
    // modern boat's two seats are filled in order and someone already aboard is
    // left alone (mountEntity on the same vehicle would get him off). A 1.6.4
    // server has one rider per vehicle: the old path below.
    if (EntityBoat *boat = dynamic_cast<EntityBoat *>(vehicle))
    {
        if (Packet::clientDrivesVehicle())
        {
            if (entity->ridingEntity != boat && !boat->addPassenger(entity))
                entity->mountEntity(vehicle);
            return;
        }
    }
    
    entity->mountEntity(vehicle);
}

void NetClientHandler::handleEntityStatus(Packet38EntityStatus* packet)
{
    Entity* entity = getEntityByID(packet->entityId);
    
    if (entity != nullptr)
    {
        entity->handleHealthUpdate(packet->entityStatus);
    }
}

Entity* NetClientHandler::getEntityByID(int entityId)
{
    if (entityId == mc->thePlayer->entityId)
    {
        return mc->thePlayer;
    }
    
    Entity *entity = worldClient->getEntityByID(entityId);
#if PLATFORM_PS2
    MC_LOG_TRACE("net.entity", "lookup id=%d found=%d dead=%d attached=%d\n",
        entityId, entity != nullptr, entity != nullptr && entity->isDead, entity != nullptr && entity->addedToChunk);
#endif
    return entity;
}

void NetClientHandler::handleHealth(Packet8UpdateHealth* packet)
{
    if (packet == nullptr || mc == nullptr || mc->thePlayer == nullptr)
        return;

    // Protocol 78 sends a float, 61 a short (already widened in Packet8UpdateHealth).
    mc->thePlayer->setPlayerSPHealth(packet->healthMP);
    FoodStats *foodStats = mc->thePlayer->getFoodStats();
    if (foodStats != nullptr)
    {
        foodStats->setFoodLevel(packet->food);
        foodStats->setFoodSaturationLevel(packet->foodSaturation);
    }
}

void NetClientHandler::handleEntityEffect(Packet41EntityEffect* packet)
{
    if (packet == nullptr)
        return;
    Entity *entity = getEntityByID(packet->entityId);
    EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
    if (living != nullptr)
        living->addPotionEffect(new PotionEffect(packet->effectId, packet->duration, packet->effectAmp));
}

void NetClientHandler::handleRemoveEntityEffect(Packet42RemoveEntityEffect* packet)
{
    if (packet == nullptr)
        return;
    Entity *entity = getEntityByID(packet->entityId);
    EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
    if (living != nullptr)
        living->removePotionEffect(packet->effectId);
}

void NetClientHandler::handleExperience(Packet43Experience* packet)
{
    if (packet != nullptr && mc != nullptr && mc->thePlayer != nullptr)
        mc->thePlayer->setXPStats(packet->experience, packet->experienceTotal, packet->experienceLevel);
}

void NetClientHandler::handleRespawn(Packet9Respawn* packet)
{
    if (packet == nullptr || mc == nullptr || mc->thePlayer == nullptr)
        return;
    XBOX_WATCHDOG_SUBPHASE("worldTick", "handleRespawn");
    const long_t t0 = System::currentTimeMillis();
    const int_t oldDim = mc->thePlayer->dimension;

    if (packet->respawnDimension != mc->thePlayer->dimension)
    {
        terrainDownloaded = false;

        WorldSettings settings(0L, packet->creativeMode, false, false, packet->terrainType);
        worldClient = new WorldClient(this, settings, packet->respawnDimension, packet->difficulty);
        worldClient->multiplayerWorld = true;
        mc->changeWorld1(worldClient);
        mc->thePlayer->dimension = packet->respawnDimension;
        mc->displayGuiScreen(new GuiDownloadTerrain(this));
    }

    mc->respawn(true, packet->respawnDimension, false);
    PlayerControllerMP *controller = dynamic_cast<PlayerControllerMP *>(mc->playerController);
    if (controller != nullptr)
        controller->setCreative(packet->creativeMode == 1);
    applyAdventure17(packet->creativeMode);
    MC_LOG_INFO("net.respawn", "handleRespawn oldDim=%d newDim=%d elapsed=%lldms\n",
                (int)oldDim, (int)packet->respawnDimension,
                (long long)(System::currentTimeMillis() - t0));
}

void NetClientHandler::handleExplosion(Packet60Explosion* packet)
{
    // The blast edits blocks without per-block packets: every column it touches
    // must be resident or a parked copy would come back without the crater.
    if (worldClient != nullptr)
        for (const ChunkPosition &pos : packet->destroyedBlockPositions.valuesInIterationOrder())
            worldClient->ensureColumnUnparked(JavaArithmetic::intShr(pos.x, 4), JavaArithmetic::intShr(pos.z, 4));
    Explosion* explosion = new Explosion(
        mc->theWorld,
        nullptr,
        packet->explosionX,
        packet->explosionY,
        packet->explosionZ,
        packet->explosionSize
    );
    
    for (const ChunkPosition &pos : packet->destroyedBlockPositions.valuesInIterationOrder())
        explosion->destroyedBlockPositions.add({pos.x, pos.y, pos.z});
    explosion->doExplosionB(true);
	delete explosion;
    if (mc != nullptr && mc->thePlayer != nullptr)
    {
        mc->thePlayer->motionX += static_cast<double>(packet->playerVelocityX);
        mc->thePlayer->motionY += static_cast<double>(packet->playerVelocityY);
        mc->thePlayer->motionZ += static_cast<double>(packet->playerVelocityZ);
    }
}

void NetClientHandler::handleOpenWindow(Packet100OpenWindow* packet)
{
    if (packet->inventoryType == 0)
    {
        // Chest
        InventoryBasic* inventory = new InventoryBasic(packet->windowTitle, packet->slotsCount);
        mc->thePlayer->displayGUIChest(inventory);
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 2)
    {
        // Furnace
        TileEntityFurnace* furnace = new TileEntityFurnace();
        mc->thePlayer->displayGUIFurnace(furnace);
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 3)
    {
        // Dispenser
        TileEntityDispenser* dispenser = new TileEntityDispenser();
        mc->thePlayer->displayGUIDispenser(dispenser);
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 1)
    {
        // Crafting table
        EntityPlayerSP* playerSP = mc->thePlayer;
        EntityPlayer* player = playerSP;
        
        mc->thePlayer->displayWorkbenchGUI(
            MathHelper::floor_double(player->posX),
            MathHelper::floor_double(player->posY),
            MathHelper::floor_double(player->posZ)
        );
        
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 4)
    {
        // Enchantment table
        EntityPlayer *player = mc->thePlayer;
        mc->thePlayer->displayGUIEnchantment(
            MathHelper::floor_double(player->posX),
            MathHelper::floor_double(player->posY),
            MathHelper::floor_double(player->posZ));
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 5)
    {
        TileEntityBrewingStand *brewingStand = new TileEntityBrewingStand();
        mc->thePlayer->displayGUIBrewingStand(brewingStand);
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    // 1.5.2 windows from a 1.12 server (translator 340, 26-11).
    else if (packet->inventoryType == 6)
    {
        // Villager: the trades arrive right after in MC|TrList (handleCustomPayload).
        static NpcMerchant *s_merchant = nullptr;
        delete s_merchant;
        s_merchant = new NpcMerchant(mc->thePlayer);
        s_tradeMerchant = s_merchant;
        mc->thePlayer->displayGUIMerchant(s_merchant, packet->windowTitle);
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 7)
    {
        mc->thePlayer->displayGUIBeacon(new TileEntityBeacon());
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 8)
    {
        EntityPlayer *player = mc->thePlayer;
        mc->thePlayer->displayGUIRepair(MathHelper::floor_double(player->posX),
                                        MathHelper::floor_double(player->posY),
                                        MathHelper::floor_double(player->posZ));
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 9)
    {
        mc->thePlayer->displayGUIHopper(new TileEntityHopper());
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 10)
    {
        // Dropper (Java 1.5.2, inherits TileEntityDispenser UI)
        mc->thePlayer->displayGUIDispenser(new TileEntityDropper());
        mc->thePlayer->craftingInventory->windowId = packet->windowId;
    }
    else if (packet->inventoryType == 11)
    {
        // Java 1.6.4 (protocol 78): horse inventory, with the horse's entity id. The screen
        // gets a fresh AnimalChest sized by the server (2, or 17 with a donkey chest).
        Entity *entity = getEntityByID(packet->entityId);
        if (EntityHorse *horse = dynamic_cast<EntityHorse *>(entity))
        {
            s_mpHorseChest.reset(new AnimalChest(packet->windowTitle, packet->useProvidedWindowTitle,
                                                 packet->slotsCount));
            mc->thePlayer->displayGUIHorse(horse, s_mpHorseChest.get());
            if (mc->thePlayer->craftingInventory != nullptr)
                mc->thePlayer->craftingInventory->windowId = packet->windowId;
        }
    }
}

// Java 1.6.4 NetClientHandler.func_110773_a (protocol 78): the server's attribute values
// for a living entity -- the player's walking speed (and sprint modifier), a horse's speed,
// jump strength and max health. Attributes this client never registers are skipped: Java
// creates a placeholder RangedAttribute for them, which nothing on the client reads.
void NetClientHandler::handleUpdateAttributes(Packet44UpdateAttributes &packet)
{
    Entity *entity = getEntityByID(packet.entityId);
    if (entity == nullptr)
        return;
    EntityLivingBase *living = dynamic_cast<EntityLivingBase *>(entity);
    if (living == nullptr)
        return;
    BaseAttributeMap *map = living->getAttributeMap();
    if (map == nullptr)
        return;
    for (const Packet44UpdateAttributes::Snapshot &snap : packet.snapshots)
    {
        AttributeInstance *instance = map->getAttributeInstanceByName(snap.name);
        if (instance == nullptr)
            continue;
        instance->setAttribute(snap.baseValue);
        instance->removeAllModifiers();
        for (const AttributeModifier &mod : snap.modifiers)
            instance->applyModifier(mod);
    }
}

// Java 1.6.4 NetClientHandler.func_142031_a (protocol 78): the server opens the sign editor
// after placing a sign. The tile entity may not have reached the client yet; Java then
// edits a detached one at that position, which is what Packet130 will name anyway.
void NetClientHandler::handleTileEditorOpen(Packet133TileEditorOpen &packet)
{
    if (worldClient == nullptr || mc == nullptr || mc->thePlayer == nullptr)
        return;
    TileEntity *tile = worldClient->getBlockTileEntity(packet.xPosition, packet.yPosition, packet.zPosition);
    if (TileEntitySign *sign = dynamic_cast<TileEntitySign *>(tile))
    {
        mc->thePlayer->displayGUIEditSign(sign);
    }
    else if (tile == nullptr && packet.tileType == 0)
    {
        static std::unique_ptr<TileEntitySign> s_detachedSign;
        s_detachedSign.reset(new TileEntitySign());
        s_detachedSign->worldObj = worldClient;
        s_detachedSign->xCoord = packet.xPosition;
        s_detachedSign->yCoord = packet.yPosition;
        s_detachedSign->zCoord = packet.zPosition;
        mc->thePlayer->displayGUIEditSign(s_detachedSign.get());
    }
}

IMerchant *NetClientHandler::s_tradeMerchant = nullptr;

void NetClientHandler::handleCustomPayload(Packet250CustomPayload &packet)
{
    // Villager trades, Java 1.5.2 format: int window, byte count, then per trade
    // stack buy, stack sell, bool hasSecond, [stack buy2], bool disabled.
    if (packet.channel != "MC|TrList" || s_tradeMerchant == nullptr || packet.data.size() < 5)
        return;
    try
    {
        std::string bytes(reinterpret_cast<const char *>(packet.data.data()), packet.data.size());
        std::istringstream is(bytes);
        IOUtil::readInt(is); // window id
        const int count = IOUtil::readByte(is) & 0xFF;
        MerchantRecipeList *list = new MerchantRecipeList();
        for (int i = 0; i < count; i++)
        {
            ItemStack *buy = packet.readStackFrom(is);
            ItemStack *sell = packet.readStackFrom(is);
            ItemStack *buy2 = nullptr;
            if (IOUtil::readByte(is) != 0)
                buy2 = packet.readStackFrom(is);
            IOUtil::readByte(is); // disabled (kept usable: the server refuses it anyway)
            if (buy != nullptr && sell != nullptr)
                list->add(new MerchantRecipe(buy, buy2, sell));
        }
        s_tradeMerchant->setRecipes(list);
    }
    catch (...)
    {
    }
}

void NetClientHandler::handleSetSlot(Packet103SetSlot* packet)
{
    if (packet == nullptr)
        return;

    MC_LOG_WARN("dupe", "RX SetSlot win=%d slot=%d\n", packet->windowId, packet->itemSlot);

    if (packet->windowId == -1)
    {
        ItemStack *oldStack = mc->thePlayer->inventory->getItemStack();
        ItemStack *newStack = packet->releaseItemStack();
        mc->thePlayer->inventory->setItemStack(newStack);
        if (oldStack != newStack)
            delete oldStack;
    }
    else if (packet->windowId == 0 && packet->itemSlot >= 36 && packet->itemSlot < 45)
    {
        Slot *slot = mc->thePlayer->inventorySlots->getSlot(packet->itemSlot);
        ItemStack *oldStack = slot->getStack();
        ItemStack *newStack = packet->releaseItemStack();
        if (newStack != nullptr &&
            (oldStack == nullptr || oldStack->stackSize < newStack->stackSize))
        {
            newStack->animationsToGo = 5;
        }
        slot->putStack(newStack);
        // Server value is now the known value (see Container::markSlotSynced).
        mc->thePlayer->inventorySlots->markSlotSynced(packet->itemSlot);
    }
    else if (packet->windowId == 0)
    {
        // Window 0 is always the player's own inventory (ContainerPlayer). While the creative
        // screen is open craftingInventory is the ContainerCreative, which also has windowId 0,
        // so the branch below wrote these slots into the creative item list: a server echo for
        // slot 0 (crafting result) wiped the stone at the top-left of the list, and slots 9-35
        // (picked-up mob drops) replaced and freed list stacks the GUI still pointed at. Java
        // 1.6.4 skips window 0 when the creative list is open; sending it to the real player
        // inventory keeps the main inventory in sync as well (17-12, 1.20.1 server).
        Container *own = mc->thePlayer->inventorySlots;
        ItemStack *newStack = packet->releaseItemStack();
        if (own != nullptr && packet->itemSlot >= 0 && (size_t)packet->itemSlot < own->slots.size())
        {
            own->getSlot(packet->itemSlot)->putStack(newStack);
            own->markSlotSynced(packet->itemSlot);
        }
        else
            delete newStack;
    }
    else if (packet->windowId == mc->thePlayer->craftingInventory->windowId)
    {
        Container *container = mc->thePlayer->craftingInventory;
        if (packet->itemSlot >= 0 && (size_t)packet->itemSlot < container->slots.size())
        {
            Slot *slot = container->getSlot(packet->itemSlot);
            ItemStack *newStack = packet->releaseItemStack();
            slot->putStack(newStack);
        }
    }
}


void NetClientHandler::handleTransaction(Packet106Transaction* packet)
{
    MC_LOG_WARN("dupe", "RX Transaction win=%d action=%d accepted=%d\n", packet->windowId, (int)packet->action, (int)packet->accepted);
    Container* container = nullptr;
    
    if (packet->windowId == 0)
    {
        container = mc->thePlayer->inventorySlots;
    }
    else if (packet->windowId == mc->thePlayer->craftingInventory->windowId)
    {
        container = mc->thePlayer->craftingInventory;
    }
    
    if (container != nullptr)
    {
        if (packet->accepted)
        {
            container->updateTransaction(packet->action);
        }
        else
        {
            container->onTransactionResponse(packet->action);
            addToSendQueue(new Packet106Transaction(packet->windowId, packet->action, true));
        }
    }
}

void NetClientHandler::handleWindowItems(Packet104WindowItems* packet)
{
    if (packet == nullptr)
        return;

    Container *container = nullptr;
    if (packet->windowId == 0)
        container = mc->thePlayer->inventorySlots;
    else if (packet->windowId == mc->thePlayer->craftingInventory->windowId)
        container = mc->thePlayer->craftingInventory;

    if (container == nullptr)
        return;

    size_t count = std::min(packet->itemStack.size(), container->slots.size());
    for (size_t i = 0; i < count; ++i)
    {
        Slot *slot = container->getSlot((int_t)i);
        ItemStack *newStack = packet->releaseItemStack(i);
        slot->putStack(newStack);
    }
    // Entries beyond the real container size remain owned by the packet and
    // are released by Packet104WindowItems::~Packet104WindowItems().
}


void NetClientHandler::handleSignUpdate(Packet130UpdateSign* packet)
{
    if (packet == nullptr || mc == nullptr || mc->theWorld == nullptr)
        return;
    if (worldClient != nullptr)
        worldClient->ensureColumnUnparked(JavaArithmetic::intShr(packet->xPosition, 4),
                                          JavaArithmetic::intShr(packet->zPosition, 4));

    if (!mc->theWorld->blockExists(packet->xPosition, packet->yPosition, packet->zPosition))
    {
        if (worldClient != nullptr)
        {
            worldClient->deferSignUpdate(packet->xPosition, packet->yPosition,
                                         packet->zPosition, packet->signLines);
        }
        return;
    }

    TileEntity* tileEntity = mc->theWorld->getBlockTileEntity(
        packet->xPosition,
        packet->yPosition,
        packet->zPosition
    );

    TileEntitySign* sign = dynamic_cast<TileEntitySign*>(tileEntity);

    if (sign != nullptr && sign->isEditable())
    {
        for (int i = 0; i < 4; i++)
        {
            sign->signText[i] = packet->signLines[i];
        }

        sign->onInventoryChanged();
        if (worldClient != nullptr)
        {
            worldClient->dropDeferredSignUpdate(packet->xPosition, packet->yPosition,
                                                packet->zPosition);
        }
    }
}

void NetClientHandler::handleTileEntityData(Packet132TileEntityData* packet)
{
    if (packet == nullptr || mc == nullptr || mc->theWorld == nullptr)
        return;
    if (worldClient != nullptr)
        worldClient->ensureColumnUnparked(JavaArithmetic::intShr(packet->xPosition, 4),
                                          JavaArithmetic::intShr(packet->zPosition, 4));
    if (!mc->theWorld->blockExists(packet->xPosition, packet->yPosition, packet->zPosition))
        return;

    TileEntity *tileEntity = mc->theWorld->getBlockTileEntity(packet->xPosition, packet->yPosition, packet->zPosition);
    if (tileEntity == nullptr)
        return;

    if (packet->customParamNbt != nullptr)
    {
        // Java 1.5.2 NetClientHandler.java:1032: NBT updates for Spawner(1), CommandBlock(2), Beacon(3), Skull(4).
        if ((packet->actionType == 1 && dynamic_cast<TileEntityMobSpawner *>(tileEntity) != nullptr) ||
            (packet->actionType == 2 && dynamic_cast<TileEntityCommandBlock *>(tileEntity) != nullptr) ||
            (packet->actionType == 3 && dynamic_cast<TileEntityBeacon *>(tileEntity) != nullptr) ||
            (packet->actionType == 4 && dynamic_cast<TileEntitySkull *>(tileEntity) != nullptr) ||
            // Java 1.7.10: what the flower pot holds left the metadata for its tile entity.
            (packet->actionType == 5 && dynamic_cast<TileEntityFlowerPot *>(tileEntity) != nullptr))
        {
            tileEntity->readFromNBT(packet->customParamNbt);
            // Same block, new content: nothing else rebuilds the section that draws the plant.
            if (packet->actionType == 5)
                mc->theWorld->markBlockNeedsUpdate(packet->xPosition, packet->yPosition, packet->zPosition);
            return;
        }
    }

    TileEntityMobSpawner *spawner = dynamic_cast<TileEntityMobSpawner *>(tileEntity);
    if (spawner != nullptr && packet->actionType == 1 && packet->customParam1 > 0)
        spawner->setMobID(EntityList::getStringFromID(packet->customParam1));
}

void NetClientHandler::handleUpdateProgressbar(Packet105UpdateProgressbar* packet)
{
    if (mc->thePlayer->craftingInventory != nullptr &&
        mc->thePlayer->craftingInventory->windowId == packet->windowId)
    {
        mc->thePlayer->craftingInventory->updateProgressBar(
            packet->progressBar,
            packet->progressBarValue
        );
    }
}

void NetClientHandler::handlePlayerInventory(Packet5PlayerInventory* packet)
{
    if (packet == nullptr)
        return;
    Entity* entity = getEntityByID(packet->entityID);
    
    if (entity != nullptr)
    {
        if (entity->isLiving())
        {
            // Java 1.5.2 (proto 61): preserves full ItemStack including NBT/enchantments/dyed armor.
            static_cast<EntityLivingBase *>(entity)->setCurrentItemOrArmor(packet->slot, packet->releaseItemSlot());
        }
        else
        {
            entity->outfitWithItem(packet->slot, packet->itemID, packet->itemDamage);
        }
    }
}

void NetClientHandler::handleCloseWindow(Packet101CloseWindow* packet)
{
    mc->thePlayer->closeScreen();
}

void NetClientHandler::handleNotePlay(Packet54PlayNoteBlock* packet)
{
    mc->theWorld->playNoteAt(
        packet->xLocation,
        packet->yLocation,
        packet->zLocation,
        packet->instrumentType,
        packet->pitch
    );
}

void NetClientHandler::handleBedEvent(Packet70Bed* packet)
{
    int eventType = packet->bedState;

    if (eventType >= 0 && eventType < Packet70Bed::bedMessageCount &&
        !Packet70Bed::bedMessages[eventType].empty())
    {
        mc->thePlayer->addChatMessage(Packet70Bed::bedMessages[eventType]);
    }

    if (eventType == 1)
    {
        worldClient->getWorldInfo()->setRaining(true);
        worldClient->setRainStrength(1.0f);
    }
    else if (eventType == 2)
    {
        worldClient->getWorldInfo()->setRaining(false);
        worldClient->setRainStrength(0.0f);
    }
    else if (eventType == 3)
    {
        PlayerControllerMP *controller = dynamic_cast<PlayerControllerMP *>(mc->playerController);
        if (controller != nullptr)
            controller->setCreative(packet->gameMode == 1);
        applyAdventure17(packet->gameMode);
    }
    else if (eventType == 4)
    {
        mc->displayGuiScreen(new GuiWinGame());
    }
    else if (eventType == 6)
    {
        worldClient->playSoundAtEntity(mc->thePlayer, "random.successful_hit", 0.18f, 0.45f);
    }
}

void NetClientHandler::handleMapData(Packet131MapData* packet)
{
    if (packet->itemId == Item::mapItem->shiftedIndex)
    {
        MapData *mapdata = ItemMap::getMapData(packet->mapId, mc->theWorld);
        if (mapdata != nullptr)
            mapdata->handleMapPacket(packet->data);
    }
    else
    {
        MC_LOG_WARN("network", "Unknown itemid: %d\n", packet->mapId);
    }
}

void NetClientHandler::handleDoorChange(Packet61DoorChange* packet)
{
    // playAuxSFX(type, x, y, z, data): doorType = soundType, doorState = soundData
    mc->theWorld->playAuxSFX(
        packet->soundType,
        packet->xPosition,
        packet->yPosition,
        packet->zPosition,
        packet->soundData
    );
}

void NetClientHandler::handleStatistic(Packet200Statistic* packet)
{
    EntityClientPlayerMP* clientPlayer = (mc->thePlayer->getEntityClassID() == EntityClientPlayerMP::CLASS_ID) ? static_cast<EntityClientPlayerMP*>(mc->thePlayer) : nullptr;
    
    if (clientPlayer != nullptr)
    {
        clientPlayer->incrementStat(
            StatList::getStatById(packet->statId),
            packet->amount
        );
    }
}

void NetClientHandler::handlePlayerInfo(Packet201PlayerInfo* packet)
{
    if (packet == nullptr)
        return;

    auto found = playerInfoMap.find(packet->playerName);
    if (found == playerInfoMap.end() && packet->isConnected)
    {
        auto info = std::make_unique<GuiPlayerInfo>(packet->playerName);
        GuiPlayerInfo *raw = info.get();
        playerInfoMap.emplace(packet->playerName, std::move(info));
        playerNames.push_back(raw);
        found = playerInfoMap.find(packet->playerName);
    }

    if (found != playerInfoMap.end() && !packet->isConnected)
    {
        GuiPlayerInfo *raw = found->second.get();
        playerNames.erase(std::remove(playerNames.begin(), playerNames.end(), raw), playerNames.end());
        playerInfoMap.erase(found);
        return;
    }

    if (packet->isConnected && found != playerInfoMap.end())
        found->second->responseTime = packet->ping;
}

void NetClientHandler::handlePlayerAbilities(Packet202PlayerAbilities* packet)
{
    if (packet == nullptr || mc == nullptr || mc->thePlayer == nullptr)
        return;
    mc->thePlayer->capabilities.isFlying = packet->isFlying;
    mc->thePlayer->capabilities.isCreativeMode = packet->isCreativeMode;
    mc->thePlayer->capabilities.disableDamage = packet->disableDamage;
    mc->thePlayer->capabilities.allowFlying = packet->allowFlying;
    mc->thePlayer->capabilities.flySpeed = packet->flySpeed;
    mc->thePlayer->capabilities.walkSpeed = packet->walkSpeed;
}

void NetClientHandler::handleServerAuthData(Packet253ServerAuthData &packet)
{
    // Java 1.5.2 (proto 61) native login encryption handshake (NetClientHandler.java:1497-1547):
    // even offline-mode ("-") servers perform RSA + AES-128-CFB8 key exchange.
    if (netManager == nullptr || mc == nullptr || mc->session == nullptr)
        return;

    auto enc = std::make_unique<EncryptionAdapter_189>();
    if (!enc->setupEncryptionRaw(
            reinterpret_cast<const uint8_t *>(packet.serverId.data()), packet.serverId.size(),
            reinterpret_cast<const uint8_t *>(packet.publicKeyDer.data()), packet.publicKeyDer.size(),
            reinterpret_cast<const uint8_t *>(packet.verifyToken.data()), packet.verifyToken.size(),
            true))
    {
        netManager->networkShutdown("disconnect.genericReason", {"Failed to initialize 1.5.2 encryption"});
        return;
    }

    if (packet.serverId != "-")
    {
        // Legacy session.minecraft.net/game/joinserver.jsp is retired; use Mojang sessionserver via MicrosoftAccounts.
        std::string authErr;
        if (!MicrosoftAccounts::joinServer(enc->sessionHash(), authErr))
        {
            netManager->networkShutdown("disconnect.loginFailedInfo",
                                        {authErr.empty() ? "Authentication failed" : authErr});
            return;
        }
    }

    // Parse [u16 len][encSecret][u16 len][encToken] prepared by setupEncryptionRaw(..., shortLengths=true).
    const std::vector<uint8_t> &resp = enc->encryptionResponse();
    if (resp.size() < 4)
    {
        netManager->networkShutdown("disconnect.genericReason", {"Invalid 1.5.2 encryption response"});
        return;
    }
    const std::size_t secretLen = (static_cast<std::size_t>(resp[0]) << 8) | resp[1];
    if (resp.size() < 2 + secretLen + 2)
    {
        netManager->networkShutdown("disconnect.genericReason", {"Truncated 1.5.2 encrypted secret"});
        return;
    }
    const std::size_t tokenOff = 2 + secretLen;
    const std::size_t tokenLen = (static_cast<std::size_t>(resp[tokenOff]) << 8) | resp[tokenOff + 1];
    if (resp.size() < tokenOff + 2 + tokenLen)
    {
        netManager->networkShutdown("disconnect.genericReason", {"Truncated 1.5.2 encrypted token"});
        return;
    }
    std::vector<byte_t> encSecret(resp.begin() + 2, resp.begin() + 2 + secretLen);
    std::vector<byte_t> encToken(resp.begin() + tokenOff + 2, resp.begin() + tokenOff + 2 + tokenLen);

    netManager->setNativeEncryption(std::move(enc));
    addToSendQueue(new Packet252SharedKey(std::move(encSecret), std::move(encToken)));
}

void NetClientHandler::handleSharedKey(Packet252SharedKey &)
{
    // Java 1.5.2 NetClientHandler.java:1554: encryption is active; request login spawn.
    addToSendQueue(new Packet205ClientCommand(0));
}

void NetClientHandler::handleBlockItemSwitch(Packet16BlockItemSwitch &packet)
{
    if (mc != nullptr && mc->thePlayer != nullptr && mc->thePlayer->inventory != nullptr &&
        packet.id >= 0 && packet.id < 9)
    {
        mc->thePlayer->inventory->currentItem = packet.id;
    }
}

void NetClientHandler::handleBlockDestroy(Packet55BlockDestroy &packet)
{
    // Only the native 1.7.10 connection so far: the older servers never showed them here.
    if (Packet::isJava17() && mc->renderGlobal != nullptr)
        mc->renderGlobal->destroyBlockPartially(packet.entityId, packet.posX, packet.posY, packet.posZ, packet.destroyedStage);
}

void NetClientHandler::handleMapChunks(Packet56MapChunks &packet)
{
    if (worldClient == nullptr)
        return;

    const bool ok = packet.forEachColumn(
        [this](const Packet56MapChunks::ColumnMeta &meta, const byte_t *colData, std::size_t colLen, bool hasSky)
        {
            mapChunkCount++;
            const int_t primaryMask = meta.primaryMask & 0xffff;
            const int_t addMask = meta.addMask & 0xffff;
            // Packet56 always carries whole columns: drop any parked copy.
            worldClient->forgetParkedColumn(meta.chunkX, meta.chunkZ);

#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
            const bool keepChunk = worldClient->shouldKeepChunk(meta.chunkX, meta.chunkZ);
            Chunk *existing = worldClient->getChunkFromChunkCoords(meta.chunkX, meta.chunkZ);
            const bool resident = existing != nullptr && !existing->isEmptyChunk();
            if (!keepChunk || !resident)
            {
                // Re-compress only this single column (~10-20 KB) for PS2 deferred chunk cache.
                uLongf bound = compressBound(static_cast<uLong>(colLen));
                std::vector<byte_t> comp(bound);
                if (compress2(reinterpret_cast<Bytef *>(comp.data()), &bound,
                              reinterpret_cast<const Bytef *>(colData), static_cast<uLong>(colLen),
                              Z_BEST_SPEED) == Z_OK)
                {
                    comp.resize(bound);
                    worldClient->cacheCompressedChunk(meta.chunkX, meta.chunkZ, true,
                                                      primaryMask, addMask, std::move(comp), hasSky);
                }
                return;
            }
#endif
            int_t yMinBlocks = 0;
            int_t yMaxBlocks = WorldHeight::HEIGHT;
            if (primaryMask != 0)
            {
                int_t lo = 0;
                while (((primaryMask >> lo) & 1) == 0) ++lo;
                int_t hi = 15;
                while (((primaryMask >> hi) & 1) == 0) --hi;
                yMinBlocks = JavaArithmetic::intShl(lo, 4);
                yMaxBlocks = std::min<int_t>(WorldHeight::HEIGHT, JavaArithmetic::intShl(hi + 1, 4));
            }

            worldClient->invalidateBlockReceiveRegion(
                JavaArithmetic::intShl(meta.chunkX, 4), yMinBlocks, JavaArithmetic::intShl(meta.chunkZ, 4),
                JavaArithmetic::intAdd(JavaArithmetic::intShl(meta.chunkX, 4), 15), yMaxBlocks,
                JavaArithmetic::intAdd(JavaArithmetic::intShl(meta.chunkZ, 4), 15));

            Chunk *chunk = worldClient->getChunkFromChunkCoords(meta.chunkX, meta.chunkZ);
            if (chunk == nullptr || chunk->isEmptyChunk())
            {
                worldClient->doPreChunk(meta.chunkX, meta.chunkZ, true);
                chunk = worldClient->getChunkFromChunkCoords(meta.chunkX, meta.chunkZ);
            }
            if (chunk == nullptr || chunk->isEmptyChunk())
                return;

            if (!chunk->func_48494_a(colData, colLen, primaryMask, addMask, true, nullptr, hasSky))
                return;

            worldClient->markBlocksDirty(
                JavaArithmetic::intShl(meta.chunkX, 4), yMinBlocks, JavaArithmetic::intShl(meta.chunkZ, 4),
                JavaArithmetic::intAdd(JavaArithmetic::intShl(meta.chunkX, 4), 15), yMaxBlocks,
                JavaArithmetic::intAdd(JavaArithmetic::intShl(meta.chunkZ, 4), 15));

            if (dynamic_cast<WorldProviderSurface *>(worldClient->worldProvider) == nullptr)
                chunk->resetRelightChecks();
        });

    if (!ok && netManager != nullptr)
        netManager->networkShutdown("disconnect.genericReason", {"Invalid bulk chunk data"});
}

void NetClientHandler::handleLevelSound(Packet62LevelSound &packet)
{
    if (mc == nullptr || mc->theWorld == nullptr || packet.soundName.empty())
        return;
    // User 15-12: opening a chest on a server sounded twice. TileEntityChest
    // already plays random.chestopen/chestclosed here when the lid moves (driven
    // by the server's block event); the server's own copy of that sound arrives
    // a few ticks later as an echo. Drop the network copy when it comes from a chest.
    if (packet.soundName == "random.chestopen" || packet.soundName == "random.chestclosed")
    {
        const int_t id = mc->theWorld->getBlockId(MathHelper::floor_double(packet.getEffectX()),
                                                  MathHelper::floor_double(packet.getEffectY()),
                                                  MathHelper::floor_double(packet.getEffectZ()));
        if ((Block::chest != nullptr && id == Block::chest->blockID) ||
            (Block::chestTrapped != nullptr && id == Block::chestTrapped->blockID) ||
            (Block::enderChest != nullptr && id == Block::enderChest->blockID))
            return;
    }
    // Java 1.6.4 renamed the villager sounds (mob.villager.idle/hit/death); our sound3 pool
    // keeps the 1.5.2 file names, the same recordings, as EntityVillager uses locally. A 1.6.4
    // server sends the new names, which found no file, so villagers were silent online.
    std::string soundName = packet.soundName;
    if (soundName == "mob.villager.idle")
        soundName = "mob.villager.default";
    else if (soundName == "mob.villager.hit")
        soundName = "mob.villager.defaulthurt";
    else if (soundName == "mob.villager.death")
        soundName = "mob.villager.defaultdeath";
    mc->theWorld->playSoundEffect(
        packet.getEffectX(), packet.getEffectY(), packet.getEffectZ(),
        soundName, packet.volume, packet.getPitch());
}

void NetClientHandler::handleWorldParticles(Packet63WorldParticles &packet)
{
    if (worldClient == nullptr || packet.particleName.empty())
        return;
    if (packet.quantity == 0)
    {
        const double vx = static_cast<double>(packet.speed * packet.offsetX);
        const double vy = static_cast<double>(packet.speed * packet.offsetY);
        const double vz = static_cast<double>(packet.speed * packet.offsetZ);
        worldClient->spawnParticle(packet.particleName,
                                   packet.posX, packet.posY, packet.posZ, vx, vy, vz);
        return;
    }
    const int_t count = std::min<int_t>(packet.quantity, 64);
    for (int_t i = 0; i < count; ++i)
    {
        const double ox = rand.nextGaussian() * static_cast<double>(packet.offsetX);
        const double oy = rand.nextGaussian() * static_cast<double>(packet.offsetY);
        const double oz = rand.nextGaussian() * static_cast<double>(packet.offsetZ);
        const double vx = rand.nextGaussian() * static_cast<double>(packet.speed);
        const double vy = rand.nextGaussian() * static_cast<double>(packet.speed);
        const double vz = rand.nextGaussian() * static_cast<double>(packet.speed);
        worldClient->spawnParticle(packet.particleName,
                                   packet.posX + ox, packet.posY + oy, packet.posZ + oz,
                                   vx, vy, vz);
    }
}

void NetClientHandler::handleAutoComplete(Packet203AutoComplete &packet)
{
    (void)packet;
}

void NetClientHandler::handleTabComplete17(protocol::java17::PacketTabComplete17 &packet)
{
    if (autocompletePending > 0 && --autocompletePending > 0)
        return; // the player has asked again since
    if (GuiChat *chatScreen = dynamic_cast<GuiChat *>(mc->currentScreen))
        chatScreen->onAutocompleteResponse(packet.matches, autocompleteReplyLost);
}

void NetClientHandler::requestAutocomplete(const std::string &text)
{
    ++autocompletePending;
    addToSendQueue(new Packet203AutoComplete(text));
}

void NetClientHandler::sendClientStatus(int_t status)
{
    addToSendQueue(new Packet205ClientCommand(status));
}

void NetClientHandler::autocompleteLost()
{
    autocompletePending = 0;
    autocompleteReplyLost = true;
}

void NetClientHandler::handleWeatherStrength17(protocol::java17::PacketWeatherStrength17 &packet)
{
    if (worldClient != nullptr)
        worldClient->setServerWeatherStrength(packet.thunder, packet.strength);
}

void NetClientHandler::handleStatistics17(protocol::java17::PacketStatistics17 &packet)
{
    // Java 1.7.10 NetHandlerPlayClient.handleStatistics: a notice for each achievement that
    // was not in the server's record before, except in the first list after joining. They stay
    // out of this console's own statistics file, which Java does not touch either; the
    // statistics and achievements screens show this record while connected.
    bool anyAchievement = false;
    for (const auto &value : packet.values)
    {
        StatBase *stat = StatList::getStatByName(value.first);
        if (stat == nullptr)
            continue; // stat.horseOneCm and what a modified server adds
        if (stat->isAchievement() && value.second > 0)
        {
            if (serverStatisticsStarted && serverStatistics->writeStat(stat) == 0)
            {
                if (mc->guiAchievement != nullptr)
                    mc->guiAchievement->queueTakenAchievement(static_cast<Achievement *>(stat));
                if (stat == AchievementList::openInventory)
                    sendClientSettings(); // Java saves its options here, and saving them sends them
            }
            if (stat == AchievementList::openInventory)
                inventoryHint = false;
            anyAchievement = true;
        }
        serverStatistics->setStat(stat, value.second);
    }
    if (!serverStatisticsStarted && !anyAchievement)
        inventoryHint = true;
    serverStatisticsStarted = true;
    if (GuiStats *screen = dynamic_cast<GuiStats *>(mc->currentScreen))
        screen->doneLoading();
    else if (GuiAchievements *achievements = dynamic_cast<GuiAchievements *>(mc->currentScreen))
        achievements->doneLoading();
}

void NetClientHandler::handleSetObjective(Packet206SetObjective &packet)
{
    if (worldClient == nullptr)
        return;
    Scoreboard *sb = worldClient->getScoreboard();
    if (sb == nullptr)
        return;
    ScoreObjectiveCriteria::initialize();

    if (packet.change == 0)
    {
        ScoreObjective *obj = sb->getObjective(packet.objectiveName);
        if (obj == nullptr)
            obj = sb->addScoreObjective(packet.objectiveName, ScoreObjectiveCriteria::DUMMY);
        if (obj != nullptr)
            obj->setDisplayName(packet.objectiveDisplayName);
    }
    else
    {
        ScoreObjective *obj = sb->getObjective(packet.objectiveName);
        if (obj != nullptr)
        {
            if (packet.change == 1)
                sb->removeObjective(obj);
            else if (packet.change == 2)
                obj->setDisplayName(packet.objectiveDisplayName);
        }
    }
}

void NetClientHandler::handleSetScore(Packet207SetScore &packet)
{
    if (worldClient == nullptr)
        return;
    Scoreboard *sb = worldClient->getScoreboard();
    if (sb == nullptr)
        return;

    if (packet.updateOrRemove == 0)
    {
        ScoreObjective *obj = sb->getObjective(packet.scoreName);
        if (obj != nullptr)
        {
            Score *score = sb->getValueFromObjective(packet.itemName, obj);
            if (score != nullptr)
                score->setScorePoints(packet.value);
        }
    }
    else if (packet.updateOrRemove == 1)
    {
        sb->resetPlayerScores(packet.itemName);
    }
}

void NetClientHandler::handleSetDisplayObjective(Packet208SetDisplayObjective &packet)
{
    if (worldClient == nullptr)
        return;
    Scoreboard *sb = worldClient->getScoreboard();
    if (sb == nullptr)
        return;

    if (packet.scoreName.empty())
    {
        sb->setObjectiveInDisplaySlot(packet.scoreboardPosition, nullptr);
    }
    else
    {
        ScoreObjective *obj = sb->getObjective(packet.scoreName);
        sb->setObjectiveInDisplaySlot(packet.scoreboardPosition, obj);
    }
}

void NetClientHandler::handleSetPlayerTeam(Packet209SetPlayerTeam &packet)
{
    if (worldClient == nullptr)
        return;
    Scoreboard *sb = worldClient->getScoreboard();
    if (sb == nullptr)
        return;

    ScorePlayerTeam *team = nullptr;
    if (packet.mode == 0)
    {
        team = sb->getTeam(packet.teamName);
        if (team == nullptr)
            team = sb->createTeam(packet.teamName);
    }
    else
    {
        team = sb->getTeam(packet.teamName);
    }
    if (team == nullptr)
        return;

    if (packet.mode == 0 || packet.mode == 2)
    {
        team->setTeamName(packet.teamDisplayName);
        team->setNamePrefix(packet.teamPrefix);
        team->setNameSuffix(packet.teamSuffix);
        team->unpackFriendlyFlags(packet.friendlyFire);
    }
    if (packet.mode == 0 || packet.mode == 3)
    {
        for (const jstring &player : packet.playerNames)
            sb->addPlayerToTeam(player, team);
    }
    if (packet.mode == 4)
    {
        for (const jstring &player : packet.playerNames)
            sb->removePlayerFromTeam(player, team);
    }
    if (packet.mode == 1)
    {
        sb->removeTeam(team);
    }
}

bool NetClientHandler::isServerHandler()
{
    return false;
}
