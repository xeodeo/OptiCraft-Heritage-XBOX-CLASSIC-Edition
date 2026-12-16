#include "net/minecraft/src/SoundManager.h"
#include "platform/Log.h"

#if defined(NO_SOUND)


void *SoundManager::sndSystem = nullptr;
bool  SoundManager::loaded    = false;

SoundManager::SoundManager()
    : soundPoolSounds(), soundPoolStreaming(), soundPoolMusic(), soundVolume(0),
      options(nullptr), rand(), ticksBeforeMusic(0)
{
}

void SoundManager::loadSoundSettings(GameSettings *gamesettings) { options = gamesettings; loaded = false; }
void SoundManager::onSoundOptionsChanged() {}
void SoundManager::closeMinecraft() { loaded = false; }
void SoundManager::addSound(const jstring &s, const std::string &file) { soundPoolSounds.addSound(s, file); }
void SoundManager::addStreaming(const jstring &s, const std::string &file) { soundPoolStreaming.addSound(s, file); }
void SoundManager::addMusic(const jstring &s, const std::string &file) { soundPoolMusic.addSound(s, file); }
void SoundManager::playRandomMusicIfReady() {}
bool SoundManager::playMusicFileNow(const std::string &) { return false; }
std::vector<std::string> SoundManager::getMusicFiles() const { return {}; }
bool SoundManager::playMusicTrackReplacing(const std::string &) { return false; }
void SoundManager::stopMusicTrack() {}
std::string SoundManager::currentMusicTrack() const { return std::string(); }
void SoundManager::setListenerPosition(EntityLivingBase *, float) {}
void SoundManager::playStreaming(const jstring &, float, float, float, float, float) {}
void SoundManager::playSound(const jstring &, float, float, float, float, float) {}
void SoundManager::playSoundFX(const jstring &, float, float) {}
void SoundManager::tryToSetLibraryAndCodecs() {}


#else


#include "net/minecraft/src/SoundManager.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>

#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <audsrv.h>

#include "platform/Resources.h"
#include "ps2/system/Ps2IrxLoader.h"
#include "ps2/audio/Ps2MusicStream.h"

#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/EntityLivingBase.h"
#include "net/minecraft/src/SoundPoolEntry.h"
#include "platform/audio/AudioAssetFormat.h"
#include "platform/audio/AudioSpatialization.h"

namespace
{
static AudioListenerState s_listener;
constexpr int PS2_MAX_CACHED_ADPCM_BYTES = 1024 * 1024;
constexpr int PS2_ADPCM_HEADER_BYTES = 16;
constexpr int PS2_ADPCM_BLOCK_BYTES = 16;
constexpr int PS2_STREAMING_VOICE = 1;
constexpr int PS2_ADPCM_FIRST_VOICE = 2;
constexpr int PS2_ADPCM_VOICE_COUNT = 24;

struct Ps2CachedSample
{
    audsrv_adpcm_t adpcm{};
    int size = 0;
    bool ready = false;
};

struct Ps2VoiceState
{
    Ps2CachedSample *sample = nullptr;
    bool active = false;
};

std::unordered_map<std::string, Ps2CachedSample> s_ps2Samples;
Ps2CachedSample *s_ps2StreamingSample = nullptr;
float s_ps2SoundVolume = 1.0f;
float s_ps2MusicVolume = 1.0f;

enum class Ps2StreamKind
{
    None,
    Music,
    Streaming
};

Ps2StreamKind s_ps2StreamKind = Ps2StreamKind::None;
float s_ps2StreamGain = 1.0f;
std::string s_ps2StreamPath; // what the stream plays, for the Music Player's "now playing"
Ps2VoiceState s_ps2Voices[PS2_ADPCM_VOICE_COUNT] = {};
int s_ps2NextVoice = PS2_ADPCM_FIRST_VOICE;

static bool ps2SupportedStreamExtension(const std::string &path)
{
    // Music and jukebox streams are raw .pcm (22050 Hz stereo s16le, made by
    // scripts/ogg to pcm) or .wav, as in the OptiJuegos/erluza PS2 release.
    // Streaming .adp music froze real hardware as soon as the first track
    // started (boot never got past the logos, bisected to the commit that
    // allowed it); Ps2MusicStream can still decode .adp, but nothing routes
    // music there until that path is proven on a console. SFX stay .adp: the
    // SPU2 plays those itself, nothing is decoded on the EE.
    return audioPathHasExtension(path, ".pcm") ||
           audioPathHasExtension(path, ".wav");
}

int s_ps2RegisteredSounds = 0;
int s_ps2RegisteredMusic = 0;
int s_ps2RegisteredStreaming = 0;
int s_ps2SkippedUnsupported = 0;
bool s_ps2LoggedEmptyPoolWarn = false;
bool s_ps2LoggedFirstSfx = false;
bool s_ps2LoggedFirstStream = false;

// audsrv ADPCM voice volume uses SPU2 units in the 0..MAX_VOLUME range.
static int ps2Volume(float volume)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    return (int)(volume * (float)MAX_VOLUME + 0.5f);
}

