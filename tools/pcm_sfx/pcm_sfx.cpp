// Decodes one .ogg effect into the "MCPC" raw PCM file the Xbox reads straight
// from assets.pak (see platformReadPcmSfx in VorbisAssetOpen.h).
// Same decoder (the tree's stb_vorbis) and the same shrink as the game's
// shrinkSfx, so the samples match what the console made from the .ogg.
// Built 32-bit with /arch:IA32 so the float math is x87, like the console.
//   pcm_sfx <in.ogg> <out>      exit 0 = written, 2 = left as .ogg
#include "../../src/pc/external/stb_vorbis.h"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>

static const size_t kSfxMaxSample = 384 * 1024; // = SoundManager_XBOX.cpp

static bool shrinkSfx(short *pcm, int &frames, int &channels, int &rate)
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
            return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 1;
    int error = 0;
    stb_vorbis *v = stb_vorbis_open_filename(argv[1], &error, nullptr);
    if (!v)
        return 2;
    const stb_vorbis_info info = stb_vorbis_get_info(v);
    const unsigned frames = stb_vorbis_stream_length_in_samples(v);
    if (info.channels <= 0 || info.channels > 2 || frames == 0)
    {
        stb_vorbis_close(v);
        return 2;
    }
    short *data = static_cast<short *>(std::malloc(size_t(frames) * info.channels * sizeof(short)));
    int decoded = 0;
    while (decoded < int(frames))
    {
        const int got = stb_vorbis_get_samples_short_interleaved(v, info.channels, data + size_t(decoded) * info.channels,
                                                                 (int(frames) - decoded) * info.channels);
        if (got <= 0)
            break;
        decoded += got;
    }
    stb_vorbis_close(v);
    int ch = info.channels, rate = int(info.sample_rate), fr = decoded;
    if (fr <= 0 || !shrinkSfx(data, fr, ch, rate))
        return 2;
    FILE *out = std::fopen(argv[2], "wb");
    if (!out)
        return 1;
    const std::uint32_t hdr[3] = {std::uint32_t(ch), std::uint32_t(rate), std::uint32_t(fr)};
    std::fwrite("MCPC", 1, 4, out);
    std::fwrite(hdr, 4, 3, out);
    std::fwrite(data, sizeof(short), size_t(fr) * ch, out);
    std::fclose(out);
    return 0;
}
