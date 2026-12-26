// SoundManager_XBOX.cpp — Minecraft sound over the Xbox DirectSound / MCPX APU.
//
// The APU mixes every voice in hardware (and, with the Dolby Digital option
// on, DirectSound encodes a 5.1 mix to AC-3 itself); the CPU only decodes
// Vorbis. There is no separate audio RAM, so memory is kept small:
//
//  * One-shot sounds are decoded once to 16-bit PCM into a bounded LRU cache
//    (kSfxCacheBudget). Voices play straight out of that memory through
//    SetBufferData -- no second copy per voice. The APU reads it by physical
//    address with its own DMA, so the cache lives in physically contiguous,
//    write-combined memory (XPhysicalAlloc); ordinary heap memory is neither
//    contiguous nor guaranteed out of the CPU cache, and on real hardware the
//    APU then plays garbage and DirectSound hangs the console (xemu does not
//    care). An entry is only evicted when no voice is playing it, and is
//    detached from its voice before it is freed.
//  * Music and jukebox records stream through one small looping buffer that a
//    worker thread refills from stb_vorbis.
//
// Same structure and policies as SoundManager_WII.cpp (pools, attenuation,
// music timer); XDK DirectSound is not thread-safe, so every call into it is
// made under s_dsLock.
#include "net/minecraft/src/SoundManager.h"

#if defined(NO_SOUND)

#include "platform/Log.h"

void *SoundManager::sndSystem = nullptr;
bool  SoundManager::loaded    = false;

SoundManager::SoundManager()
    : soundPoolSounds(), soundPoolStreaming(), soundPoolMusic(), soundVolume(0),
      options(nullptr), rand(), ticksBeforeMusic(0), currentMusicType(-1), timeUntilNextMusic(100)
{
}

void SoundManager::loadSoundSettings(GameSettings *gamesettings) { options = gamesettings; loaded = false; }
void SoundManager::onSoundOptionsChanged() {}
void SoundManager::closeMinecraft() { loaded = false; }
void SoundManager::addSound(const jstring &s, const std::string &file) { soundPoolSounds.addSound(s, file); }
void SoundManager::addStreaming(const jstring &s, const std::string &file) { soundPoolStreaming.addSound(s, file); }
void SoundManager::addMusic(const jstring &s, const std::string &file) { soundPoolMusic.addSound(s, file); }
void SoundManager::playRandomMusicIfReady() {}
void SoundManager::updateMusicTicker(int) {}
SoundPoolEntry *SoundManager::pickMusic(int) { return nullptr; }
bool SoundManager::playMusicFileNow(const std::string &) { return false; }
void SoundManager::setListenerPosition(EntityLivingBase *, float) {}
void SoundManager::playStreaming(const jstring &, float, float, float, float, float) {}
void SoundManager::playSound(const jstring &, float, float, float, float, float) {}
void SoundManager::playSoundFX(const jstring &, float, float) {}
void SoundManager::tryToSetLibraryAndCodecs() {}

#else

#include "xbox/XboxXtl.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "pc/external/stb_vorbis.h"
#include "platform/audio/VorbisAssetOpen.h"

#include "net/minecraft/src/EntityLivingBase.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/SoundPoolEntry.h"
#include "platform/Log.h"
#include "platform/audio/AudioAssetFormat.h"
#include "platform/audio/AudioSpatialization.h"

void *SoundManager::sndSystem = nullptr;
bool  SoundManager::loaded    = false;

