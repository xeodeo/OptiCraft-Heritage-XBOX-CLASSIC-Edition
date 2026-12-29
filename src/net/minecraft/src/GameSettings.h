#pragma once

#include <string>
#include <vector>
#include "java/Type.h"

class EnumOptions;
class KeyBinding;
class Minecraft;

// net.minecraft.src.GameSettings
class GameSettings
{
public:
	GameSettings(Minecraft *minecraft, const std::string &file);
	GameSettings();
	~GameSettings();

	std::string getKeyBindingDescription(int_t i);
	std::string getOptionDisplayString(int_t i);
	static std::string getKeyDisplayString(int_t keyCode);
	void setKeyBinding(int_t i, int_t j);
	void resetControlBindingsToDefaults();
	void setOptionFloatValue(const EnumOptions *enumoptions, float f);
	void setOptionFloatValue(const EnumOptions &enumoptions, float f) { setOptionFloatValue(&enumoptions, f); }
	void setOptionValue(const EnumOptions *enumoptions, int_t i);
	void setOptionValue(const EnumOptions &enumoptions, int_t i) { setOptionValue(&enumoptions, i); }
	float getOptionFloatValue(const EnumOptions *enumoptions);
	float getOptionFloatValue(const EnumOptions &enumoptions) { return getOptionFloatValue(&enumoptions); }
	bool getOptionOrdinalValue(const EnumOptions *enumoptions);
	bool getOptionOrdinalValue(const EnumOptions &enumoptions) { return getOptionOrdinalValue(&enumoptions); }
	std::string getKeyBinding(const EnumOptions *enumoptions);
	std::string getKeyBinding(const EnumOptions &enumoptions) { return getKeyBinding(&enumoptions); }
	void loadOptions();
	void saveOptions();
	// Writes options.txt right away. saveOptions() defers to this on PS2,
	// where every toggle rewriting the file on the memory card stalled the
	// menu (user 02-12-2026); flushPendingSave() writes the deferred change
	// when play resumes, on shutdown, or after a while.
	void saveOptionsNow();
	void flushPendingSave(bool force);
	bool savePending = false;
	int savePendingSinceMs = 0;
	void setLegacyUiEnabled(bool enabled);
	void setAllAnimations(bool flag);
	// Wii only: pushes the per-family (GameCube/Wiimote/Classic) raw button
	// assignments so WiiGameCubePad/WiiRemote read the configured button
	// instead of the hardcoded one. Public so GuiWiiControls can call it right
	// after editing one of the wii*Jump/Sneak/Drop/Inventory fields below,
	// same as GuiDeadzoneSettings calling PlatformUserSettings directly.
	void syncControllerBindingsToPlatform();
	void applyLegacyCraftingBindings();

private:
	void setDefaults();
	// Rebuild every chunk so options baked into the chunk display lists
	// (smooth lighting / AO, graphics quality, tree/grass detail, view distance)
	// take effect on already-compiled chunks instead of only newly built ones.
	void reloadChunkRenderers();
	void invalidateChunkMeshes();
	// OptiFine: reaplica el brillo (ofBrightness) a la lightBrightnessTable del mundo.
	void updateWorldLightLevels();
	void updateWaterOpacity();
	void refreshTextures();
	float parseFloat(const std::string &s);
	std::string translateKey(const std::string &s);
	static std::string keyName(int_t keyCode);
	// Pushes the current forward/back/left/right/jump/sneak/drop/inventory
	// bindings so PS2/Wii gamepad input mappers synthesize the keys the
	// player actually configured instead of the vanilla defaults.
	void syncKeyBindingsToPlatform();
	int_t legacyGuiScaleRestore;

