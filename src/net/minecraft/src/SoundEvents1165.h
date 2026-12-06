#pragma once

#include <string>

class Random;

// Mojang 1.16.5 sound events (NewFeatures content). In 1.16.5 a sound event is
// not a folder like the 1.5.2 pools ("step.stone" = every step/stone<n>): it is
// a list of exact files from sounds.json, each with its own weight, volume,
// pitch and attenuation distance, and two events may share files
// (block.lantern.step plays the lantern break files). The table is generated
// from sounds.json by tools/nether1165/sounds_1165.py; the files live under
// resources/sound1165/<1.16.5 path> so they never join a 1.5.2 pool.
//
// Event names never collide with 1.5.2 names (1.5.2 has no block./item./
// particle. sounds), so SoundManager::playSound takes either.
namespace SoundEvents1165
{
// from Mojang 1.16.5 Sound (SoundEventRegistrationSerializer defaults:
// volume 1, pitch 1, weight 1, attenuation_distance 16, stream false).
struct Entry
{
    const char *file;
    float volume;
    float pitch;
    int weight;
    int attenuationDistance;
    bool stream;
};

struct Event
{
    const char *name;
    int first;
    int count;
};

// nullptr when the name is not a 1.16.5 event of the table.
const Event *find(const std::string &name);

// from Mojang 1.16.5 WeighedSoundEvents.getSound: nextInt(total weight), then
// walk the entries subtracting each weight until it goes below 0. Every event
// has its own java.util.Random, as every WeighedSoundEvents does.
const Entry *pick(const Event *event);
}