namespace
{
AudioListenerState s_listener;
LPDIRECTSOUND s_ds = nullptr;
bool s_dolbyActive = false;   // output the current DirectSound was created with
CRITICAL_SECTION s_dsLock;
bool s_dsLockReady = false;

struct DsLock
{
    DsLock() { EnterCriticalSection(&s_dsLock); }
    ~DsLock() { LeaveCriticalSection(&s_dsLock); }
};

LONG toDsVolume(float volume)
{
    if (volume <= 0.0001f)
        return DSBVOLUME_MIN;
    if (volume >= 1.0f)
        return 0;
    const LONG v = static_cast<LONG>(2000.0f * std::log10(volume));
    return v < DSBVOLUME_MIN ? DSBVOLUME_MIN : v;
}

// ---- One-shot sounds -------------------------------------------------------
// Decoded PCM kept resident. 1 MB was too small: the console log of 07-12-2026
// showed footsteps, pigmen and lava decoded again and again (30-150 ms each on
// the game thread) because they were evicted before being played again. A
// background decode thread was tried and starved (sounds seconds late, music
// stuck), so the working set is kept instead. 2.5 MB still thrashed in the
// Nether once the portal and lava ambience became playable (lava.ogg alone is
// 352 KB and 279 ms to decode); with the mob-cap and light fixes of 07-12 the
// Nether sits at 7.6-9 MB free, so 3.5 MB.
constexpr size_t kSfxCacheBudget = 3584 * 1024;
// Console log 07-12-2026: after a long Nether session free memory sat at
// 2.2 MB (212 KB at worst) and the low-memory relief freed nothing. Under
// pressure the cache shrinks to this and stays there until memory recovers.
constexpr size_t kSfxLowMemoryBudget = 1024 * 1024;
size_t s_sfxBudget = kSfxCacheBudget;
constexpr size_t kSfxMaxSample = 384 * 1024;      // 384 KB fits explode2..4 (280 KB) and fuse (244 KB)
constexpr int kSfxVoices = 16;

struct SfxSample
{
    short *pcm = nullptr;
    DWORD bytes = 0;
    int channels = 1;
    int sampleRate = 44100;
    DWORD lastUsed = 0;
    DWORD decodeMs = 0;
};

struct SfxVoice
{
    LPDIRECTSOUNDBUFFER buffer = nullptr;
    const SfxSample *sample = nullptr;
    DWORD startedAt = 0;
};

std::unordered_map<std::string, SfxSample> s_sfxCache;
std::unordered_set<std::string> s_sfxRejected;
// A sound that decoded fine but could not be kept (cache full of playing
// voices, or no contiguous memory for the APU) is not retried until this tick.
// Without it the Nether (lava pops every few ticks, ~3 MB free) decoded the
// same OGG again on every call: the 340-540 ms `randomDisplay` ticks in the
// Xbox log of 07-12-2026.
std::unordered_map<std::string, DWORD> s_sfxRetryAt;
constexpr DWORD kSfxRetryDelayMs = 10000;
// Console log 10-12-2026, basalt deltas: with memory low the cache is 1 MB and
// lava.ogg (352 KB) was evicted and decoded again every few seconds, 87-97 ms of
// game thread each time. While the cache is in its low-memory size, a sound that
// took 50 ms or more to decode is decoded again at most once every 30 s; in
// between it is skipped (ambient lava/fire, a piglin grunt). Plenty of memory:
// unchanged, the 3.5 MB cache keeps them.
std::unordered_map<std::string, DWORD> s_sfxSlowNextDecode;
constexpr DWORD kSfxSlowDecodeMs = 50;
constexpr DWORD kSfxSlowRedecodeGapMs = 30000;
size_t s_sfxCacheBytes = 0;
// resources/sound3, newsound and sound hold the same file under the same name
// 167 times (lava, pigmen, steps...); the pool lists each copy as a variant,
// so the cache decoded and kept the same PCM twice (07-12 Nether log: lava.ogg
// from both roots, cache full at 2.5 MB). Name below the root + pak size
// identifies a file: no same-name pair in the data differs at equal size.
std::unordered_map<std::string, std::string> s_sfxIdentity;   // identity -> cached path

std::string sfxIdentity(const std::string &path)
{
    if (!AssetPak::isPakPath(path))
        return std::string();
    const size_t res = path.find("resources/");
    if (res == std::string::npos)
        return std::string();
    const size_t tail = path.find('/', res + 10);
    if (tail == std::string::npos)
        return std::string();
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    if (!AssetPak::locate(AssetPak::keyOf(path), &offset, &size))
        return std::string();
    return path.substr(tail + 1) + "#" + std::to_string(static_cast<unsigned long>(size));
}

// Halves a decoded sample in place until it fits kSfxMaxSample: first to mono,
// then to half the rate. The portal sounds are 4-9.5 s of 44.1 kHz stereo
// (690 KB - 1.6 MB) and were rejected outright, so the portal never made a
// sound on the Xbox. A quieter-quality portal beats a silent one.
bool shrinkSfx(short *pcm, int &frames, int &channels, int &rate)
{
    while (static_cast<size_t>(frames) * static_cast<size_t>(channels) * sizeof(short) > kSfxMaxSample)
    {
        if (channels == 2)
        {
            for (int i = 0; i < frames; ++i)
                pcm[i] = static_cast<short>((static_cast<int>(pcm[2 * i]) + static_cast<int>(pcm[2 * i + 1])) / 2);
            channels = 1;
        }
        else if (channels == 1 && rate >= 16000)
        {
            const int half = frames / 2;
            for (int i = 0; i < half; ++i)
                pcm[i] = static_cast<short>((static_cast<int>(pcm[2 * i]) + static_cast<int>(pcm[2 * i + 1])) / 2);
            frames = half;
            rate /= 2;
        }
        else
        {
            return false;
        }
    }
    return true;
}
SfxVoice s_voices[kSfxVoices];

bool voicePlaying(const SfxVoice &voice)
{
    if (voice.buffer == nullptr || voice.sample == nullptr)
        return false;
    DWORD status = 0;
    voice.buffer->GetStatus(&status);
    return (status & DSBSTATUS_PLAYING) != 0;
}

bool sampleInUse(const SfxSample *sample)
{
    for (const SfxVoice &voice : s_voices)
        if (voice.sample == sample && voicePlaying(voice))
            return true;
    return false;
}

bool evictOneSfx()
{
    auto victim = s_sfxCache.end();
    for (auto it = s_sfxCache.begin(); it != s_sfxCache.end(); ++it)
    {
        if (sampleInUse(&it->second))
            continue;
        // Least recently used, but every ms the sample took to decode buys it
        // 100 ms more: evicting lava.ogg (279 ms to decode) for a 10 ms step
        // sound turned one cache slot into a stall each time lava popped.
        auto keepUntil = [](const SfxSample &sample) { return sample.lastUsed + sample.decodeMs * 100; };
        if (victim == s_sfxCache.end() || keepUntil(it->second) < keepUntil(victim->second))
            victim = it;
    }
    if (victim == s_sfxCache.end())
        return false;
    for (SfxVoice &voice : s_voices)
    {
        if (voice.sample == &victim->second)
        {
            voice.buffer->Stop();
            voice.buffer->SetBufferData(nullptr, 0);
            voice.sample = nullptr;
        }
    }
    s_sfxCacheBytes -= victim->second.bytes;
    XPhysicalFree(victim->second.pcm);
    s_sfxCache.erase(victim);
    return true;
}

const SfxSample *getSfxSample(const std::string &path)
{
    auto it = s_sfxCache.find(path);
    if (it != s_sfxCache.end())
    {
        it->second.lastUsed = GetTickCount();
        return &it->second;
    }
    if (s_sfxRejected.count(path) != 0)
        return nullptr;
    const std::string identity = sfxIdentity(path);
    if (!identity.empty())
    {
        auto same = s_sfxIdentity.find(identity);
        if (same != s_sfxIdentity.end())
        {
            auto cached = s_sfxCache.find(same->second);
            if (cached != s_sfxCache.end())
            {
                cached->second.lastUsed = GetTickCount();
                return &cached->second;
            }
        }
    }
    {
        auto retry = s_sfxRetryAt.find(path);
        if (retry != s_sfxRetryAt.end())
        {
            if (static_cast<long>(GetTickCount() - retry->second) < 0)
                return nullptr;
            s_sfxRetryAt.erase(retry);
        }
    }

    const bool lowMemoryCache = s_sfxBudget < kSfxCacheBudget;
    if (lowMemoryCache)
    {
        auto slow = s_sfxSlowNextDecode.find(path);
        if (slow != s_sfxSlowNextDecode.end() && static_cast<long>(GetTickCount() - slow->second) < 0)
            return nullptr;
    }

    int channels = 0, rate = 0;
    short *pcm = nullptr;
    const DWORD decodeStart = GetTickCount();
    int frames = platformDecodeVorbis(path, &channels, &rate, &pcm);
    const DWORD decodeMs = GetTickCount() - decodeStart;
    if (decodeMs >= kSfxSlowDecodeMs)
        s_sfxSlowNextDecode[path] = GetTickCount() + kSfxSlowRedecodeGapMs;
    if (decodeMs >= 30)
        MC_LOG_WARN("sound", "sfx decode %lums: %s (cache %luKB)\n", static_cast<unsigned long>(decodeMs),
                    path.c_str(), static_cast<unsigned long>(s_sfxCacheBytes / 1024));
    if (frames <= 0 || pcm == nullptr)
    {
        s_sfxRejected.insert(path);
        return nullptr;
    }
    if (channels <= 2 && !shrinkSfx(pcm, frames, channels, rate))
    {
        std::free(pcm);
        s_sfxRejected.insert(path);
        return nullptr;
    }
    const DWORD bytes = static_cast<DWORD>(frames) * static_cast<DWORD>(channels) * sizeof(short);
    if (bytes > kSfxMaxSample || channels > 2)
    {
        std::free(pcm);
        s_sfxRejected.insert(path);
        return nullptr;
    }
    while (s_sfxCacheBytes + bytes > s_sfxBudget && evictOneSfx())
    {
    }
    if (s_sfxCacheBytes + bytes > s_sfxBudget)
    {
        std::free(pcm);   // everything resident is playing; drop this one
        s_sfxRetryAt[path] = GetTickCount() + kSfxRetryDelayMs;
        return nullptr;
    }
    // Memory the APU can DMA from: contiguous, write-combined (see top).
    short *apuPcm = static_cast<short *>(XPhysicalAlloc(bytes, MAXULONG_PTR, 0, PAGE_READWRITE | PAGE_WRITECOMBINE));
    if (apuPcm == nullptr)
    {
        std::free(pcm);
        MC_LOG_WARN("sound", "sfx no APU memory for %s (%luKB)\n", path.c_str(),
                    static_cast<unsigned long>(bytes / 1024));
        s_sfxRetryAt[path] = GetTickCount() + kSfxRetryDelayMs;
        return nullptr;
    }
    std::memcpy(apuPcm, pcm, bytes);
    std::free(pcm);
    SfxSample &sample = s_sfxCache[path];
    sample.pcm = apuPcm;
    sample.bytes = bytes;
    sample.channels = channels;
    sample.sampleRate = rate;
    sample.lastUsed = GetTickCount();
    sample.decodeMs = decodeMs;
    s_sfxCacheBytes += bytes;
    if (!identity.empty())
        s_sfxIdentity[identity] = path;
    return &sample;
}

void playSfx(const std::string &path, float volume, float pitch)
{
    if (volume <= 0.0f)
        return;
    DsLock lock;
    const SfxSample *sample = getSfxSample(path);
    if (sample == nullptr)
        return;

    // Free voice, else the one that started longest ago.
    SfxVoice *voice = nullptr;
    for (SfxVoice &candidate : s_voices)
    {
        if (candidate.buffer == nullptr)
            continue;
        if (!voicePlaying(candidate)) { voice = &candidate; break; }
        if (voice == nullptr || candidate.startedAt < voice->startedAt)
            voice = &candidate;
    }
    if (voice == nullptr)
        return;

    WAVEFORMATEX format;
    XAudioCreatePcmFormat(static_cast<WORD>(sample->channels), static_cast<DWORD>(sample->sampleRate), 16, &format);
    voice->buffer->Stop();
    voice->buffer->SetFormat(&format);
    voice->buffer->SetBufferData(sample->pcm, sample->bytes);
    voice->buffer->SetCurrentPosition(0);
    float frequency = static_cast<float>(sample->sampleRate) * (pitch > 0.0f ? pitch : 1.0f);
    frequency = std::max<float>(DSBFREQUENCY_MIN, std::min<float>(DSBFREQUENCY_MAX, frequency));
    voice->buffer->SetFrequency(static_cast<DWORD>(frequency));
    voice->buffer->SetVolume(toDsVolume(volume));
    voice->buffer->Play(0, 0, 0);
    voice->sample = sample;
    voice->startedAt = GetTickCount();
}

void clearSfx()
{
    DsLock lock;
    for (SfxVoice &voice : s_voices)
    {
        if (voice.buffer != nullptr)
        {
            voice.buffer->Stop();
            voice.buffer->SetBufferData(nullptr, 0);
        }
        voice.sample = nullptr;
    }
    for (auto &entry : s_sfxCache)
        XPhysicalFree(entry.second.pcm);
    s_sfxCache.clear();
    s_sfxCacheBytes = 0;
    s_sfxRetryAt.clear();
    s_sfxIdentity.clear();
}

// ---- Streaming (music, records) --------------------------------------------
enum class StreamKind { None, Music, Streaming };

constexpr DWORD kStreamBytes = 64 * 1024;       // looping ring, stereo 16-bit
constexpr DWORD kStreamHalf = kStreamBytes / 2;

LPDIRECTSOUNDBUFFER s_stream = nullptr;
HANDLE s_streamThread = nullptr;
volatile LONG s_streamStop = 0;
volatile StreamKind s_streamKind = StreamKind::None;
std::string s_streamPath;
float s_streamVolume = 1.0f;

// Decodes the next half of the ring. Returns false once the stream (and the
// silence that lets its tail play out) is finished.
bool fillHalf(stb_vorbis *vorbis, int channels, DWORD offset, int &silentHalves)
{
    void *p1 = nullptr, *p2 = nullptr;
    DWORD b1 = 0, b2 = 0;
    {
        DsLock lock;
        if (FAILED(s_stream->Lock(offset, kStreamHalf, &p1, &b1, &p2, &b2, 0)))
            return false;
    }
    short *out = static_cast<short *>(p1);
    const int totalShorts = static_cast<int>(b1 / sizeof(short));
    int written = 0;
    if (vorbis != nullptr && silentHalves == 0)
    {
        while (written < totalShorts)
        {
            const int frames = stb_vorbis_get_samples_short_interleaved(vorbis, 2, out + written, totalShorts - written);
            if (frames <= 0)
                break;
            written += frames * 2;
        }
        (void)channels;
    }
    if (written < totalShorts)
    {
        std::memset(out + written, 0, static_cast<size_t>(totalShorts - written) * sizeof(short));
        ++silentHalves;
    }
    {
        DsLock lock;
        s_stream->Unlock(p1, b1, p2, b2);
    }
    return silentHalves < 3;
}

DWORD WINAPI streamThreadMain(LPVOID)
{
    int error = 0;
    stb_vorbis *vorbis = platformOpenVorbis(s_streamPath, &error);
    if (vorbis == nullptr)
    {
        // A silent failure here looked exactly like "no music": say so.
        MC_LOG_WARN("audio", "stream open failed (%d): %s\n", error, s_streamPath.c_str());
        s_streamKind = StreamKind::None;
        return 0;
    }
    const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
    {
        DsLock lock;
        WAVEFORMATEX format;
        XAudioCreatePcmFormat(2, info.sample_rate, 16, &format);
        s_stream->Stop();
        s_stream->SetFormat(&format);
        s_stream->SetCurrentPosition(0);
        s_stream->SetVolume(toDsVolume(s_streamVolume));
    }
    int silentHalves = 0;
    fillHalf(vorbis, info.channels, 0, silentHalves);
    fillHalf(vorbis, info.channels, kStreamHalf, silentHalves);
    {
        DsLock lock;
        s_stream->Play(0, 0, DSBPLAY_LOOPING);
    }
    DWORD nextHalf = 0;   // the half to refill once the cursor leaves it
    bool running = true;
    while (running && s_streamStop == 0)
    {
        Sleep(20);
        DWORD play = 0, write = 0;
        {
            DsLock lock;
            s_stream->GetCurrentPosition(&play, &write);
        }
        const DWORD playingHalf = play < kStreamHalf ? 0 : kStreamHalf;
        if (playingHalf != nextHalf)
        {
            running = fillHalf(vorbis, info.channels, nextHalf, silentHalves);
            nextHalf = nextHalf == 0 ? kStreamHalf : 0;
        }
    }
    {
        DsLock lock;
        s_stream->Stop();
    }
    stb_vorbis_close(vorbis);
    s_streamKind = StreamKind::None;
    return 0;
}

void stopStream()
{
    if (s_streamThread != nullptr)
    {
        InterlockedExchange(&s_streamStop, 1);
        WaitForSingleObject(s_streamThread, INFINITE);
        CloseHandle(s_streamThread);
        s_streamThread = nullptr;
    }
    s_streamKind = StreamKind::None;
}

bool streamActive()
{
    if (s_streamThread != nullptr && s_streamKind == StreamKind::None)
        stopStream();   // finished on its own; reap the thread
    return s_streamKind != StreamKind::None;
}

bool startStream(const std::string &path, float volume, StreamKind kind)
{
    if (s_stream == nullptr)
        return false;
    stopStream();
    s_streamPath = path;
    s_streamVolume = volume;
    s_streamKind = kind;
    InterlockedExchange(&s_streamStop, 0);
    s_streamThread = CreateThread(nullptr, 64 * 1024, streamThreadMain, nullptr, 0, nullptr);
    if (s_streamThread == nullptr)
    {
        s_streamKind = StreamKind::None;
        return false;
    }
    return true;
}
// Releases every voice and DirectSound itself (sound off until re-created).
void releaseDirectSound()
{
    stopStream();
    clearSfx();
    DsLock lock;
    for (SfxVoice &voice : s_voices)
    {
        if (voice.buffer != nullptr)
            voice.buffer->Release();
        voice.buffer = nullptr;
    }
    if (s_stream != nullptr)
        s_stream->Release();
    s_stream = nullptr;
    if (s_ds != nullptr)
        s_ds->Release();
    s_ds = nullptr;
}
} // namespace

