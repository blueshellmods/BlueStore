#pragma once

#include <algorithm>
#include <cctype>
#include <string>

// Apps you don't want shown in BlueStore.
// Add a title exactly as it appears in the store (capitals don't matter),
// with quotes around it and a comma after it, then upload this file.
static const char* HIDDEN_TITLES[] = {
	"Five Nights at Edwards",
	"(Legacy) WUP Installer GX2",
	"OpenSupaplex",
	"MegaZeux",
	"Space Game",
	"CloseHBL",
	"CBHC",
	"HAXCHI",
	"vLoadiine-nightly-d46e455",
	"SaveMii InjectMod",
	"WUP Installer Macnolo",
	"100 Boxes WiiU",
	"AM64DS Patcher",
	"AOC Patcher",
	"CHIP8 Emulator",
	"GamepadTester",
	"HBL DPAD",
	"IOS Reboot POC",
	"LiveSynthesisU",
	"Minesweeper WiiU",
	"PacMan_GX2",
	"UClick",
	"Useless Homebrew for Wii U",
	"WiiU Video Mode Changer",
	"Controller Test",
	"Flappy Bird GX2",
	"Flappy Bird 3D",
	"FTPiiU Everywhere CBHC",
	"FTPiiU Everywhere",
	"FuckYouStick",
};

// Whole categories to leave out: "game", "emu", "tool", "media", "advanced", "theme"
static const char* HIDDEN_CATEGORIES[] = {
	"theme",
};

inline bool isHiddenApp(const std::string& title, const std::string& category)
{
	auto lower = [](std::string s) {
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
		return s;
	};

	for (auto hidden : HIDDEN_CATEGORIES)
		if (category == hidden)
			return true;

	for (auto hidden : HIDDEN_TITLES)
		if (lower(title) == lower(hidden))
			return true;

	return false;
}
