// Mojang 1.16.5 sound events on top of the per-platform SoundManager (shared by
// every SoundManager_<platform>.cpp; see SoundEvents1165.h).
#include "SoundManager.h"

#include <algorithm>

#include "SoundEvents1165.h"

void SoundManager::addSound1165(const jstring &s, const std::string &file)
{
    // Key = the 1.16.5 sounds.json name: the path without its extension
    // ("block/lantern/break1"), whatever the platform's format is (.ogg/.adp).
    const std::string::size_type dot = s.rfind('.');
    const std::string::size_type slash = s.rfind('/');
    const std::string key = dot != std::string::npos && (slash == std::string::npos || dot > slash)
        ? s.substr(0, dot) : std::string(s);
    sounds1165.emplace(key, file);
}

bool SoundManager::resolveSound1165(const jstring &s, float &volume, float &pitch, float &range,
                                    std::string &url) const
{
    url.clear();
    const SoundEvents1165::Event *event = SoundEvents1165::find(s);
    if (event == nullptr)
        return false;

    const SoundEvents1165::Entry *entry = SoundEvents1165::pick(event);
    if (entry == nullptr)
        return true;
    const auto it = sounds1165.find(entry->file);
    if (it == sounds1165.end())
        return true;

    // from Mojang 1.16.5 AbstractSoundInstance.getVolume/getPitch (instance
    // value times the picked Sound's), SoundEngine.play (heard within
    // max(volume, 1) * attenuation_distance) and SoundEngine.calculatePitch
    // (clamped to 0.5..2). The 0..1 volume clamp of calculateVolume is the
    // platform's min(volume, 1).
    volume *= entry->volume;
    pitch = std::min(std::max(pitch * entry->pitch, 0.5f), 2.0f);
    range = std::max(volume, 1.0f) * static_cast<float>(entry->attenuationDistance);
    url = it->second;
    return true;
}
