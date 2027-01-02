#pragma once
// SDCafiine mods: the catalogue, region detection and install/remove
#include "../libs/get/src/Utils.hpp"
#include "../libs/get/src/ZipUtil.hpp"
#include "rapidjson/document.h"
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <string>
#include <vector>
#ifdef __WIIU__
#include <coreinit/mcp.h>
#define MOD_SD "fs:/vol/external01/"
#else
#define MOD_SD "./sdroot/"
#endif

#define GB_API "https://gamebanana.com/apiv11/Mod/"

namespace Mods
{
struct Mod { std::string id, title, author, game, icon; };

inline const char* const REGIONS[] = { "USA", "EUR", "JPN" };
struct Game { std::string key; int banana; std::string name, icon; unsigned long long ids[3]; };
// used until the full list has been downloaded
inline std::vector<Game> GAMES = {
	{ "6391", 6391, "New Super Mario Bros. U", "", { 0x0005000010101D00ULL, 0x0005000010101E00ULL, 0x0005000010101C00ULL } },
	{ "5709", 5709, "Mario Kart 8", "", { 0x000500001010EC00ULL, 0x000500001010ED00ULL, 0x000500001010EB00ULL } },
	{ "6170", 6170, "Splatoon", "", { 0x0005000010176900ULL, 0x0005000010176A00ULL, 0x0005000010162B00ULL } },
	{ "5872", 5872, "Super Mario 3D World", "", { 0x0005000010145C00ULL, 0x0005000010145D00ULL, 0x0005000010106100ULL } },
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
		if (!game.ids[i]) continue;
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

inline std::string text(const rapidjson::Value& item, const char* key)
{
	return item.IsObject() && item.HasMember(key) && item[key].IsString() ? std::string(item[key].GetString()) : std::string();
}

inline bool getJson(const std::string& url, rapidjson::Document& doc)
{
	std::string data;
	if (!downloadFileToMemory(url, &data)) return false;
	doc.Parse(data.c_str());
	return !doc.HasParseError() && doc.IsObject();
}

inline void loadGames()
{
	static bool loaded = false;
	std::string data;
	if (loaded || !downloadFileToMemory("https://blueshellmods.github.io/bluestore-apps/modgames.json", &data)) return;
	rapidjson::Document doc;
	doc.Parse(data.c_str());
	if (doc.HasParseError() || !doc.IsArray() || doc.Empty()) return;
	std::vector<Game> list;
	for (auto& item : doc.GetArray())
	{
		if (!item.IsObject() || !item.HasMember("banana") || !item["banana"].IsInt()) continue;
		int banana = item["banana"].GetInt();
		Game game = { std::to_string(banana), banana, text(item, "name"), text(item, item.HasMember("banner") && !text(item, "banner").empty() ? "banner" : "icon"), { 0, 0, 0 } };
		if (item.HasMember("ids") && item["ids"].IsArray())
			for (int i = 0; i < 3 && i < (int)item["ids"].Size(); i++)
				if (item["ids"][i].IsString()) game.ids[i] = strtoull(item["ids"][i].GetString(), nullptr, 16);
		list.push_back(game);
	}
	GAMES = list;
	loaded = true;
}

// adds one page of a game's mods; content-rated and hidden ones are skipped
inline bool load(const Game& game, int page, std::vector<Mod>& mods, bool& more)
{
	rapidjson::Document doc;
	if (!getJson(std::string(GB_API "Index?_nPerpage=15&_aFilters%5BGeneric_Game%5D=") + std::to_string(game.banana) + "&_nPage=" + std::to_string(page), doc)
		|| !doc.HasMember("_aRecords") || !doc["_aRecords"].IsArray()) return false;
	for (auto& item : doc["_aRecords"].GetArray())
	{
		if (!item.IsObject() || !item.HasMember("_idRow") || !item["_idRow"].IsInt()) continue;
		if (item.HasMember("_bHasContentRatings") && item["_bHasContentRatings"].IsTrue()) continue;
		if (text(item, "_sInitialVisibility") == "hide") continue;
		Mod mod = { "mod" + std::to_string(item["_idRow"].GetInt()), text(item, "_sName"), "", game.key, "" };
		if (item.HasMember("_aSubmitter")) mod.author = text(item["_aSubmitter"], "_sName");
		if (item.HasMember("_aPreviewMedia") && item["_aPreviewMedia"].IsObject() && item["_aPreviewMedia"].HasMember("_aImages"))
		{
			auto& images = item["_aPreviewMedia"]["_aImages"];
			if (images.IsArray() && images.Size() > 0)
				mod.icon = text(images[0], "_sBaseUrl") + "/" + text(images[0], images[0].HasMember("_sFile220") ? "_sFile220" : "_sFile");
		}
		mods.push_back(mod);
	}
	more = doc.HasMember("_aMetadata") && doc["_aMetadata"].IsObject() && doc["_aMetadata"].HasMember("_bIsComplete")
		&& doc["_aMetadata"]["_bIsComplete"].IsFalse();
	return true;
}

// the newest Wii U zip of a mod, or "" if it has none
inline std::string zipUrl(const Mod& mod)
{
	rapidjson::Document doc;
	if (!getJson(GB_API + mod.id.substr(3) + "/ProfilePage", doc) || !doc.HasMember("_aFiles") || !doc["_aFiles"].IsArray()) return "";
	std::string best;
	long long newest = -1;
	for (auto& file : doc["_aFiles"].GetArray())
	{
		std::string name = text(file, "_sFile");
		for (auto& c : name) c = tolower((unsigned char)c);
		if (name.size() < 4 || name.compare(name.size() - 4, 4, ".zip") != 0) continue;
		if (name.find("cemu") != std::string::npos && name.find("wiiu") == std::string::npos) continue;
		long long date = file.HasMember("_tsDateAdded") && file["_tsDateAdded"].IsInt64() ? file["_tsDateAdded"].GetInt64() : 0;
		if (date > newest) { newest = date; best = text(file, "_sDownloadUrl"); }
	}
	return best;
}

struct Installed { std::string title, path; };

inline std::vector<Installed> listInstalled()
{
	std::vector<Installed> found;
	std::error_code error;
	for (std::filesystem::directory_iterator title(MOD_SD "wiiu/sdcafiine", error), end; !error && title != end; title.increment(error))
	{
		std::error_code inner;
		for (std::filesystem::directory_iterator mod(title->path(), inner); !inner && mod != end; mod.increment(inner))
		{
			std::ifstream file(mod->path() / "bluestore.txt");
			std::string name;
			if (std::getline(file, name)) found.push_back({ name, mod->path().string() });
		}
	}
	return found;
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
	std::string url = game ? zipUrl(mod) : "";
	if (url.empty()) return "No Wii U .zip for this mod. Install it by hand from GameBanana.";
	std::string target = folder(*game, region, mod.id), partial = target + ".part", zip = target + ".zip";
	std::error_code error;
	std::filesystem::remove_all(partial, error);
	mkpath(target.substr(0, target.find_last_of('/')));
	bool ok = downloadFileToDisk(url, zip, false);
	if (ok)
	{
		UnZip archive(zip);
		ok = archive.IsValid();
		int files = 0;
		std::string root;
		bool found = false;
		for (auto& path : ok ? archive.PathDump() : std::vector<std::string>())
		{
			if (path.empty() || path.back() == '/' || path.find("..") != std::string::npos) continue;
			std::string slashed = "/" + path;
			size_t at = slashed.find("/content/");
			if (at == std::string::npos) at = slashed.find("/aoc/");
			if (at == std::string::npos) continue;
			std::string prefix = path.substr(0, at);
			// two different roots means the zip holds several versions
			if ((found && prefix != root) || archive.ExtractFile(path, partial + "/" + path.substr(at)) != 0)
			{
				ok = false;
				break;
			}
			root = prefix;
			found = true;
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
		return "Couldn't install: it may need installing by hand, or check SD card space.";
	}
	std::ofstream(target + "/bluestore.txt") << mod.title;
	return mod.title + " installed. Start the game and pick it in SDCafiine.";
}
}
