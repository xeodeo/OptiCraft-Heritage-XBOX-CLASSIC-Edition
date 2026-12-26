#pragma once

class Minecraft;

// Java 1.7.10 GuiOptions$1 (the "Super Secret Settings..." button, id 8675309): pressing it plays a
// random sound of the animal, block, mob, player or weather categories at half volume
// (SoundHandler.getRandomSoundFromCategories) and switches to the next post effect.
namespace supersecret
{
const char *randomSound(Minecraft *mc);
// The button is only offered where the effects exist (Xbox pixel shaders).
bool available();
void press(Minecraft *mc);
}
