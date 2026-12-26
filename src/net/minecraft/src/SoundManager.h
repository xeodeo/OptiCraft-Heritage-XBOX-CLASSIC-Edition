#pragma once

#include <map>
#include <string>
#include <vector>
#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"
#include "SoundPool.h"
#include "platform/PlatformConfig.h"

class GameSettings;
class EntityLivingBase;

// net.minecraft.src.SoundManager
class SoundManager
{
public:
	SoundManager();

	void loadSoundSettings(GameSettings *gamesettings);
	void onSoundOptionsChanged();
	void closeMinecraft();
	void addSound(const jstring &s, const std::string &file);
	void addStreaming(const jstring &s, const std::string &file);
	void addMusic(const jstring &s, const std::string &file);
	// resources/sound1165/<1.16.5 path>: registered by exact path for the
	// Mojang 1.16.5 sound events (SoundEvents1165), never into a 1.5.2 pool.
	void addSound1165(const jstring &s, const std::string &file);
	void playRandomMusicIfReady();
	void triggerMusicNow() { ticksBeforeMusic = 0; playRandomMusicIfReady(); }
	bool playMusicFileNow(const std::string &file);
#ifdef PS2_PLATFORM
	// PS2 Music Player mod (from erluza 0f1c6ed5). There is one Ps2MusicStream and start()
	// stops the previous track, so a chosen track REPLACES the normal music, never plays on
	// top of it (151: erluza's own rotation ran beside ours and doubled the music).
	std::vector<std::string> getMusicFiles() const;
	bool playMusicTrackReplacing(const std::string &file);
	void stopMusicTrack();
	std::string currentMusicTrack() const;
#endif
#if PLATFORM_XBOX
	// Java 1.7.10 MusicTicker$MusicType, same order. Minecraft::getAmbientMusicType
	// picks one each tick and updateMusicTicker plays from the matching pool.
	enum MusicType { MUSIC_MENU, MUSIC_GAME, MUSIC_CREATIVE, MUSIC_CREDITS, MUSIC_NETHER, MUSIC_END_BOSS, MUSIC_END };
	// Java 1.7.10 MusicTicker.update(), called by Minecraft::runTick while the
	// game is not paused (menu included). On the Xbox it replaces the 1.2.5
	// music timer: that one only counted inside PlayerControllerSP/MP, so a
	// creative world (PlayerControllerCreative) never played a song (buzon 239).
	void updateMusicTicker(int musicType);
#endif
	void setListenerPosition(EntityLivingBase *entityliving, float f);
	void playStreaming(const jstring &s, float f, float f1, float f2, float f3, float f4);
	void playSound(const jstring &s, float f, float f1, float f2, float f3, float f4);
	void playSoundFX(const jstring &s, float f, float f1);
	int_t getSoundCount() const { return soundPoolSounds.numberOfSoundPoolEntries; }
	int_t getMusicCount() const { return soundPoolMusic.numberOfSoundPoolEntries; }
	int_t getStreamingCount() const { return soundPoolStreaming.numberOfSoundPoolEntries; }

private:
	void tryToSetLibraryAndCodecs();
	// True when s is a 1.16.5 event: then url is the picked file (empty if it
	// is not installed), and volume, pitch and the hearing range are the ones
	// Mojang 1.16.5 SoundEngine.play uses. SoundManager1165.cpp.
	bool resolveSound1165(const jstring &s, float &volume, float &pitch, float &range, std::string &url) const;

	std::map<std::string, std::string> sounds1165;

	static void *sndSystem; // SDL2_mixer / OpenAL handle, opaque pointer
	SoundPool soundPoolSounds;
	SoundPool soundPoolStreaming;
	SoundPool soundPoolMusic;
	int_t soundVolume; // soundCounter / nextSoundIndex
	GameSettings *options;
	static bool loaded;
	Random rand;
	int_t ticksBeforeMusic;
#if PLATFORM_XBOX
	// 1.7.10 sounds.json events that have their own songs: resources/music/<event>/
	// (menu, creative, nether, end, boss). Game songs stay in soundPoolMusic.
	SoundPool soundPoolMusicMenu;
	SoundPool soundPoolMusicCreative;
	SoundPool soundPoolMusicNether;
	SoundPool soundPoolMusicEnd;
	SoundPool soundPoolMusicBoss;
	int currentMusicType;      // type of the song the ticker started, -1 none
	int_t timeUntilNextMusic;  // MusicTicker.timeUntilNextMusic
	SoundPoolEntry *pickMusic(int musicType);
#endif
};