// Called by the game's low-memory relief (Minecraft::runTick).
void xboxSoundMemoryPressure(bool low)
{
    DsLock lock;
    s_sfxBudget = low ? kSfxLowMemoryBudget : kSfxCacheBudget;
    while (s_sfxCacheBytes > s_sfxBudget && evictOneSfx())
    {
    }
}

SoundManager::SoundManager()
    : soundPoolSounds(), soundPoolStreaming(), soundPoolMusic(), soundVolume(0),
      options(nullptr), rand(), ticksBeforeMusic(rand.nextInt(12000)),
      currentMusicType(-1), timeUntilNextMusic(100)
{
}

void SoundManager::tryToSetLibraryAndCodecs()
{
    if (loaded)
        return;
    if (!s_dsLockReady)
    {
        InitializeCriticalSection(&s_dsLock);
        s_dsLockReady = true;
    }
    // Stereo unless the player picked Dolby Digital in the options: then the
    // APU encodes a 5.1 mix to AC-3 on the optical/HDMI output. Must be set
    // before DirectSound is created.
    s_dolbyActive = options != nullptr && options->dolbyDigital;
    DirectSoundOverrideSpeakerConfig(s_dolbyActive
        ? DSSPEAKER_COMBINED(DSSPEAKER_SURROUND, DSSPEAKER_ENABLE_AC3)
        : DSSPEAKER_STEREO);
    if (FAILED(DirectSoundCreate(nullptr, &s_ds, nullptr)))
    {
        MC_LOG_ERROR("audio", "DirectSoundCreate failed; sound off\n");
        return;
    }

    WAVEFORMATEX format;
    XAudioCreatePcmFormat(1, 44100, 16, &format);
    DSBUFFERDESC desc;
    std::memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.lpwfxFormat = &format;
    desc.dwBufferBytes = 0;   // voices play cached PCM via SetBufferData
    for (SfxVoice &voice : s_voices)
        if (FAILED(s_ds->CreateSoundBuffer(&desc, &voice.buffer, nullptr)))
            voice.buffer = nullptr;

    XAudioCreatePcmFormat(2, 44100, 16, &format);
    desc.dwBufferBytes = kStreamBytes;
    if (FAILED(s_ds->CreateSoundBuffer(&desc, &s_stream, nullptr)))
        s_stream = nullptr;

    loaded = true;
    MC_LOG_INFO("audio", "DirectSound ready (%d voices, stream %s, %s)\n", kSfxVoices,
                s_stream ? "ok" : "none", s_dolbyActive ? "Dolby Digital" : "stereo");
}