static void ps2ResetStreamState()
{
    s_ps2StreamKind = Ps2StreamKind::None;
    s_ps2StreamGain = 1.0f;
}

static void ps2RefreshStreamState()
{
    if (!Ps2MusicStream::active())
        ps2ResetStreamState();
}

static void ps2StopFileStream()
{
    Ps2MusicStream::stop();
    ps2ResetStreamState();
}

static bool ps2StartFileStream(const std::string &path, float busVolume,
                               float gain, Ps2StreamKind kind)
{
    const float volume = std::max(0.0f, std::min(1.0f, busVolume * gain));
    if (!Ps2MusicStream::start(path, volume))
    {
        MC_LOG_WARN("audio", "failed to start PS2 audio stream %s\n", path.c_str());
        ps2ResetStreamState();
        return false;
    }

    if (!s_ps2LoggedFirstStream)
    {
        s_ps2LoggedFirstStream = true;
        MC_LOG_INFO("audio", "[PS2] audio stream started: %s vol=%.2f\n", path.c_str(), volume);
    }
    s_ps2StreamKind = kind;
    s_ps2StreamGain = gain;
    s_ps2StreamPath = path;
    return true;
}

static void ps2ResetVoiceTracking()
{
    for (int channel = 0; channel < PS2_ADPCM_VOICE_COUNT; ++channel)
        s_ps2Voices[channel] = Ps2VoiceState{};
    s_ps2NextVoice = PS2_ADPCM_FIRST_VOICE;
}

static int ps2FindFreeVoice()
{
    const int usableVoices = PS2_ADPCM_VOICE_COUNT - PS2_ADPCM_FIRST_VOICE;
    for (int offset = 0; offset < usableVoices; ++offset)
    {
        const int channel = PS2_ADPCM_FIRST_VOICE +
            ((s_ps2NextVoice - PS2_ADPCM_FIRST_VOICE + offset) % usableVoices);
        Ps2VoiceState &voice = s_ps2Voices[channel];
        if (!voice.active || voice.sample == nullptr ||
            audsrv_is_adpcm_playing(channel, &voice.sample->adpcm) != 1)
        {
            voice = Ps2VoiceState{};
            s_ps2NextVoice = channel + 1;
            if (s_ps2NextVoice >= PS2_ADPCM_VOICE_COUNT)
                s_ps2NextVoice = PS2_ADPCM_FIRST_VOICE;
            return channel;
        }
    }
    return -1;
}

static bool ps2ValidAdpcmFile(const unsigned char *data, unsigned int size)
{
    if (data == nullptr || size < PS2_ADPCM_HEADER_BYTES + PS2_ADPCM_BLOCK_BYTES)
        return false;
    return ((size - PS2_ADPCM_HEADER_BYTES) % PS2_ADPCM_BLOCK_BYTES) == 0;
}

