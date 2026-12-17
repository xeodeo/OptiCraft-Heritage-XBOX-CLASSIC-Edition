#pragma once

#include "mods/IMod.h"
#include "mods/adminmode/AdminHooks.h"
#include "mods/adminmode/AdminMiner.h"

#include <string>
#include <vector>

class Minecraft;
class World;
class Entity;
class EntityLivingBase;
class EntityPlayer;
class EntityPlayerSP;
class MovementInput;

// "Admin mode (testing)" (encargo 122): the Nodus 1.5.2 client modules (Fly,
// NoFall, FullBright, Freecam, Nuker, ESP...) as one catalog mod for testing
// the game with a controller. Works in any world or server, no op needed
// (Nuker and Build only in a local world: they write client-side blocks).
// Dupe: direct in a local world; on a server it sends /optidupe (OptiDupe plugin). X-Ray and waypoints are the existing X-Ray and Minimap mods.
class AdminModeMod : public IMod
{
public:
    AdminModeMod();
    static AdminModeMod *getInstance();

    std::string getId() const override { return "adminmode"; }
    std::string getName() const override;
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override;
    std::string getAuthor() const override { return "OptiCraft (Nodus 1.5.2)"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool enabled) override;

    bool hasConfigScreen() const override { return true; }
    GuiScreen *createConfigScreen(GuiScreen *parent) override;

    void onInit(Minecraft *mc) override;
    void onTick() override;
    void onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick) override;

    // Module table used by the menu.
    static int moduleCount() { return AdminHooks::COUNT; }
    static std::string moduleName(int m);
    static std::string moduleDesc(int m);
    static int optionCount(int m);
    static std::string optionLabel(int m, int opt);
    static bool localWorldOnly(int m);

    bool moduleState(int m) const { return m >= 0 && m < AdminHooks::COUNT && m_state[m]; }
    void setModuleState(int m, bool on);
    int moduleOption(int m) const { return (m >= 0 && m < AdminHooks::COUNT) ? m_option[m] : 0; }
    void setModuleOption(int m, int opt);
    void allOff();
    // True when the current world lets the modules run (local world, or op on the server).
    bool worldAllowed() const { return m_allowed; }
    bool inWorld() const;
    void saveConfig();

    // Hook back-ends.
    float highJumpFactor() const;
    bool fastBreakInstant() const { return m_option[AdminHooks::FastBreak] == 1; }
    bool noRenderItems() const { return m_option[AdminHooks::NoRender] == 1; }
    void onBlockPlaced(int x, int y, int z, int side);
    void renderWorldOverlay(float partialTicks);
    void applyMinerMovement(EntityPlayerSP *p, MovementInput *input);
    // NoFall "water bucket" mode (SalHack): water under you before landing, picked up after.
    void tickNoFallBucket(EntityPlayerSP *p);
    int m_bucketStage = 0;   // 0 idle, 1 aiming down, 2 water placed (pick up after landing)
    int m_bucketSlot = -1, m_bucketPrevSlot = -1, m_bucketWait = 0;

    // Wurst 7.58 hooks (see AdminHooks.h).
    bool fakeRotation(const Entity *p, float &yaw, float &pitch);
    void postMotion(EntityPlayerSP *p);
    bool noFallStatusPacket(EntityPlayerSP *p);
    float reachDistance() const;
    double antiKickPacketY(EntityPlayerSP *p, bool &forcePosition);

