#include "SuperSecretSettings.h"

#include "EntityRenderer.h"
#include "Minecraft.h"
#include "platform/XboxPostFx.h"

namespace supersecret
{
namespace
{
// 1.5-style names of the data dir; one or two per Java category.
const char *const kSounds[] = {
    "mob.cow", "mob.pig", "mob.chicken", "mob.sheep", "mob.wolf.bark", "mob.cat.meow",
    "mob.zombie", "mob.skeleton", "mob.ghast.moan", "mob.endermen.idle", "mob.blaze.breathe",
    "random.explode", "random.burp", "random.levelup", "random.door_open", "random.glass",
    "ambient.weather.thunder", "ambient.weather.rain", "dig.stone", "step.grass",
};
}

const char *randomSound(Minecraft *mc)
{
    static unsigned s_seed = 0x2545F491u;
    s_seed = s_seed * 1103515245u + 12345u + (mc != nullptr ? static_cast<unsigned>(mc->ingameGUI != nullptr) : 0u);
    return kSounds[(s_seed >> 16) % (sizeof(kSounds) / sizeof(kSounds[0]))];
}

bool available()
{
    return postfx::isAvailable(postfx::INVERT);
}

void press(Minecraft *mc)
{
    if (mc != nullptr && mc->entityRenderer != nullptr)
        mc->entityRenderer->activateNextShader();
}
} // namespace supersecret