// Force a silent, self-looping tail on the last two ADPCM blocks so the SPU2
// decoder sets ENDX and stops there instead of decoding past the sample into
// whatever garbage sits next in SPU RAM (heard as a stuck/buzzing beep after
// the sound "ends" -- e.g. after breaking a block). adpenc's own tail isn't
// guaranteed to carry this flag combination.
// SPU2 block flag byte bits: 0x01=End(sets ENDX), 0x02=Repeat(loop instead of
// release), 0x04=Loop Start(loop address = this block). 0x07 on the last
// block means: set ENDX, then loop back onto this same silent block forever.
static void ps2SanitizeOneShotTail(unsigned char *data, unsigned int size)
{
    const unsigned int blocks = (size - PS2_ADPCM_HEADER_BYTES) / PS2_ADPCM_BLOCK_BYTES;
    if (blocks == 0)
        return;

    if (blocks >= 2)
    {
        unsigned char *penult = data + PS2_ADPCM_HEADER_BYTES + (blocks - 2) * PS2_ADPCM_BLOCK_BYTES;
        std::memset(penult + 2, 0, 14);
        penult[1] = 0x00;
    }

    unsigned char *last = data + PS2_ADPCM_HEADER_BYTES + (blocks - 1) * PS2_ADPCM_BLOCK_BYTES;
    last[0] = 0;
    std::memset(last + 2, 0, 14);
    last[1] = 0x07; // End + Repeat + Loop Start -> silent self-loop, ENDX set
}

static Ps2CachedSample *ps2GetAdpcmSample(const std::string &path, bool allowLarge)
{
    auto it = s_ps2Samples.find(path);
    if (it != s_ps2Samples.end())
        return it->second.ready ? &it->second : nullptr;

    // Case-insensitive match: addSound() accepts .ADP on FAT32/ISO9660, so a
    // case-sensitive suffix check here previously accepted registration and
    // silently dropped every uppercase .ADP file at playback time.
    if (!audioPathHasExtension(path, ".adp"))
    {
        MC_LOG_WARN("audio", "[PS2] unsupported ADPCM asset %s\n", path.c_str());
        return nullptr;
    }

    // The size gate runs off the directory entry, before the read: a rejected
    // sample must not cost a multi-megabyte allocation on a 32 MB console.
    const long fileBytes = PlatformResources::fileSize(path);
    if (fileBytes <= 0)
    {
        MC_LOG_DEBUG("audio", "missing audio %s\n", path.c_str());
        return nullptr;
    }

    if (!allowLarge && fileBytes > PS2_MAX_CACHED_ADPCM_BYTES)
    {
        MC_LOG_DEBUG("audio", "skip large ADPCM %s (%ld bytes)\n", path.c_str(), fileBytes);
        return nullptr;
    }

    unsigned int size = 0;
    unsigned char *data = PlatformResources::loadFile(path, &size);
    if (!ps2ValidAdpcmFile(data, size))
    {
        MC_LOG_WARN("audio", "invalid ADPCM asset %s size=%u\n", path.c_str(), size);
        std::free(data);
        return nullptr;
    }

    ps2SanitizeOneShotTail(data, size);

    // Writeback the EE data cache to main RAM before the SIF DMA to the
    // IOP/SPU2: ps2SanitizeOneShotTail()'s writes land in the EE dcache, and
    // audsrv_load_adpcm() DMAs straight from RAM. Without this flush, the SPU
    // gets stale, unsanitized bytes on real hardware (emulators bypass the
    // cache, so the bug never reproduces there).
    FlushCache(0);

    // audsrv tracks each sample by the address of the audsrv_adpcm_t passed to
    // audsrv_load_adpcm(). We must therefore load into the struct that LIVES in
    // the cache (a stable unordered_map node address) and play from that exact
    // struct — never a copy. Loading into a local and copying it into the map
    // (the previous bug) left audsrv unable to find the sample -> silence.
    Ps2CachedSample &slot = s_ps2Samples[path];
    int r = audsrv_load_adpcm(&slot.adpcm, (void *)data, (int)size);

    // audsrv_load_adpcm() uploads the sample to SPU2 memory, so the EE-side
    // bytes are dead the moment it returns -- this is the whole reason the
    // audio no longer lives in the ELF. The struct address stays the sample's
    // identity (see above), not the buffer it was read from.
    std::free(data);

    if (r < 0)
    {
        MC_LOG_WARN("audio", "[PS2] audsrv_load_adpcm failed %s size=%u err=%d %s\n",
                    path.c_str(), size, r, audsrv_get_error_string());
        s_ps2Samples.erase(path);
        return nullptr;
    }

    slot.size = (int)size;
    slot.ready = true;
    return &slot;
}

