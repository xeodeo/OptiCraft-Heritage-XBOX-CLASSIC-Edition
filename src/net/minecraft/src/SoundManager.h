#pragma once

#include <string>
#include <vector>
#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"
#include "SoundPool.h"

class GameSettings;
class EntityLiving;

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
	void setListenerPosition(EntityLiving *entityliving, float f);
	void playStreaming(const jstring &s, float f, float f1, float f2, float f3, float f4);
	void playSound(const jstring &s, float f, float f1, float f2, float f3, float f4);
	void playSoundFX(const jstring &s, float f, float f1);
	int_t getSoundCount() const { return soundPoolSounds.numberOfSoundPoolEntries; }
	int_t getMusicCount() const { return soundPoolMusic.numberOfSoundPoolEntries; }
	int_t getStreamingCount() const { return soundPoolStreaming.numberOfSoundPoolEntries; }

private:
	void tryToSetLibraryAndCodecs();

	static void *sndSystem; // SDL2_mixer / OpenAL handle, opaque pointer
	SoundPool soundPoolSounds;
	SoundPool soundPoolStreaming;
	SoundPool soundPoolMusic;
	int_t soundVolume; // soundCounter / nextSoundIndex
	GameSettings *options;
	static bool loaded;
	Random rand;
	int_t ticksBeforeMusic;
};