void SoundManager::loadSoundSettings(GameSettings *gamesettings)
{
    soundPoolStreaming.motionX = false;
    options = gamesettings;
    if (!loaded && (gamesettings == nullptr || gamesettings->soundVolume != 0.0f || gamesettings->musicVolume != 0.0f))
        tryToSetLibraryAndCodecs();
}

void SoundManager::onSoundOptionsChanged()
{
    if (!loaded && options && (options->soundVolume != 0.0f || options->musicVolume != 0.0f))
        tryToSetLibraryAndCodecs();
    if (!loaded || options == nullptr)
        return;
    if (options->dolbyDigital != s_dolbyActive)
    {
        // Output mode changed: DirectSound only takes a speaker config at creation.
        releaseDirectSound();
        loaded = false;
        tryToSetLibraryAndCodecs();
        return;
    }
    if (s_streamKind == StreamKind::Music)
    {
        if (options->musicVolume <= 0.0f)
        {
            stopStream();
        }
        else if (s_stream != nullptr)
        {
            s_streamVolume = options->musicVolume;
            DsLock lock;
            s_stream->SetVolume(toDsVolume(s_streamVolume));
        }
    }
}

void SoundManager::closeMinecraft()
{
    if (loaded)
        releaseDirectSound();
    loaded = false;
}