static int ps2PlaySampleOnChannel(int channel, Ps2CachedSample *sample, float volume)
{
    if (sample == nullptr || channel < 0 || channel >= PS2_ADPCM_VOICE_COUNT)
        return -1;

    const int playedChannel = audsrv_ch_play_adpcm(channel, &sample->adpcm);
    if (playedChannel != channel)
        return -1;

    audsrv_adpcm_set_volume_and_pan(channel, ps2Volume(volume), 0);
    return channel;
}

static void ps2SilenceChannel(int channel)
{
    if (channel >= 0 && channel < PS2_ADPCM_VOICE_COUNT)
        audsrv_adpcm_set_volume_and_pan(channel, 0, 0);
}

static int ps2PlaySample(Ps2CachedSample *sample, float volume)
{
    if (sample == nullptr)
        return -1;

    const int channel = ps2FindFreeVoice();
    if (channel < PS2_ADPCM_FIRST_VOICE)
        return -1;

    const int playedChannel = audsrv_ch_play_adpcm(channel, &sample->adpcm);
    if (playedChannel != channel)
    {
        MC_LOG_WARN("audio", "[PS2] audsrv_ch_play_adpcm ch=%d failed rc=%d %s\n",
                    channel, playedChannel, audsrv_get_error_string());
        s_ps2Voices[channel] = Ps2VoiceState{};
        return -1;
    }

    // Set volume/pan only after the voice is confirmed playing. Setting it
    // beforehand had the requested volume silently lost/overwritten by KON
    // (audsrv_ch_play_adpcm()'s internal key-on), so the voice played back at
    // whatever volume that channel last had -- heard as sounds randomly too
    // loud or too quiet. This matches both the official ps2sdk playadpcm
    // sample and the PE-edition reference this file was ported from.
    audsrv_adpcm_set_volume_and_pan(playedChannel, ps2Volume(volume), 0);

    if (!s_ps2LoggedFirstSfx)
    {
        s_ps2LoggedFirstSfx = true;
        MC_LOG_INFO("audio", "[PS2] first ADPCM SFX played ch=%d vol=%d/%d size=%d\n",
                    playedChannel, ps2Volume(volume), MAX_VOLUME, sample->size);
    }

    s_ps2Voices[channel].sample = sample;
    s_ps2Voices[channel].active = true;
    return channel;
}

static int ps2PlayAdpcm(const std::string &path, float volume, bool allowLarge)
{
    return ps2PlaySample(ps2GetAdpcmSample(path, allowLarge), volume);
}
}

void *SoundManager::sndSystem = nullptr;
bool SoundManager::loaded = false;

SoundManager::SoundManager()
    : soundPoolSounds(), soundPoolStreaming(), soundPoolMusic(), soundVolume(0),
      options(nullptr), rand(), ticksBeforeMusic(rand.nextInt(12000))
{
}

void SoundManager::loadSoundSettings(GameSettings *gamesettings)
{
    soundPoolStreaming.motionX = false;
    options = gamesettings;
    s_ps2SoundVolume = gamesettings ? gamesettings->soundVolume : 1.0f;
    s_ps2MusicVolume = gamesettings ? gamesettings->musicVolume : 1.0f;

    if (!loaded && (gamesettings == nullptr || gamesettings->soundVolume != 0.0f || gamesettings->musicVolume != 0.0f))
        tryToSetLibraryAndCodecs();
}

