#pragma once
// BlueStore look: shared colours, the dot backdrop and small building blocks
#include "../libs/chesto/src/Element.hpp"
#include "../libs/chesto/src/RootDisplay.hpp"
#include "../libs/chesto/src/TextElement.hpp"
#include <algorithm>
#include <cmath>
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

	// very dark grey at the top left fading into dark blue
	for (int y = 0; y < SCREEN_HEIGHT; y += 16)
		for (int x = 0; x < SCREEN_WIDTH; x += 16)
		{
			int mix = (x * 256 / SCREEN_WIDTH + y * 256 / SCREEN_HEIGHT) / 2;
			SDL_Rect tile = { x, y, 16, 16 };
			SDL_SetRenderDrawColor(renderer, 0x15 - 0x0a * mix / 256, 0x16 - 0x05 * mix / 256, 0x1a + 0x18 * mix / 256, 0xff);
			SDL_RenderFillRect(renderer, &tile);
		}

	static std::vector<SDL_Rect> dots;
	if (dots.empty())
		for (int y = 8; y < 1080; y += 18)
			for (int x = 8; x < 1920; x += 18)
				dots.push_back({ x, y, 2, 2 });
	SDL_SetRenderDrawColor(renderer, 0x2f, 0x39, 0x58, 0xff);
	SDL_RenderFillRects(renderer, dots.data(), (int)dots.size());
}

// how far a rounded shape's edge is pulled in, this far from its top or bottom
inline float inset(float radius, float fromEdge)
{
	if (fromEdge >= radius) return 0.0f;
	float d = radius - fromEdge;
	return radius - std::sqrt(std::max(radius * radius - d * d, 0.0f));
}

inline void blend(CST_Color c, int alpha)
{
	SDL_SetRenderDrawBlendMode(RootDisplay::renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(RootDisplay::renderer, c.r, c.g, c.b, (Uint8)alpha);
}

// one row of a rounded shape, with soft ends
inline void span(float from, float to, int row, CST_Color c, int alpha)
{
	auto renderer = RootDisplay::renderer;
	int first = (int)std::ceil(from), last = (int)std::floor(to);
	SDL_Rect line = { first, row, std::max(last - first, 0), 1 };
	blend(c, alpha);
	SDL_RenderFillRect(renderer, &line);
	blend(c, (int)(alpha * (first - from)));
	SDL_RenderDrawPoint(renderer, first - 1, row);
	blend(c, (int)(alpha * (to - last)));
	SDL_RenderDrawPoint(renderer, last, row);
}

// a rounded outline of the given thickness, or a filled shape when thick covers it
inline void outline(int x, int y, int w, int h, int radius, int thick, CST_Color c, int alpha)
{
	float outer = std::min(radius, std::min(w, h) / 2);
	float inner = std::max(outer - thick, 0.0f);
	for (int row = 0; row < h; row++)
	{
		float edge = std::min(row, h - 1 - row) + 0.5f;
		float out = inset(outer, edge);
		if (edge < thick || thick * 2 >= w)
			span(x + out, x + w - out, y + row, c, alpha);
		else
		{
			float in = thick + inset(inner, edge - thick);
			span(x + out, x + in, y + row, c, alpha);
			span(x + w - in, x + w - out, y + row, c, alpha);
		}
	}
}

// soft light spreading outwards from a rounded shape
inline void glow(int x, int y, int w, int h, int radius, int size, CST_Color c, int strength, int drop = 0)
{
	for (int i = 1; i <= size; i += 2)
		outline(x - i, y - i + drop, w + i * 2, h + i * 2, radius + i, 2, c, strength * (size - i + 1) / size);
}

// selection: white ring, a gap, and a blue glow around it
inline void ring(int x, int y, int w, int h, int radius)
{
	CST_Color white = { 0xff, 0xff, 0xff, 0xff }, blue = { 0x4f, 0x9b, 0xff, 0xff };
	glow(x - 5, y - 5, w + 10, h + 10, radius + 5, 14, blue, 150);
	outline(x - 5, y - 5, w + 10, h + 10, radius + 5, 3, white, 0xff);
}

// glossy pill: gradient, a light top edge and, for main actions, a coloured glow
inline void glossy(int x, int y, int w, int h, int radius, bool primary)
{
	CST_Color from = primary ? CST_Color{ 0x2f, 0x86, 0xff, 0xff } : CST_Color{ 0x2e, 0x32, 0x40, 0xff };
	CST_Color to = primary ? CST_Color{ 0x23, 0x4f, 0xe0, 0xff } : CST_Color{ 0x26, 0x29, 0x35, 0xff };
	CST_Color white = { 0xff, 0xff, 0xff, 0xff };
	if (primary) glow(x, y, w, h, radius, 12, from, 70, 5);

	float r = std::min(radius, std::min(w, h) / 2);
	for (int column = 0; column < w; column++)
	{
		float cut = inset(r, std::min(column, w - 1 - column) + 0.5f);
		int top = y + (int)std::ceil(cut), bottom = y + h - (int)std::ceil(cut);
		CST_Color c = { (Uint8)(from.r + (to.r - from.r) * column / w), (Uint8)(from.g + (to.g - from.g) * column / w), (Uint8)(from.b + (to.b - from.b) * column / w), 0xff };
		SDL_Rect line = { x + column, top, 1, std::max(bottom - top, 0) };
		blend(c, 0xff);
		SDL_RenderFillRect(RootDisplay::renderer, &line);
		int soft = (int)(255 * (std::ceil(cut) - cut));
		blend(c, soft);
		SDL_RenderDrawPoint(RootDisplay::renderer, x + column, top - 1);
		SDL_RenderDrawPoint(RootDisplay::renderer, x + column, bottom);
		blend(white, primary ? 90 : 40);
		SDL_RenderDrawPoint(RootDisplay::renderer, x + column, top);
	}
	outline(x, y, w, h, radius, 1, white, primary ? 30 : 35);
}

// something tappable, drawn with our outline in place of the toolkit's square glow
class Tap : public Element
{
public:
	bool pill = false;
	bool primary = false;

	void render(Element* parent) override
	{
		if (hidden) return;
		recalcPosition(parent);
		if (pill) glossy(xAbs, yAbs, width, height, cornerRadius, primary);
		int counter = elasticCounter;
		elasticCounter = NO_HIGHLIGHT;
		Element::render(parent);
		elasticCounter = counter;
		if (counter > NO_HIGHLIGHT)
			ring(xAbs, yAbs, width, height, cornerRadius);
	}
};

template <typename T = Element>
inline T* box(Element* parent, int x, int y, int w, int h, int color, int radius)
{
	auto e = parent->createNode<T>();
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
	auto e = box<Tap>(parent, x, y, w, h, color, h / 2);
	e->pill = true;
	e->primary = color == BLUE;
	e->hasBackground = false;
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