void SoundManager::addSound(const jstring &s, const std::string &file)
{
    if (audioPathHasExtension(file, ".ogg"))
        soundPoolSounds.addSound(s, file);
}

void SoundManager::addStreaming(const jstring &s, const std::string &file)
{
    if (audioPathHasExtension(file, ".ogg"))
        soundPoolStreaming.addSound(s, file);
}

void SoundManager::addMusic(const jstring &s, const std::string &file)
{
    if (!audioPathHasExtension(file, ".ogg"))
        return;
    // stb_vorbis only decodes Vorbis. newmusic/falorito.ogg is an Opus stream in
    // an .ogg file: every time the dice picked it the stream failed to open
    // ("stream open failed (34)") and the timer restarted at 10-20 min, so
    // 1 song in 13 meant silence. Look at the codec, not the extension.
    if (!platformOggIsVorbis(file))
    {
        MC_LOG_WARN("audio", "music %s is not Vorbis, skipped\n", file.c_str());
        return;
    }
    // Java 1.7.10 sounds.json: music.menu, music.game.creative, music.game.nether,
    // music.game.end and music.game.end.dragon have songs of their own. They go in
    // resources/music/<event>/; everything else is music.game.
    auto under = [&s](const char *dir) {
        const size_t n = std::strlen(dir);
        return s.size() > n && s.compare(0, n, dir) == 0;
    };
    if (under("menu/"))
        soundPoolMusicMenu.addSound(s, file);
    else if (under("creative/"))
        soundPoolMusicCreative.addSound(s, file);
    else if (under("nether/"))
        soundPoolMusicNether.addSound(s, file);
    else if (under("end/"))
        soundPoolMusicEnd.addSound(s, file);
    else if (under("boss/"))
        soundPoolMusicBoss.addSound(s, file);
    else
        soundPoolMusic.addSound(s, file);
}