void SoundManager::tryToSetLibraryAndCodecs()
{
    if (loaded)
        return;

    sceSifInitRpc(0);
    SifLoadFileInit();

    const int libsdId = SifLoadModule("rom0:LIBSD", 0, NULL);
    const int audsrvMod = Ps2IrxLoader::load("irx/audsrv.irx", "host:audsrv.irx");

    int r = audsrv_init();
    if (r != 0)
    {
        MC_LOG_WARN("audio", "[PS2] audsrv_init failed libsd=%d irx=%d err=%d %s\n",
                    libsdId, audsrvMod, r, audsrv_get_error_string());
        return;
    }

    r = audsrv_adpcm_init();
    if (r != 0)
    {
        MC_LOG_WARN("audio", "[PS2] audsrv_adpcm_init failed err=%d %s\n", r, audsrv_get_error_string());
        audsrv_quit();
        return;
    }

    ps2ResetVoiceTracking();
    audsrv_set_volume(MAX_VOLUME);
    loaded = true;
    MC_LOG_INFO("audio", "[PS2] audsrv ready (libsd=%d irx=%d sfxVol=%.2f musicVol=%.2f)\n",
                libsdId, audsrvMod, s_ps2SoundVolume, s_ps2MusicVolume);
}

void SoundManager::onSoundOptionsChanged()
{
    if (options)
    {
        s_ps2SoundVolume = options->soundVolume;
        s_ps2MusicVolume = options->musicVolume;
    }

    if (!loaded && options && (options->soundVolume != 0.0f || options->musicVolume != 0.0f))
        tryToSetLibraryAndCodecs();

    if (loaded)
    {
        ps2RefreshStreamState();
        if (s_ps2StreamKind == Ps2StreamKind::Music)
        {
            if (s_ps2MusicVolume <= 0.0f)
                ps2StopFileStream();
            else
                Ps2MusicStream::setVolume(std::min(1.0f, s_ps2MusicVolume * s_ps2StreamGain));
        }
        else if (s_ps2StreamKind == Ps2StreamKind::Streaming)
        {
            if (s_ps2SoundVolume <= 0.0f)
                ps2StopFileStream();
            else
                Ps2MusicStream::setVolume(std::min(1.0f, s_ps2SoundVolume * s_ps2StreamGain));
        }
    }
}

void SoundManager::closeMinecraft()
{
    ps2StopFileStream();
    if (loaded)
    {
        audsrv_adpcm_init();
        audsrv_quit();
    }

    ps2ResetVoiceTracking();
    s_ps2Samples.clear();
    s_ps2StreamingSample = nullptr;
    loaded = false;
}

void SoundManager::addSound(const jstring &s, const std::string &file)
{
    if (audioPathHasExtension(file, ".adp"))
    {
        soundPoolSounds.addSound(s, file);
        ++s_ps2RegisteredSounds;
    }
    else
    {
        ++s_ps2SkippedUnsupported;
    }
}

void SoundManager::addStreaming(const jstring &s, const std::string &file)
{
    if (ps2SupportedStreamExtension(file))
    {
        soundPoolStreaming.addSound(s, file);
        ++s_ps2RegisteredStreaming;
    }
    else
    {
        ++s_ps2SkippedUnsupported;
    }
}

void SoundManager::addMusic(const jstring &s, const std::string &file)
{
    if (ps2SupportedStreamExtension(file))
    {
        soundPoolMusic.addSound(s, file);
        ++s_ps2RegisteredMusic;
    }
    else
    {
        ++s_ps2SkippedUnsupported;
    }
}

