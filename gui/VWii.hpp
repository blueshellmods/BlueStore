#pragma once
// Open Shop Channel apps for the vWii tab, kept apart from the Wii U lists
#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <string>

#include "../libs/get/src/Get.hpp"
#include "../libs/get/src/Utils.hpp"
#include "rapidjson/document.h"

#define OSC_URL "https://hbb1.oscwii.org"

struct VWiiStore
{
	std::unique_ptr<Get> get;
	std::set<std::string> allowed; // apps that say they work on vWii

	void load()
	{
		if (!get)
		{
			// its own folder, so names can't clash with Wii U apps
			my_mkdir("./.get-vwii/");
			if (FILE* f = fopen("./.get-vwii/repos.json", "w"))
			{
				fputs("{\"repos\":[{\"name\":\"Open Shop Channel\",\"url\":\"" OSC_URL "\",\"type\":\"osc\",\"enabled\":true}]}", f);
				fclose(f);
			}
			get = std::make_unique<Get>("./.get-vwii/", OSC_URL, false);
			get->update();
		}
		if (allowed.empty() && !read("/api/v4/contents"))
			read("/api/v3/contents");
	}

	// anything not clearly marked for vWii stays out, and so do NAND writers
	bool read(const std::string& path)
	{
		std::string data;
		if (!downloadFileToMemory(OSC_URL + path, &data)) return false;
		rapidjson::Document d;
		d.Parse(data.c_str());
		if (d.HasParseError() || !d.IsArray()) return false;
		for (auto& app : d.GetArray())
		{
			if (!app.IsObject() || !app.HasMember("slug") || !app["slug"].IsString()) continue;
			auto has = [&app](const char* key, const std::string& value) {
				if (!app.HasMember(key) || !app[key].IsArray()) return false;
				for (auto& v : app[key].GetArray())
					if (v.IsString() && value == v.GetString()) return true;
				return false;
			};
			if (has("supported_platforms", "vwii") && !has("flags", "writes_to_nand"))
				allowed.insert(app["slug"].GetString());
		}
		return !allowed.empty();
	}
};

inline VWiiStore& vwiiStore()
{
	static VWiiStore store;
	return store;
}