	static const char *RENDER_DISTANCES[4];
	static const char *DIFFICULTIES[4];
	static const char *GUISCALES[4];
	static const char *PARTICLES[3];
	static const char *LIMIT_FRAMERATES[3];

public:
	float musicVolume;
	float soundVolume;
	// Java 1.7.10 SoundCategory volumes (options.txt "soundCategory_<name>", GuiScreenOptionsSounds).
	// Master is soundVolume and music is musicVolume, as before; these scale the rest by the kind
	// of sound, found from its name (soundCategoryOf).
	enum SoundCategory
	{
		SOUND_RECORDS,
		SOUND_WEATHER,
		SOUND_BLOCKS,
		SOUND_HOSTILE,
		SOUND_NEUTRAL,
		SOUND_PLAYERS,
		SOUND_AMBIENT,
		SOUND_CATEGORY_COUNT
	};
	float soundCategoryVolume[SOUND_CATEGORY_COUNT];
	// SOUND_CATEGORY_COUNT = master only (menu clicks).
	static int soundCategoryOf(const std::string &soundName);
	static const char *soundCategoryName(int category); // "record", "weather", ... (Java names)
	// soundVolume x the category of `soundName`.
	float soundLevelFor(const std::string &soundName) const;
	float mouseSensitivity;
	bool invertMouse;
	// Sneak key toggles instead of being held (off by default).
	bool toggleSneak = false;
	bool heldItemTooltips = true;
	// Xbox: encode the sound mix as Dolby Digital (AC-3) instead of plain
	// stereo. Off by default; not every TV/receiver decodes AC-3.
	bool dolbyDigital;
	// Console HUD: one small line with the player position and facing.
	bool showCoordinates;
	// Xbox: draw without Minecraft's light (no night or cave darkness), as the
	// port did before it had the lightmap.
	bool fullbright;
	// LCE "paper doll": pequena copia animada del jugador en la esquina al
	// agachar/correr/volar (ver GuiIngame::renderAnimatedCharacter). ON por
	// defecto porque ya se dibujaba antes de que esto fuera opcion y el usuario
	// lo esperaba; OFF para quien prefiera la HUD limpia.
	bool animatedCharacter;
	// OptiFine 1.7.10: ofFastRender (one transform per chunk list, no per-chunk z-fight scale),
	// ofDynamicFov (speed/bow FOV change) and ofVignette (0 default = fancy only, 1 off, 2 on).
	bool ofFastRender;
	bool ofDynamicFov;
	int_t ofVignette;
	// Shader look (ShaderLight.h). Off by default: it changes how Java looks.
	bool shaders;
	// HUD safe area margin percentage (0..10%, steps of 1%) for TV overscan.
	int_t hudSafeArea;
	int_t renderDistance;
	bool viewBobbing;
	bool anaglyph;
	bool advancedOpengl;
	int_t limitFramerate;
	bool fancyGraphics;
	bool ambientOcclusion;
	std::string skin;
	KeyBinding *keyBindAttack;
	KeyBinding *keyBindUseItem;
	KeyBinding *keyBindForward;
	KeyBinding *keyBindLeft;
	KeyBinding *keyBindBack;
	KeyBinding *keyBindRight;
	KeyBinding *keyBindJump;
	KeyBinding *keyBindInventory;
	KeyBinding *keyBindCrafting;
	KeyBinding *keyBindDrop;
	KeyBinding *keyBindChat;
	KeyBinding *keyBindPlayerList;
	KeyBinding *keyBindPickBlock;
	KeyBinding *keyBindToggleFog;
	KeyBinding *keyBindSneak;
	KeyBinding *keyBindPrevItem;
	KeyBinding *keyBindNextItem;
	KeyBinding *keyBindTogglePerspective;
	KeyBinding *keyBindFlyUp;
	KeyBinding *keyBindFlyDown;
	KeyBinding *keyBindSwapHands;
	std::vector<KeyBinding *> keyBindings;
	Minecraft *mc;
	std::string optionsFile;
	int_t difficulty;
	bool hideGUI;
	int_t thirdPersonView;
	bool showDebugInfo;
	bool showFps;
	bool debugKeepInventory;
	std::string lastServer;
	std::string language;
	// Offline/LAN multiplayer identity. Kept in options.txt so console builds do
	// not need command-line arguments to choose a player name.
	std::string playerName;
	// Split screen player 2's name (Options > Heritage).
	std::string playerName2;
	std::string selectedSkin;
	std::string selectedSkinP2;
	bool legacyUI;
	bool legacyLook;
	// Console crafting menu (tabs + recipe list) instead of the crafting grid.
	// Only a front end: it crafts through the same container clicks.
	bool legacyCrafting;
	bool legacyCreative;
	bool xboxStyleCrafting;
	// Help and control hint rows at the bottom of menus and gameplay HUD.
	bool onScreenHints;
	// Legacy main-menu panorama (user 03-12-2026): 0 = Classic (day strip),
	// 1 = Night (TU19's night strip), 2 = Day/Night by the console clock.
	int_t menuBackground;
	// Xbox: chunks to each side drawn as cheap far terrain beyond the render
	// distance (XboxFarTerrain). 0 = off, the default; only in options.txt for now.
	int_t farTerrain = 0;
	// Title screen style (from erluza 997144c6): true draws the New "101" title
	// (NewMainMenu) instead of Legacy/Classic. Off by default: the user keeps
	// the Legacy title and the new one is only an option (user 04-12-2026).
	bool newMainMenu;
	// The one-shot GuiWelcome101 modal was dismissed (shown only with newMainMenu).
	bool welcome101Seen;
	// From erluza 8087fd86 (PS2): reversible Performance Mode. Pins the view distance
	// to 32 blocks without touching assets or saves.
	bool performanceMode;
	// Only meaningful while Performance Mode is on: removes the 30 FPS cap.
	bool unlockFps;
	int_t renderBackend;
	bool alternativeControllerLayout;
	// Platform-neutral controller settings consumed through PlatformUserSettings.
	float controllerDeadzone;
	// Wii only: raw button assigned to Jump/Sneak/Drop/Inventory/Attack/Use/
	// ThirdPerson, independently per controller family (see WiiButtonBindings.h
	// for why movement isn't here too). Meaningless on other platforms, same
	// as controllerDeadzone.
	int_t wiiGcJump, wiiGcSneak, wiiGcDrop, wiiGcInventory, wiiGcAttack, wiiGcUse, wiiGcThirdPerson;
	int_t wiiWmJump, wiiWmSneak, wiiWmDrop, wiiWmInventory, wiiWmAttack, wiiWmUse, wiiWmThirdPerson;
	int_t wiiCcJump, wiiCcSneak, wiiCcDrop, wiiCcInventory, wiiCcAttack, wiiCcUse, wiiCcThirdPerson;
	// Wii only: vertical deflicker filter on the display copy (see gx_wii.cpp).
	bool wiiDeflicker;
	bool widescreen;
	// Xbox 720p only: draw a 4:3 picture with black bars (XboxVideoMode::setPillarbox).
	bool pillarbox720 = false;
	bool splitscreenVertical;
	bool field_22275_C;
	bool smoothCamera;
	bool field_22273_E;
	float field_22272_F;
	int_t guiScale;
	int_t particleSetting;
	float fovSetting;

