#include "platform/Log.h"
#include "TexturePackList.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
#include <filesystem>
#endif
#include <iostream>
#include "TexturePackDefault.h"
#include "TexturePackCustom.h"
#if defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)
#include "TexturePackFolder.h"
#include "TexturePackPak.h"
#include "TexturePackZip.h"
#include "java/File.h"
#include "platform/Storage.h"
#if defined(PS2_PLATFORM)
#include "platform/storage/PathUtils.h"
#include "ps2/storage/assets/Ps2Assets.h"
#endif
#include <memory>
#endif
#include "Minecraft.h"
#include "GameSettings.h"
#include "RenderGlobal.h"
#include "java/String.h"

#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
namespace fs = std::filesystem;
#endif

TexturePackList::TexturePackList(Minecraft *minecraft, const std::string &file) :
	mc(minecraft),
	defaultTexturePack(new TexturePackDefault()),
	selectedTexturePack(nullptr)
{
	texturePackDir = file + "/texturepacks";
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
	if (!fs::exists(texturePackDir))
	{
		fs::create_directories(texturePackDir);
	}
#endif
	currentTexturePack = minecraft->gameSettings->skin;
	updateAvailableTexturePacks();
	selectedTexturePack->loadTexturePack();
}

TexturePackList::~TexturePackList()
{
	if (selectedTexturePack != nullptr)
		selectedTexturePack->closeTexturePackFile();
	for (auto &entry : soundPool)
		delete entry.second;
	soundPool.clear();
	availableTexturePacks.clear();
	delete defaultTexturePack;
	defaultTexturePack = nullptr;
	selectedTexturePack = nullptr;
}

#if defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)
static std::string consolePackRoot()
{
#if defined(XBOX_PLATFORM)
	return "D:\\texturepacks";
#else
	return PlatformStorage::join(Ps2Assets::installDir(), "texturepacks");
#endif
}
#endif

bool TexturePackList::deleteTexturePack(TexturePackBase *pack)
{
#if defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)
	// User 04-12: downloaded packs could not be removed from the console at all (Xbox and PS2).
	if (pack == nullptr || pack == defaultTexturePack)
		return false;
	const std::string key = pack->texturePackFolder;
	std::string fileName;
	if (key.rfind("pak:", 0) == 0 || key.rfind("zip:", 0) == 0)
		fileName = key.substr(4);
	else
		return false; // unzipped folders are not deleted from the console
#if defined(XBOX_PLATFORM)
	const std::string path = consolePackRoot() + "\\" + fileName;
#else
	const std::string path = PlatformStorage::join(consolePackRoot(), fileName);
#endif
	if (pack == selectedTexturePack)
		setTexturePack(defaultTexturePack);
	// The pack keeps its .pak/.zip open: destroy it before the unlink.
	soundPool.erase(key);
	availableTexturePacks.erase(std::remove(availableTexturePacks.begin(), availableTexturePacks.end(), pack),
		availableTexturePacks.end());
	delete pack;
	const bool removed = PlatformStorage::removeFile(path);
	MC_LOG_INFO("assets", "delete texture pack %s -> %d\n", path.c_str(), removed ? 1 : 0);
	updateAvailableTexturePacks();
	return removed;
#else
	(void)pack;
	return false;
#endif
}

bool TexturePackList::setTexturePack(TexturePackBase *texturepackbase)
{
	if (texturepackbase == selectedTexturePack || !texturepackbase->isUsable())
	{
		return false;
	}
	else
	{
		selectedTexturePack->closeTexturePackFile();
		currentTexturePack = texturepackbase->texturePackFileName;
		selectedTexturePack = texturepackbase;
		mc->gameSettings->skin = currentTexturePack;
		mc->gameSettings->saveOptions();
		selectedTexturePack->loadTexturePack();
		// The chunk meshes bake each vertex's biome colour, and a pack can
		// bring its own colormaps (CustomColorizer: misc/grasscolor.png,
		// watercolorX...). Jolicraft's grass map is almost white because its
		// grass tile is already green; after going back to Default the old
		// meshes kept that white tint over the grey default tile, so grass
		// stayed grey until each chunk happened to rebuild (user 03-12-2026,
		// PS2). Rebuild them on every real pack change.
		if (mc->theWorld != nullptr && mc->renderGlobal != nullptr)
			mc->renderGlobal->markAllRenderersDirty();
		return true;
	}
}

