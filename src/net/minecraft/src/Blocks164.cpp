#include "Blocks164.h"

#include <cstring>

#include "Block.h"
#include "RenderEngine.h"

namespace Blocks164
{
namespace
{
int s_textureId = -1;

// Same order as ItemDye::dyeColors (the colour part of the item name keys).
const char *const kColourEn[16] = {
    "Black", "Red", "Green", "Brown", "Blue", "Purple", "Cyan", "Light Gray",
    "Gray", "Pink", "Lime", "Yellow", "Light Blue", "Magenta", "Orange", "White"};
// Feminine: both "alfombra" and "arcilla" are.
const char *const kColourEs[16] = {
    "negra", "roja", "verde", "marr\xc3\xb3n", "azul", "morada", "cian", "gris claro",
    "gris", "rosa", "verde lima", "amarilla", "azul claro", "magenta", "naranja", "blanca"};
const char *const kColourKey[16] = {
    "black", "red", "green", "brown", "blue", "purple", "cyan", "silver",
    "gray", "pink", "lime", "yellow", "lightBlue", "magenta", "orange", "white"};

std::string s_scratch[2][16][2];
bool s_built = false;

void buildNames()
{
    // en_US 1.6.4: "<Colour> Carpet" (white is plain "Carpet") and
    // "<Colour> Stained Clay".
    for (int c = 0; c < 16; ++c)
    {
        s_scratch[0][c][0] = c == 15 ? std::string("Carpet") : std::string(kColourEn[c]) + " Carpet";
        s_scratch[0][c][1] = std::string(kColourEn[c]) + " Stained Clay";
        s_scratch[1][c][0] = c == 15 ? std::string("Alfombra") : std::string("Alfombra ") + kColourEs[c];
        s_scratch[1][c][1] = std::string("Arcilla tintada ") + kColourEs[c];
    }
    s_built = true;
}
}

void loadTexture(RenderEngine *engine)
{
    if (engine != nullptr)
        s_textureId = engine->getTexture(ATLAS_FILE);
}

int textureId()
{
    return s_textureId;
}

bool usesAtlas(const Block *block)
{
    return block != nullptr && std::strcmp(block->getTextureFile(), ATLAS_FILE) == 0;
}

const char *translatedName(const std::string &key, bool spanish)
{
    if (key == "hayBlock") return spanish ? "Bala de heno" : "Hay Bale";
    if (key == "blockCoal") return spanish ? "Bloque de carb\xc3\xb3n" : "Block of Coal";
    if (key == "clayHardened") return spanish ? "Arcilla endurecida" : "Hardened Clay";
    const bool carpet = key.compare(0, 11, "woolCarpet.") == 0;
    const bool clay = key.compare(0, 20, "clayHardenedStained.") == 0;
    if (!carpet && !clay)
        return nullptr;
    const std::string colour = key.substr(carpet ? 11 : 20);
    if (!s_built)
        buildNames();
    for (int c = 0; c < 16; ++c)
        if (colour == kColourKey[c])
            return s_scratch[spanish ? 1 : 0][c][carpet ? 0 : 1].c_str();
    return nullptr;
}
}