bool SoundManager::playMusicFileNow(const std::string &file)
{
    if (!loaded || !options || options->musicVolume == 0.0f)
        return false;
    if (!audioPathHasExtension(file, ".ogg") || streamActive())
        return false;
    if (!startStream(file, options->musicVolume, StreamKind::Music))
        return false;
    // The startup theme plays where Java 1.7.10 plays music.menu, so the ticker
    // treats it as a menu song: it stops when a world opens, as Java's does.
    currentMusicType = MUSIC_MENU;
    MC_LOG_INFO("audio", "startup music %s (menu songs=%d game=%d creative=%d nether=%d end=%d)\n", file.c_str(),
                static_cast<int>(soundPoolMusicMenu.numberOfSoundPoolEntries),
                static_cast<int>(soundPoolMusic.numberOfSoundPoolEntries),
                static_cast<int>(soundPoolMusicCreative.numberOfSoundPoolEntries),
                static_cast<int>(soundPoolMusicNether.numberOfSoundPoolEntries),
                static_cast<int>(soundPoolMusicEnd.numberOfSoundPoolEntries));
    return true;
}

void SoundManager::playRandomMusicIfReady()
{
    // The 1.7.10 MusicTicker (updateMusicTicker, run from Minecraft::runTick)
    // owns the music now. This 1.2.5 entry point is still called by
    // PlayerControllerSP/MP every tick; counting here as well would play songs
    // on two clocks.
}

