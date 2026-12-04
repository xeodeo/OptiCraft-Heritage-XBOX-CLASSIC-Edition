#pragma once

class GameSettings;

// Title-screen style resolution, from erluza 997144c6 (OptiCraft Heritage
// "101" branch). Kept apart from GuiMainMenu so the priority rule lives in one
// place:
//
//   1. newMainMenu  -> New "101" title (NewMainMenu)
//   2. legacyUI     -> Legacy console title (our default)
//   3. otherwise    -> classic Java-style title
//
// In our tree newMainMenu defaults to false (user 04-12-2026: "como opcion; el
// Legacy se queda"), so with the option untouched GuiMainMenu takes exactly
// the same Legacy/Classic path as before the port.
enum class MainMenuStyle
{
    Classic,
    Legacy,
    New
};

MainMenuStyle resolveMainMenuStyle(bool newMainMenu, bool legacyUI);
MainMenuStyle resolveMainMenuStyle(const GameSettings *settings);
