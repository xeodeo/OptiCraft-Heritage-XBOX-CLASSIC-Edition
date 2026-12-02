#pragma once

#include <string>

bool legacyUiDefaultEnabled();
const char *legacyUiTitleResourcePath();
// Logo alternativo que alterna con el principal en el main menu (OptiCraft
// Heritage <-> Minecraft Edition).
const char *legacyUiTitleEditionResourcePath();
std::string legacyUiOptionLabel(bool enabled);