namespace
{
// MusicTicker$MusicType delays (ticks), same order as SoundManager::MusicType.
const int kMusicMinDelay[] = {20, 12000, 1200, 0x7fffffff, 1200, 0, 6000};
const int kMusicMaxDelay[] = {600, 24000, 3600, 0x7fffffff, 3600, 0, 24000};

// MathHelper.getRandomIntegerInRange: min + nextInt(max - min + 1), or min.
int musicRandomRange(Random &rand, int lo, int hi)
{
    if (lo >= hi)
        return lo;
    return lo + rand.nextInt(hi - lo + 1);
}
} // namespace

SoundPoolEntry *SoundManager::pickMusic(int musicType)
{
    switch (musicType)
    {
    case MUSIC_MENU:     return soundPoolMusicMenu.getRandomSound();
    case MUSIC_GAME:     return soundPoolMusic.getRandomSound();
    case MUSIC_NETHER:   return soundPoolMusicNether.getRandomSound();
    case MUSIC_END:      return soundPoolMusicEnd.getRandomSound();
    case MUSIC_END_BOSS: return soundPoolMusicBoss.getRandomSound();
    case MUSIC_CREATIVE:
    {
        // 1.7.10 sounds.json lists creative1-6 AND every music.game song under
        // music.game.creative, each with the same weight.
        const int creative = soundPoolMusicCreative.numberOfSoundPoolEntries;
        const int game = soundPoolMusic.numberOfSoundPoolEntries;
        if (creative + game <= 0)
            return nullptr;
        const int pick = rand.nextInt(creative + game);
        return pick < creative ? soundPoolMusicCreative.allSoundPoolEntries[pick]
                               : soundPoolMusic.allSoundPoolEntries[pick - creative];
    }
    default:             return nullptr;   // credits: no song shipped
    }
}