bool SoundManager::playMusicFileNow(const std::string &file)
{
    if (!loaded || !options || options->musicVolume == 0.0f)
        return false;
    if (!ps2SupportedStreamExtension(file))
        return false;

    ps2RefreshStreamState();
    if (s_ps2StreamingSample &&
        audsrv_is_adpcm_playing(PS2_STREAMING_VOICE, &s_ps2StreamingSample->adpcm) == 1)
        return false;
    if (s_ps2StreamKind != Ps2StreamKind::None)
        return false;

    if (!ps2StartFileStream(file, s_ps2MusicVolume, 1.0f, Ps2StreamKind::Music))
        return false;

    ticksBeforeMusic = rand.nextInt(12000) + 12000;
    return true;
}

void SoundManager::playRandomMusicIfReady()
{
    if (!loaded || !options || options->musicVolume == 0.0f)
        return;

    if (s_ps2StreamingSample &&
        audsrv_is_adpcm_playing(PS2_STREAMING_VOICE, &s_ps2StreamingSample->adpcm) == 1)
        return;
    s_ps2StreamingSample = nullptr;

    ps2RefreshStreamState();
    if (s_ps2StreamKind != Ps2StreamKind::None)
        return;

    if (ticksBeforeMusic > 0)
    {
        ticksBeforeMusic--;
        return;
    }

    SoundPoolEntry *entry = soundPoolMusic.getRandomSound();
    ticksBeforeMusic = rand.nextInt(12000) + 12000;
    if (entry == nullptr)
        return;

    ps2StartFileStream(entry->soundUrl, s_ps2MusicVolume, 1.0f, Ps2StreamKind::Music);
}

// PS2 Music Player mod (from erluza 0f1c6ed5, GuiPs2Playlist). The list is the music pool
// the boot scan already registered (music + newmusic, .pcm/.wav only), so opening the
// player reads nothing from the USB.
std::vector<std::string> SoundManager::getMusicFiles() const
{
    std::vector<std::string> out;
    out.reserve(soundPoolMusic.allSoundPoolEntries.size());
    for (const SoundPoolEntry *entry : soundPoolMusic.allSoundPoolEntries)
        if (entry != nullptr)
            out.push_back(entry->soundUrl);
    return out;
}

// Replaces whatever music is playing with the chosen track. Ps2MusicStream::start() stops
// the previous stream itself (one stream, one thread, under Ps2IopLock), so the normal
// music and the chosen track can never sound together. A jukebox record keeps the stream.
bool SoundManager::playMusicTrackReplacing(const std::string &file)
{
    if (!loaded || !options || options->musicVolume == 0.0f || !ps2SupportedStreamExtension(file))
        return false;
    ps2RefreshStreamState();
    if (s_ps2StreamKind == Ps2StreamKind::Streaming)
        return false;
    if (!ps2StartFileStream(file, s_ps2MusicVolume, 1.0f, Ps2StreamKind::Music))
        return false;
    // The usual 10-20 minute gap after the chosen track, as after any vanilla track.
    ticksBeforeMusic = rand.nextInt(12000) + 12000;
    return true;
}

void SoundManager::stopMusicTrack()
{
    ps2RefreshStreamState();
    if (s_ps2StreamKind != Ps2StreamKind::Music)
        return;
    ps2StopFileStream();
    ticksBeforeMusic = rand.nextInt(12000) + 12000;
}

std::string SoundManager::currentMusicTrack() const
{
    if (s_ps2StreamKind != Ps2StreamKind::Music || !Ps2MusicStream::active())
        return std::string();
    return s_ps2StreamPath;
}

void SoundManager::setListenerPosition(EntityLivingBase *entityliving, float partialTick)
{
    if (!loaded || !options || options->soundVolume == 0.0f)
        return;

    updateAudioListener(s_listener, entityliving, partialTick);
}