void TexturePackList::updateAvailableTexturePacks()
{
	std::vector<TexturePackBase*> arraylist;
	selectedTexturePack = nullptr;
	arraylist.push_back(defaultTexturePack);

#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
	if (fs::exists(texturePackDir) && fs::is_directory(texturePackDir))
	{
		for (const auto &entry : fs::directory_iterator(texturePackDir))
		{
			if (!entry.is_regular_file()) continue;
			std::string filename = entry.path().filename().string();
			const jstring lowerName = String::toLowerCaseJava(jstring(filename));
			if (lowerName.size() < 4 || lowerName.compare(lowerName.size() - 4, 4, ".zip") != 0) continue;

			auto file = entry.path();
			// libc++ represents file_time_type with rep __int128 and has not std::to_string for him (ambiguous call).
			const auto mtime = static_cast<long long>(fs::last_write_time(file).time_since_epoch().count());
			std::string s = filename + ":" + std::to_string(fs::file_size(file)) + ":" + std::to_string(mtime);

			try
			{
				auto it = soundPool.find(s);
				if (it == soundPool.end())
				{
					TexturePackCustom *texturepackcustom = new TexturePackCustom(file.string());
					texturepackcustom->texturePackFolder = s;
					soundPool[s] = texturepackcustom;
					texturepackcustom->getTexturePackFolder(mc);
				}
				TexturePackBase *texturepackbase1 = soundPool[s];
				if (texturepackbase1->texturePackFileName == currentTexturePack)
				{
					selectedTexturePack = texturepackbase1;
				}
				arraylist.push_back(texturepackbase1);
			}
			catch (std::exception &ioexception)
			{
				MC_LOG_ERROR("game", "%s\n", ioexception.what());
			}
		}
	}
#elif defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)
	// Console: packs in texturepacks/ next to the executable (D:\texturepacks on Xbox,
	// <installDir>/texturepacks on PS2 e.g. mass:/MCBETA/texturepacks), either one .pak
	// file each, an unzipped folder, or a Java pack's .zip as downloaded. What a pack
	// lacks comes from the game's own data.
	const std::string packRootPath = consolePackRoot();
	std::unique_ptr<File> packRoot(File::open(jstring(packRootPath)));
	if (packRoot != nullptr && packRoot->isDirectory())
	{
		for (std::unique_ptr<File> &entry : packRoot->listFiles())
		{
			if (entry == nullptr)
				continue;
			const std::string name = entry->getName();
			const jstring lowerName = String::toLowerCaseJava(jstring(name));
			const bool isPak = lowerName.size() > 4 && lowerName.compare(lowerName.size() - 4, 4, ".pak") == 0;
			const bool isZip = lowerName.size() > 4 && lowerName.compare(lowerName.size() - 4, 4, ".zip") == 0;
			const bool isFolder = entry->isDirectory();
			if (!isFolder && !isPak && !isZip)
				continue;
			// Downloader leftovers are never packs. On the real PS2's exFAT USB (04-12) a deleted
			// "<pack>.dl" came back as an empty folder and showed as a second copy of the pack.
			auto endsWith = [&lowerName](const char *suffix) {
				const std::size_t n = std::strlen(suffix);
				return lowerName.size() > n && lowerName.compare(lowerName.size() - n, n, suffix) == 0;
			};
			if (endsWith(".dl") || endsWith(".tmp") || (isFolder && (isPak || isZip)))
				continue;
			const std::string key = (isFolder ? "folder:" : isPak ? "pak:" : "zip:") + name;
			auto it = soundPool.find(key);
			if (it == soundPool.end())
			{
				TexturePackBase *pack = nullptr;
				if (isPak)
				{
					TexturePackPak *pakPack = new TexturePackPak(entry->toString());
					if (!pakPack->isValid())
					{
						delete pakPack;
						continue;
					}
					pack = pakPack;
				}
				else if (isZip)
				{
					TexturePackZip *zipPack = new TexturePackZip(entry->toString());
					if (!zipPack->isValid())
					{
						delete zipPack;
						continue;
					}
					pack = zipPack;
				}
				else
				{
					pack = new TexturePackFolder(entry.release());
				}
				pack->texturePackFolder = key;
				pack->getTexturePackFolder(mc);
				it = soundPool.emplace(key, pack).first;
			}
			if (it->second->texturePackFileName == currentTexturePack && it->second->isUsable())
				selectedTexturePack = it->second;
			arraylist.push_back(it->second);
		}
	}
#endif

	if (selectedTexturePack == nullptr)
	{
		selectedTexturePack = defaultTexturePack;
	}

	for (auto *tp : availableTexturePacks)
	{
		bool found = false;
		for (auto *tp2 : arraylist)
		{
			if (tp == tp2) { found = true; break; }
		}
		if (!found)
		{
			soundPool.erase(tp->texturePackFolder);
			delete tp;
		}
	}

	availableTexturePacks = arraylist;
}

const std::vector<TexturePackBase*> &TexturePackList::getAvailableTexturePacks() const
{
	return availableTexturePacks;
}

TexturePackBase *TexturePackList::getSelectedTexturePack() const
{
	return selectedTexturePack;
}