void SoundManager::updateMusicTicker(int musicType)
{
    if (musicType < MUSIC_MENU || musicType > MUSIC_END)
        return;
#if MC_LOG_LEVEL > 0
    // 10-12 and 26-12 logs: no song in a whole session. Once a minute say
    // where the countdown is and what blocks it.
    static int s_musicCalls = 0;
    if (++s_musicCalls % 1200 == 0)
        MC_LOG_INFO("audio", "music ticker type=%d next=%d playing=%d loaded=%d vol=%.2f stream=%d\n",
                    musicType, static_cast<int>(timeUntilNextMusic), currentMusicType,
                    loaded ? 1 : 0, options != nullptr ? options->musicVolume : -1.0f,
                    static_cast<int>(s_streamKind));
#endif
    if (!loaded || !options || options->musicVolume == 0.0f)
        return;

    if (currentMusicType >= 0)
    {
        // Java: a song of another type stops (menu song when a world opens,
        // game song in the Nether) and the next one comes within half the new
        // type's minimum delay.
        if (musicType != currentMusicType && s_streamKind == StreamKind::Music)
        {
            stopStream();
            timeUntilNextMusic = musicRandomRange(rand, 0, kMusicMinDelay[musicType] / 2);
        }
        if (!streamActive() || s_streamKind != StreamKind::Music)
        {
            currentMusicType = -1;
            timeUntilNextMusic = std::min(musicRandomRange(rand, kMusicMinDelay[musicType], kMusicMaxDelay[musicType]),
                                          static_cast<int>(timeUntilNextMusic));
        }
    }

    if (currentMusicType < 0)
    {
        if (timeUntilNextMusic > 0)
        {
            --timeUntilNextMusic;
            return;
        }
        // One stream only: a jukebox record keeps it, the song waits.
        if (streamActive())
            return;
        SoundPoolEntry *entry = pickMusic(musicType);
        if (entry != nullptr && startStream(entry->soundUrl, options->musicVolume, StreamKind::Music))
        {
            currentMusicType = musicType;
            timeUntilNextMusic = 0x7fffffff;
            MC_LOG_INFO("audio", "random music %s started (type %d)\n", entry->soundUrl.c_str(), musicType);
        }
        else
        {
            // No song for this type (menu, Nether, End without their songs) or
            // the stream failed: wait a full delay instead of retrying every tick.
            timeUntilNextMusic = musicRandomRange(rand, kMusicMinDelay[musicType], kMusicMaxDelay[musicType]);
            if (entry != nullptr)
                MC_LOG_INFO("audio", "random music %s FAILED (type %d)\n", entry->soundUrl.c_str(), musicType);
        }
    }
}

void SoundManager::setListenerPosition(EntityLivingBase *entityliving, float partialTick)
{
    if (!loaded)
        return;
    {
        // DirectSound's periodic housekeeping; the XDK wants it every frame.
        DsLock lock;
        DirectSoundDoWork();
    }
    if (options && options->soundVolume != 0.0f)
        updateAudioListener(s_listener, entityliving, partialTick);
}

void SoundManager::playStreaming(const jstring &s, float x, float y, float z, float f3, float)
{
    if (!loaded || !options || (options->soundVolume == 0.0f && !s.empty()))
        return;
    if (s.empty())
    {
        if (s_streamKind == StreamKind::Streaming)
            stopStream();
        return;
    }
    if (f3 <= 0.0f)
        return;
    const float attenuation = audioStreamingAttenuation(s_listener, x, y, z);
    if (attenuation <= 0.0f)
        return;
    SoundPoolEntry *entry = soundPoolStreaming.getRandomSoundFromSoundPool(s);
    // Java 1.7.10: jukebox discs follow the Records slider.
    if (entry && startStream(entry->soundUrl,
                             0.5f * attenuation * options->soundVolume * options->soundCategoryVolume[GameSettings::SOUND_RECORDS],
                             StreamKind::Streaming))
        ticksBeforeMusic = rand.nextInt(12000) + 12000;
}

void SoundManager::playSound(const jstring &s, float x, float y, float z, float volume, float pitch)
{
    if (!loaded || !options || options->soundVolume == 0.0f)
        return;
    std::string url;
    float range = 0.0f;
    if (resolveSound1165(s, volume, pitch, range, url))
    {
        if (url.empty() || volume <= 0.0f)
            return;
        const float attenuation = audioSpatialAttenuationRange(s_listener, x, y, z, range);
        if (attenuation > 0.0f)
            playSfx(url, std::min(volume, 1.0f) * attenuation * options->soundLevelFor(s), pitch);
        return;
    }
    SoundPoolEntry *entry = soundPoolSounds.getRandomSoundFromSoundPool(s);
    if (entry && volume > 0.0f)
    {
        const float attenuation = audioSpatialAttenuation(s_listener, x, y, z, volume);
        if (attenuation <= 0.0f)
            return;
        playSfx(entry->soundUrl, std::min(volume, 1.0f) * attenuation * options->soundLevelFor(s), pitch);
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
            playSfx(url, std::min(volume, 1.0f) * 0.25f * options->soundLevelFor(s), pitch);
        return;
    }
    SoundPoolEntry *entry = soundPoolSounds.getRandomSoundFromSoundPool(s);
    if (entry)
        playSfx(entry->soundUrl, std::min(volume, 1.0f) * 0.25f * options->soundLevelFor(s), pitch);
}

#endif
