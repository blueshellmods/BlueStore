#pragma once
// BlueStore look: shared colours, the dot backdrop and small building blocks
#include "../libs/chesto/src/Element.hpp"
#include "../libs/chesto/src/RootDisplay.hpp"
#include "../libs/chesto/src/TextElement.hpp"
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#if defined(__WIIU__)
#include <SDL2/SDL.h>
#endif

#define STACKED_PATH "./.stacked_home"

namespace Ui
{
using namespace Chesto;

inline CST_Color white = { 0xff, 0xff, 0xff, 0xff };
inline CST_Color muted = { 0x8d, 0x93, 0xa3, 0xff };
inline CST_Color soft = { 0x7b, 0xa6, 0xf0, 0xff };
inline CST_Color ink = { 0x12, 0x14, 0x1a, 0xff };

enum : int { BG = 0x101115, HEADER = 0x17181d, CARD = 0x1c1d22, CHIP = 0x2a2d37, BLUE = 0x2563eb, NAVY = 0x0c295c, WHITE = 0xffffff };

inline void fill(int x, int y, int w, int h, int c, int radius = 1, int alpha = 0xff)
{
	CST_roundedBoxRGBA(RootDisplay::renderer, x, y, x + w, y + h, radius, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff, alpha);
}

inline void drawBackdrop()
{
	auto renderer = RootDisplay::renderer;
	SDL_Rect all = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
	SDL_SetRenderDrawColor(renderer, 0x10, 0x11, 0x15, 0xff);
	SDL_RenderFillRect(renderer, &all);

	static std::vector<SDL_Rect> dots;
	if (dots.empty())
		for (int y = 8; y < 1080; y += 16)
			for (int x = 8; x < 1920; x += 16)
				dots.push_back({ x, y, 2, 2 });
	SDL_SetRenderDrawColor(renderer, 0x2a, 0x30, 0x45, 0xff);
	SDL_RenderFillRects(renderer, dots.data(), (int)dots.size());
}

inline Element* box(Element* parent, int x, int y, int w, int h, int color, int radius)
{
	auto e = parent->createNode<Element>();
	e->position(x, y);
	e->width = w;
	e->height = h;
	e->hasBackground = true;
	e->backgroundColor = fromRGB((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);
	e->backgroundOpacity = 0xff;
	e->cornerRadius = radius;
	return e;
}

inline TextElement* label(Element* parent, const std::string& text, int size, CST_Color* color, int x, int y, int wrap = 0)
{
	auto t = parent->createNode<TextElement>(text.c_str(), size, color, NORMAL, wrap);
	t->position(x, y);
	return t;
}

// cuts long names so they stay inside their card
inline void fit(TextElement* element, std::string text, int maxWidth)
{
	while (element->width > maxWidth && !text.empty())
	{
		while (!text.empty() && (text.back() & 0xC0) == 0x80)
			text.pop_back();
		if (!text.empty()) text.pop_back();
		element->setText(text + "...");
		element->update();
	}
}

// rounded button with centred text
inline Element* pill(Element* parent, const std::string& text, int x, int y, int w, int h, int color, std::function<void()> action, CST_Color* textColor = &white)
{
	auto e = box(parent, x, y, w, h, color, h / 2);
	auto t = label(e, text, 17, textColor, 0, 0);
	t->position((w - t->width) / 2, (h - t->height) / 2);
	e->touchable = true;
	e->action = std::move(action);
	return e;
}

inline int stackedState = -1;

inline bool stackedHome()
{
	if (stackedState < 0) stackedState = std::filesystem::exists(STACKED_PATH) ? 1 : 0;
	return stackedState == 1;
}

inline void toggleStackedHome()
{
	// the file marks the setting as on
	stackedState = stackedHome() ? 0 : 1;
	if (stackedState)
		std::ofstream(STACKED_PATH).flush();
	else
		std::filesystem::remove(STACKED_PATH);
}
}