	// --- OptiFine (mipmaps excluidos: sin ofMipmapLevel/ofMipmapLinear) ---
	bool ofFogFancy;          // Fog: false=Fast, true=Fancy (requiere GL_NV_fog_distance)
	bool ofFogOff;            // Fog: true = niebla de distancia deshabilitada (extension del port)
	float ofFogStart;         // 0.2 .. 0.8
	bool ofLoadFar;           // cargar chunks lejanos
	int_t ofPreloadedChunks;  // 0..8
	bool ofOcclusionFancy;    // occlusion culling fancy (campo 'h' = advancedOpengl = occlusion on/off)
	bool ofSmoothFps;
	bool ofSmoothInput;
	float ofBrightness;       // 0..1
	float ofAoLevel;          // Smooth Lighting 0..1
	int_t ofClouds;           // 0=Default,1=Fast,2=Fancy,3=OFF
	float ofCloudsHeight;     // 0..1
	int_t ofTrees;            // 0=Default,1=Fast,2=Fancy
	int_t ofGrass;            // 0=Default,1=Fast,2=Fancy
	int_t ofRain;             // 0=Default,1=Fast,2=Fancy,3=OFF
	int_t ofWater;            // 0=Default,1=Fast,2=Fancy,3=OFF
	int_t ofBetterGrass;      // 1=Fast,2=Fancy,3=OFF
	int_t ofAutoSaveTicks;    // 40..40000
	bool ofFastDebugInfo;
	bool ofWeather;
	bool ofSky;
	bool ofStars;
	int_t ofChunkUpdates;     // 1..5
	bool ofChunkUpdatesDynamic;
	bool ofFarView;
	int_t ofTime;             // 0=Default,1=Day,2=Night
	bool ofClearWater;
	bool ofSunMoon;
	bool ofDepthFog;
	bool ofProfiler;
	bool ofBetterSnow;
	bool ofOpaqueIce;
	bool ofPocketOptimizations;
	bool ofSwampColors;
	bool ofSmoothBiomes;
	bool ofRandomMobs;
	bool ofCustomColors;
	int_t ofConnectedTextures; // 1=Fast, 2=Fancy, 3=OFF
	bool ofNaturalTextures;
	int_t ofMipmapLevel;       // 0=OFF, 1..4 mip levels
	bool ofMipmapLinear;       // false=nearest mip selection, true=linear blend
	int_t ofAaLevel;           // 0,2,4,8,16; applied when the desktop GL context is created
	int_t ofAfLevel;           // 1,2,4,8,16, backend-clamped
	bool ofCustomFonts;
	int_t ofRenderDistanceFine;  // 32..512 blocks; consoles stay platform-clamped
	bool ofVoidParticles;
	bool ofWaterParticles;
	bool ofRainSplash;
	bool ofPortalParticles;
	bool ofDrippingWaterLava;
	bool ofAnimatedTerrain;
	bool ofAnimatedItems;
	bool ofAnimatedTextures;
	int_t ofAnimatedWater;    // 0=ON,1=Dynamic,2=OFF
	int_t ofAnimatedLava;     // 0=ON,1=Dynamic,2=OFF
	bool ofAnimatedFire;
	bool ofAnimatedPortal;
	bool ofAnimatedRedstone;
	bool ofAnimatedExplosion;
	bool ofAnimatedFlame;
	bool ofAnimatedSmoke;
	KeyBinding *ofKeyBindZoom;
};