void SoundManager::playStreaming(const jstring &s, float x, float y, float z, float volume, float)
{
    if (!loaded || !options || (options->soundVolume == 0.0f && !s.empty()))
        return;

    ps2RefreshStreamState();
    if (s.empty())
    {
        if (s_ps2StreamKind == Ps2StreamKind::Streaming)
            ps2StopFileStream();
        if (s_ps2StreamingSample)
            ps2SilenceChannel(PS2_STREAMING_VOICE);
        s_ps2StreamingSample = nullptr;
        return;
    }

    if (volume <= 0.0f)
        return;

    const float attenuation = audioStreamingAttenuation(s_listener, x, y, z);
    if (attenuation <= 0.0f)
        return;

    SoundPoolEntry *entry = soundPoolStreaming.getRandomSoundFromSoundPool(s);
    if (!entry)
    {
        MC_LOG_WARN("audio", "missing PS2 streaming sound %s\n", s.c_str());
        return;
    }

    // Long records do not fit reliably in SPU2 RAM. Stream raw PCM through
    // audsrv's bounded PCM ring buffer, the same path used by music.
    if (s_ps2StreamKind != Ps2StreamKind::None)
        ps2StopFileStream();
    if (s_ps2StreamingSample)
        ps2SilenceChannel(PS2_STREAMING_VOICE);
    s_ps2StreamingSample = nullptr;

    ticksBeforeMusic = rand.nextInt(12000) + 12000;
    ps2StartFileStream(entry->soundUrl, s_ps2SoundVolume,
                       0.5f * attenuation, Ps2StreamKind::Streaming);
}

void SoundManager::playSound(const jstring &s, float x, float y, float z, float volume, float pitch)
{
    if (!loaded || !options || options->soundVolume == 0.0f)
        return;

    // 1.16.5 events: exact file, volume and range. Pitch is not applied here,
    // as for every other PS2 sound (ps2PlayAdpcm has no pitch).
    std::string url;
    float range = 0.0f;
    if (resolveSound1165(s, volume, pitch, range, url))
    {
        if (url.empty() || volume <= 0.0f)
            return;
        const float attenuation = audioSpatialAttenuationRange(s_listener, x, y, z, range);
        if (attenuation > 0.0f)
            ps2PlayAdpcm(url, std::min(volume, 1.0f) * attenuation * s_ps2SoundVolume, false);
        return;
    }

    SoundPoolEntry *entry = soundPoolSounds.getRandomSoundFromSoundPool(s);
    if (entry && volume > 0.0f)
    {
        const float attenuation = audioSpatialAttenuation(s_listener, x, y, z, volume);
        if (attenuation <= 0.0f)
            return;

        ps2PlayAdpcm(entry->soundUrl, std::min(volume, 1.0f) * attenuation * s_ps2SoundVolume, false);
    }
}

void SoundManager::playSoundFX(const jstring &s, float volume, float pitch)
{
    if (!loaded || !options || options->soundVolume == 0.0f)
        return;

    std::string url;
    float range = 0.0f;
    if (resolveSound1165(s, volume, pitch, range, url))
    {
        if (!url.empty())
            ps2PlayAdpcm(url, std::min(volume, 1.0f) * 0.25f * s_ps2SoundVolume, false);
        return;
    }

    if (soundPoolSounds.numberOfSoundPoolEntries == 0)
    {
        if (!s_ps2LoggedEmptyPoolWarn)
        {
            s_ps2LoggedEmptyPoolWarn = true;
            MC_LOG_WARN("audio",
                        "[PS2] SFX pool is empty (registered sfx=%d music=%d stream=%d skipped=%d) — "
                        "PS2 requires converted .adp SFX and .pcm/.wav/.adp music under data/resources, not desktop .ogg\n",
                        s_ps2RegisteredSounds, s_ps2RegisteredMusic,
                        s_ps2RegisteredStreaming, s_ps2SkippedUnsupported);
        }
        return;
    }

    SoundPoolEntry *entry = soundPoolSounds.getRandomSoundFromSoundPool(s);
    if (entry)
        ps2PlayAdpcm(entry->soundUrl, std::min(volume, 1.0f) * 0.25f * s_ps2SoundVolume, false);
}


#endif
