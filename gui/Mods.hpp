#pragma once
// SDCafiine mods: the catalogue, region detection and install/remove
#include "../libs/get/src/Utils.hpp"
#include "../libs/get/src/ZipUtil.hpp"
#include "rapidjson/document.h"
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#ifdef __WIIU__
#include <coreinit/mcp.h>
#define MOD_SD "fs:/vol/external01/"
#else
#define MOD_SD "./sdroot/"
#endif

#define MOD_CATALOGUE "https://blueshellmods.github.io/bluestore-apps/"

namespace Mods
{
struct Mod { std::string id, title, author, game, gameName, zip, icon; };

inline const char* const REGIONS[] = { "USA", "EUR", "JPN" };
struct Game { const char* key; const char* name; unsigned long long ids[3]; };
static const Game GAMES[] = {
	{ "nsmbu", "New Super Mario Bros. U", { 0x0005000010101D00ULL, 0x0005000010101E00ULL, 0x0005000010101C00ULL } },
	{ "mk8", "Mario Kart 8", { 0x000500001010EC00ULL, 0x000500001010ED00ULL, 0x000500001010EB00ULL } },
	{ "splatoon", "Splatoon", { 0x0005000010176900ULL, 0x0005000010176A00ULL, 0x0005000010162B00ULL } },
	{ "sm3dw", "Super Mario 3D World", { 0x0005000010145C00ULL, 0x0005000010145D00ULL, 0x0005000010106100ULL } },
};

inline const Game* findGame(const std::string& key)
{
	for (auto& game : GAMES)
		if (key == game.key) return &game;
	return nullptr;
}

// index into REGIONS of the installed copy of the game, or -1 if none is found
inline int detectRegion(const Game& game)
{
#ifdef __WIIU__
	int handle = MCP_Open();
	if (handle < 0) return -1;
	int found = -1;
	for (int i = 0; i < 3 && found < 0; i++)
	{
		alignas(0x40) MCPTitleListType info;
		if (MCP_GetTitleInfo(handle, game.ids[i], &info) == 0) found = i;
	}
	MCP_Close(handle);
	return found;
#else
	(void)game;
	return 0;
#endif
}

inline std::string folder(const Game& game, int region, const std::string& id)
{
	char title[17];
	snprintf(title, sizeof(title), "%016llX", game.ids[region]);
	return std::string(MOD_SD "wiiu/sdcafiine/") + title + "/" + id;
}

inline bool installed(const Mod& mod)
{
	const Game* game = findGame(mod.game);
	std::error_code error;
	for (int i = 0; game && i < 3; i++)
		if (std::filesystem::exists(folder(*game, i, mod.id), error)) return true;
	return false;
}

inline bool load(std::vector<Mod>& mods)
{
	std::string data;
	if (!downloadFileToMemory(MOD_CATALOGUE "modcat.json", &data)) return false;
	rapidjson::Document doc;
	doc.Parse(data.c_str());
	if (doc.HasParseError() || !doc.IsArray()) return false;
	mods.clear();
	for (auto& item : doc.GetArray())
	{
		if (!item.IsObject()) continue;
		auto text = [&item](const char* key) {
			return item.HasMember(key) && item[key].IsString() ? std::string(item[key].GetString()) : std::string();
		};
		Mod mod = { text("id"), text("title"), text("author"), text("game"), "", text("zip"), text("icon") };
		const Game* game = findGame(mod.game);
		if (!game || mod.id.empty() || mod.id.find_first_of("/\\.") != std::string::npos) continue;
		mod.gameName = game->name;
		mods.push_back(mod);
	}
	return true;
}

inline std::string remove(const Mod& mod)
{
	const Game* game = findGame(mod.game);
	std::error_code error;
	for (int i = 0; game && i < 3; i++)
		std::filesystem::remove_all(folder(*game, i, mod.id), error);
	return mod.title + " removed.";
}

// downloads, unpacks beside the final folder, then renames, so a failure leaves nothing half installed
inline std::string install(const Mod& mod, int region)
{
	const Game* game = findGame(mod.game);
	if (!game || mod.zip.empty()) return "This mod can't be installed.";
	std::string target = folder(*game, region, mod.id), partial = target + ".part", zip = target + ".zip";
	std::error_code error;
	std::filesystem::remove_all(partial, error);
	mkpath(target.substr(0, target.find_last_of('/')));
	bool ok = downloadFileToDisk(MOD_CATALOGUE + mod.zip, zip, false);
	if (ok)
	{
		UnZip archive(zip);
		ok = archive.IsValid();
		int files = 0;
		for (auto& path : ok ? archive.PathDump() : std::vector<std::string>())
		{
			if (path.empty() || path.back() == '/') continue;
			if (path.find("..") != std::string::npos || archive.ExtractFile(path, partial + "/" + path) != 0)
			{
				ok = false;
				break;
			}
			files++;
		}
		ok = ok && files > 0;
	}
	std::filesystem::remove(zip, error);
	if (ok)
	{
		std::filesystem::remove_all(target, error);
		std::filesystem::rename(partial, target, error);
		ok = !error;
	}
	if (!ok)
	{
		std::filesystem::remove_all(partial, error);
		return "Install failed. Check your connection and SD card space.";
	}
	return mod.title + " installed. Turn on SDCafiine, then start the game.";
}
}
