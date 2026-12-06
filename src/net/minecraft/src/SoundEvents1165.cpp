#include "SoundEvents1165.h"

#include <cstring>

#include "SoundEvents1165Data.h"
#include "java/Random.h"

namespace SoundEvents1165
{
const Event *find(const std::string &name)
{
    int lo = 0;
    int hi = kEventCount - 1;
    while (lo <= hi)
    {
        const int mid = (lo + hi) / 2;
        const int c = std::strcmp(kEvents[mid].name, name.c_str());
        if (c == 0)
            return &kEvents[mid];
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return nullptr;
}

const Entry *pick(const Event *event)
{
    if (event == nullptr || event->count <= 0)
        return nullptr;
    // One Random per event, like the per-WeighedSoundEvents field in 1.16.5.
    static Random s_random[kEventCount];
    Random &random = s_random[event - kEvents];

    int total = 0;
    for (int i = 0; i < event->count; ++i)
        total += kEntries[event->first + i].weight;
    if (total == 0)
        return nullptr;

    int r = random.nextInt(total);
    for (int i = 0; i < event->count; ++i)
    {
        const Entry &entry = kEntries[event->first + i];
        r -= entry.weight;
        if (r < 0)
            return &entry;
    }
    return nullptr;
}
}