private:
    void loadConfig();
    std::string configPath() const;
    void refreshFlags();
    void onModuleChanged(int m, bool on);
    void restoreModule(int m);
    void handleMenuCombo();
    void openMenu(int playerIndex);

    void tickPlayer(EntityPlayerSP *p, bool primary);
    void tickCombat(EntityPlayerSP *p);
    void tickPrimary(EntityPlayerSP *p);
    void tickNuker(EntityPlayerSP *p, bool attackEdge);
    void tickBlockEsp(EntityPlayerSP *p);
    void tickNotifications(EntityPlayerSP *p);
    void tickAutoEnchant(EntityPlayerSP *p);
    void doDupe(EntityPlayerSP *p, int mode);
    void serverDupeNoPlugin(EntityPlayerSP *p, int mode);

    bool isTarget(EntityPlayerSP *p, Entity *e, int mode) const;
    EntityLivingBase *nearestTarget(EntityPlayerSP *p, double range, int mode, bool needVisible) const;
    void faceEntity(EntityPlayerSP *p, Entity *t, double extraY) const;
    void attack(EntityPlayerSP *p, Entity *t);
    // Wurst Killaura/TriggerBot/Fly/Speed/Scaffold/AutoArmor.
    void tickKillaura(EntityPlayerSP *p, int idx);
    void tickTriggerBot(EntityPlayerSP *p, int idx);
    void tickFly(EntityPlayerSP *p, int idx);
    void tickSpeed(EntityPlayerSP *p);
    void tickStrafe(EntityPlayerSP *p);
    void tickAntiKick(EntityPlayerSP *p, int idx);
    void tickScaffold(EntityPlayerSP *p, int idx);
    void tickAutoArmor(EntityPlayerSP *p);
    void resetAuraTimer(int idx);
    void lookAt(int idx, EntityPlayerSP *p, double x, double y, double z);
    double auraRange() const;
    void chat(const std::string &es, const std::string &en);

    Minecraft *m_mc;
    bool m_enabled;
    bool m_allowed;
    bool m_state[AdminHooks::COUNT];
    int m_option[AdminHooks::COUNT];
    bool m_prevOn[AdminHooks::COUNT];
    World *m_lastWorld;
    bool m_blockedWarned;
    bool m_menuComboWasPressed;
    int m_tick;

    // Freecam: where the body stays.
    bool m_freecamSaved;
    double m_fcX, m_fcY, m_fcZ;
    float m_fcYaw, m_fcPitch;
    bool m_fcWasFlying, m_fcAllowFlying, m_fcNoDamage;

    // Input edges (player 1).
    bool m_attackWasDown;
    bool m_useWasDown;
    bool m_autoMineForcing;

    int m_combatCooldown[2];
    // Killaura (Wurst AttackSpeedSliderSetting): ms left until the next hit, reset with a
    // gaussian offset every hit so the clicks are never evenly spaced.
    int m_auraTimerMs[2] = {0, 0};
    // Entity to hit right after this tick's movement packet (id, not pointer: the world
    // update between the mod tick and the packet may remove it).
    int m_pendingHitId[2] = {-1, -1};
    // Look sent in the next movement packet only (Wurst faceVectorPacket).
    bool m_fakeRot[2] = {false, false};
    float m_fakeYaw[2] = {0.0f, 0.0f}, m_fakePitch[2] = {0.0f, 0.0f};
    // Scaffold placement waiting for its look packet: block clicked against and side.
    bool m_pendingPlace[2] = {false, false};
    int m_placeX[2], m_placeY[2], m_placeZ[2], m_placeSide[2];
    float m_placeHit[2][3];
    int m_placeSlot[2], m_placePrevSlot[2];
    // Fly anti-kick (Wurst): ticks since the last little drop.
    int m_flyKickTick[2] = {0, 0};
    // AntiKick Meteor modes: ticks until the next drop, creative flight to restore, and the
    // last look so a still hover can nudge it (Meteor Flight.onPreTick).
    int m_akDelay[2] = {20, 20};
    int m_akPacketStep[2] = {0, 0};
    bool m_akRestoreFlying[2] = {false, false};
    float m_akLastYaw[2] = {0.0f, 0.0f};
    bool m_akFlip[2] = {false, false};
    // NoFall: drop measured by us, because Fly/NoFall zero the client fallDistance.
    double m_fallLastY[2] = {0.0, 0.0};
    double m_fallAcc[2] = {0.0, 0.0};
    int m_armorCooldown = 0;
    // Speed Strafe (Meteor 26.1 NCP mode): hop stage and the speed carried between ticks.
    int m_strafeStage[2] = {0, 0};
    double m_strafeSpeed[2] = {0.2873, 0.2873};
    int m_fishRecast;
    int m_nukerBlockId;
    int m_enchantCooldown;
    int m_enchantLast[3];
    int m_floodTimer;
    bool m_healthWarned[2];
    float m_derpYaw;

    // BlockESP incremental scan.
    struct BlockPos { int x, y, z; };
    std::vector<BlockPos> m_blockHits;
    std::vector<BlockPos> m_blockScan;
    int m_scanX, m_scanCX, m_scanCY, m_scanCZ, m_scanId;

    // Notifications: players in visual range.
    std::vector<std::string> m_seenPlayers;

    AdminMiner m_miner;
};
