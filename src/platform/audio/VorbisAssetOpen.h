#pragma once

// stb_vorbis openers that accept a "pak://" path (AssetPak) as well as a
// loose file. A pak entry is opened as a file section on a handle of the
// caller's own -- stb_vorbis owns and closes it -- so a decoder on the audio
// thread never shares a file position with the main thread's loader.

#include "pc/external/stb_vorbis.h"
#include "platform/storage/AssetPak.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

inline stb_vorbis *platformOpenVorbis(const std::string &path, int *error)
{
    if (!AssetPak::isPakPath(path))
        return stb_vorbis_open_filename(path.c_str(), error, nullptr);

    std::uint32_t dataOffset = 0;
    std::uint32_t size = 0;
    if (!AssetPak::locate(AssetPak::keyOf(path), &dataOffset, &size))
        return nullptr;
    std::FILE *file = std::fopen(AssetPak::archivePath().c_str(), "rb");
    if (file == nullptr)
        return nullptr;
    if (std::fseek(file, static_cast<long>(dataOffset), SEEK_SET) != 0)
    {
        std::fclose(file);
        return nullptr;
    }
    stb_vorbis *vorbis = stb_vorbis_open_file_section(file, 1, error, nullptr,
                                                      static_cast<unsigned int>(size));
    if (vorbis == nullptr)
        std::fclose(file);
    return vorbis;
}

// True unless the first Ogg page carries an Opus header. stb_vorbis cannot
// decode Opus, and an .ogg name says nothing about the codec inside. Anything
// unreadable counts as Vorbis so the old behaviour (try it) is kept.
inline bool platformOggIsVorbis(const std::string &path)
{
    std::FILE *file = nullptr;
    if (AssetPak::isPakPath(path))
    {
        std::uint32_t dataOffset = 0, size = 0;
        if (!AssetPak::locate(AssetPak::keyOf(path), &dataOffset, &size))
            return true;
        file = std::fopen(AssetPak::archivePath().c_str(), "rb");
        if (file != nullptr && std::fseek(file, static_cast<long>(dataOffset), SEEK_SET) != 0)
        {
            std::fclose(file);
            return true;
        }
    }
    else
        file = std::fopen(path.c_str(), "rb");
    if (file == nullptr)
        return true;
    char head[64] = {};
    const std::size_t got = std::fread(head, 1, sizeof head, file);
    std::fclose(file);
    for (std::size_t i = 0; i + 8 <= got; ++i)
        if (std::memcmp(head + i, "OpusHead", 8) == 0)
            return false;
    return true;
}

// Effects can ship already decoded ("MCPC" header + interleaved 16-bit PCM)
// under their .ogg name: scripts/pcm_sfx.py writes them into assets.pak.
// Decoding an .ogg on the Xbox took 40-80 ms on the main thread, one hitch per
// new sound (10-12 Nether log: piglin/hoglin steps, fire, ghast). Raw PCM is
// the very samples stb_vorbis would produce, so nothing changes in what is
// heard; a real Ogg (texture packs, an older pak) still goes through the
// decoder below.
struct PcmSfxHeader
{
    char magic[4];               // "MCPC"
    std::uint32_t channels;      // little-endian, like the PCM
    std::uint32_t sampleRate;
    std::uint32_t frames;
};

// Returns frames read (>0), 0 when the file is not an MCPC file, -1 on error.
inline int platformReadPcmSfx(const std::string &path, int *channels, int *sampleRate, short **output)
{
    std::FILE *file = nullptr;
    std::uint32_t size = 0;
    if (AssetPak::isPakPath(path))
    {
        std::uint32_t dataOffset = 0;
        if (!AssetPak::locate(AssetPak::keyOf(path), &dataOffset, &size))
            return -1;
        file = std::fopen(AssetPak::archivePath().c_str(), "rb");
        if (file == nullptr)
            return -1;
        if (std::fseek(file, static_cast<long>(dataOffset), SEEK_SET) != 0)
        {
            std::fclose(file);
            return -1;
        }
    }
    else
    {
        file = std::fopen(path.c_str(), "rb");
        if (file == nullptr)
            return -1;
        std::fseek(file, 0, SEEK_END);
        size = static_cast<std::uint32_t>(std::ftell(file));
        std::fseek(file, 0, SEEK_SET);
    }
    PcmSfxHeader header;
    if (size < sizeof header || std::fread(&header, sizeof header, 1, file) != 1 ||
        header.magic[0] != 'M' || header.magic[1] != 'C' || header.magic[2] != 'P' || header.magic[3] != 'C')
    {
        std::fclose(file);
        return 0;
    }
    const std::size_t bytes = static_cast<std::size_t>(header.frames) * header.channels * sizeof(short);
    if (header.channels == 0 || header.channels > 2 || header.frames == 0 ||
        bytes > size - sizeof header)
    {
        std::fclose(file);
        return -1;
    }
    short *data = static_cast<short *>(std::malloc(bytes));
    if (data == nullptr || std::fread(data, 1, bytes, file) != bytes)
    {
        std::free(data);
        std::fclose(file);
        return -1;
    }
    std::fclose(file);
    if (channels != nullptr)
        *channels = static_cast<int>(header.channels);
    if (sampleRate != nullptr)
        *sampleRate = static_cast<int>(header.sampleRate);
    *output = data;
    return static_cast<int>(header.frames);
}

// stb_vorbis_decode_filename() for either kind of path: whole stream to
// interleaved 16-bit PCM in a malloc'd buffer the caller frees. Returns the
// sample count per channel, or -1.
inline int platformDecodeVorbis(const std::string &path, int *channels, int *sampleRate, short **output)
{
    const int pcmFrames = platformReadPcmSfx(path, channels, sampleRate, output);
    if (pcmFrames != 0)
        return pcmFrames;

    int error = 0;
    stb_vorbis *vorbis = platformOpenVorbis(path, &error);
    if (vorbis == nullptr)
        return -1;

    const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
    const unsigned int frames = stb_vorbis_stream_length_in_samples(vorbis);
    if (info.channels <= 0 || frames == 0)
    {
        stb_vorbis_close(vorbis);
        return -1;
    }
    short *data = static_cast<short *>(std::malloc(static_cast<std::size_t>(frames) *
                                                   static_cast<std::size_t>(info.channels) * sizeof(short)));
    if (data == nullptr)
    {
        stb_vorbis_close(vorbis);
        return -1;
    }
    int decoded = 0;
    while (decoded < static_cast<int>(frames))
    {
        const int got = stb_vorbis_get_samples_short_interleaved(
            vorbis, info.channels, data + static_cast<std::size_t>(decoded) * info.channels,
            (static_cast<int>(frames) - decoded) * info.channels);
        if (got <= 0)
            break;
        decoded += got;
    }
    stb_vorbis_close(vorbis);
    if (decoded <= 0)
    {
        std::free(data);
        return -1;
    }
    if (channels != nullptr)
        *channels = info.channels;
    if (sampleRate != nullptr)
        *sampleRate = static_cast<int>(info.sample_rate);
    *output = data;
    return decoded;
}
