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
#include <map>
#include <tuple>
#include <string>
#include <vector>

#include <SDL2/SDL.h>
#if defined(MUSIC)
#include <SDL2/SDL_mixer.h>
#endif

#define STACKED_PATH "./.stacked_home"
#define SFX_OFF_PATH "./.sfx_off"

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

inline CST_Color rgbOf(int c, int alpha = 0xff)
{
	return { (Uint8)(c >> 16), (Uint8)(c >> 8), (Uint8)c, (Uint8)alpha };
}

// alpha below 255 lays the background over the page, which is how pages fade in
inline void drawBackdrop(int alpha = 0xff, int top = 0)
{
	auto renderer = RootDisplay::renderer;
	static SDL_Texture* gradient = nullptr;
	if (!gradient)
	{
		// very dark grey at the top left fading into dark blue
		Uint32 pixels[36][64];
		for (int y = 0; y < 36; y++)
			for (int x = 0; x < 64; x++)
			{
				int mix = (x * 4 + y * 7) / 2;
				pixels[y][x] = 0xff000000u | ((0x15 - 0x0a * mix / 256) << 16) | ((0x16 - 0x04 * mix / 256) << 8) | (0x1a + 0x20 * mix / 256);
			}
		gradient = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 64, 36);
		SDL_UpdateTexture(gradient, nullptr, pixels, sizeof(pixels[0]));
		SDL_SetTextureBlendMode(gradient, SDL_BLENDMODE_BLEND);
	}
	SDL_SetTextureAlphaMod(gradient, alpha);
	SDL_Rect all = { 0, top, SCREEN_WIDTH, SCREEN_HEIGHT - top };
	SDL_RenderCopy(renderer, gradient, nullptr, &all);

	static std::vector<SDL_Rect> dots;
	if (dots.empty())
		for (int y = 8; y < 1080; y += 20)
			for (int x = 8; x < 1920; x += 20)
				dots.push_back({ x, y, 3, 3 });
	std::vector<SDL_Rect> shown;
	for (auto& d : dots)
		if (d.y >= top && d.y < SCREEN_HEIGHT && d.x < SCREEN_WIDTH) shown.push_back(d);
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(renderer, 0x3a, 0x48, 0x70, alpha);
	SDL_RenderFillRects(renderer, shown.data(), (int)shown.size());
}

// distance from a point to the edge of a rounded rectangle, negative inside
inline float edgeDistance(float px, float py, float w, float h, float r)
{
	float qx = std::abs(px - w / 2) - (w / 2 - r), qy = std::abs(py - h / 2) - (h / 2 - r);
	float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
	return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

inline SDL_Texture* makeTexture(int w, int h, const std::vector<Uint32>& pixels)
{
	auto texture = SDL_CreateTexture(RootDisplay::renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
	SDL_UpdateTexture(texture, nullptr, pixels.data(), w * 4);
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
	return texture;
}

// glossy pill: gradient, light top edge and, for main actions, a coloured glow. Drawn once per size.
inline void glossy(int x, int y, int w, int h, int radius, bool primary)
{
	const int pad = 16;
	static std::map<std::tuple<int, int, int, bool>, SDL_Texture*> cache;
	auto& texture = cache[{ w, h, radius, primary }];
	if (!texture)
	{
		int tw = w + pad * 2, th = h + pad * 2;
		float r = std::min(radius, std::min(w, h) / 2);
		std::vector<Uint32> pixels(tw * th);
		for (int py = 0; py < th; py++)
			for (int px = 0; px < tw; px++)
			{
				float fx = px - pad + 0.5f, fy = py - pad + 0.5f;
				float d = edgeDistance(fx, fy, w, h, r);
				float cover = std::max(0.0f, std::min(1.0f, 0.5f - d));
				float mix = std::max(0.0f, std::min(1.0f, fx / w));
				float red = primary ? 0x2f - 0x0c * mix : 0x2e - 8 * mix;
				float green = primary ? 0x86 - 0x37 * mix : 0x32 - 9 * mix;
				float blue = primary ? 0xff - 0x1f * mix : 0x40 - 11 * mix;
				// light catching the rim, strongest along the top
				float rim = cover * std::max(0.0f, 1 - std::abs(d + 1)) * (fy < h / 2 ? 0.45f : 0.12f);
				red += (255 - red) * rim; green += (255 - green) * rim; blue += (255 - blue) * rim;
				float alpha = cover * 255;
				if (primary && cover < 1)
				{
					float away = std::max(0.0f, edgeDistance(fx, fy - 5, w, h, r));
					float light = 90 * std::max(0.0f, 1 - away / 11) * (1 - cover);
					alpha = std::min(255.0f, alpha + light);
				}
				pixels[py * tw + px] = ((Uint32)alpha << 24) | ((Uint32)red << 16) | ((Uint32)green << 8) | (Uint32)blue;
			}
		texture = makeTexture(tw, th, pixels);
	}
	SDL_Rect to = { x - pad, y - pad, w + pad * 2, h + pad * 2 };
	SDL_RenderCopy(RootDisplay::renderer, texture, nullptr, &to);
}

// selection: white ring, a gap and a blue glow. One small picture stretched to any size.
inline void ring(int x, int y, int w, int h, int radius)
{
	const int pad = 20;
	radius = std::max(0, std::min(radius, std::min(w, h) / 2));
	int c = radius + pad, size = c * 2 + 1;
	static std::map<int, SDL_Texture*> cache;
	auto& texture = cache[radius];
	if (!texture)
	{
		int inner = radius * 2 + 1;
		std::vector<Uint32> pixels(size * size);
		for (int py = 0; py < size; py++)
			for (int px = 0; px < size; px++)
			{
				float d = edgeDistance(px - pad + 0.5f, py - pad + 0.5f, inner, inner, radius);
				float white = std::max(0.0f, std::min(1.0f, 2.0f - std::abs(d - 4)));
				float light = d > 4 ? std::max(0.0f, 1 - (d - 4) / 15) : 0;
				float alpha = std::max(white * 255, light * light * 190);
				int red = 0x4f + (int)((255 - 0x4f) * white), green = 0x9b + (int)((255 - 0x9b) * white);
				pixels[py * size + px] = ((Uint32)alpha << 24) | (red << 16) | (green << 8) | 0xff;
			}
		texture = makeTexture(size, size, pixels);
	}
	int sx[] = { 0, c, c + 1 }, sw[] = { c, 1, c };
	int dx[] = { x - pad, x + radius, x + w - radius }, dw[] = { c, w - radius * 2, c };
	int dy[] = { y - pad, y + radius, y + h - radius }, dh[] = { c, h - radius * 2, c };
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
		{
			SDL_Rect from = { sx[i], sx[j], sw[i], sw[j] }, to = { dx[i], dy[j], dw[i], dh[j] };
			if (to.w > 0 && to.h > 0) SDL_RenderCopy(RootDisplay::renderer, texture, &from, &to);
		}
}

// the item the controller cursor is on
inline Element* focused = nullptr;

// eases a value towards where it should be, the same speed at any frame rate
inline void ease(float& value, float target, float dt)
{
	value += (target - value) * (1 - std::exp(-dt / 70.0f));
	if (std::abs(target - value) < 0.4f) value = target;
}

inline float frameTime(Uint32& last)
{
	Uint32 now = SDL_GetTicks();
	float dt = std::min<Uint32>(now - last, 50);
	last = now;
	return dt;
}

// sound effects live in resin/res/sfx_*.wav
inline void sfx(const std::string& name)
{
#if defined(MUSIC)
	if (std::filesystem::exists(SFX_OFF_PATH)) return;
	static std::map<std::string, Mix_Chunk*> cache;
	auto found = cache.find(name);
	if (found == cache.end())
		found = cache.emplace(name, Mix_LoadWAV((std::string(RAMFS "res/sfx_") + name + ".wav").c_str())).first;
	if (found->second) Mix_PlayChannel(-1, found->second, 0);
#else
	(void)name;
#endif
}

// something tappable that grows when selected
class Tap : public Element
{
public:
	bool pill = false;
	bool primary = false;
	float zoom = 0;
	Uint32 last = 0;

	void render(Element* parent) override
	{
		if (hidden) return;
		ease(zoom, (focused == this || elasticCounter > NO_HIGHLIGHT) ? 5.0f : 0.0f, frameTime(last));
		int g = (int)zoom;
		x -= g; y -= g; width += g * 2; height += g * 2; cornerRadius += g;
		for (auto& child : elements) { child->x += g; child->y += g; }

		recalcPosition(parent);
		if (pill) glossy(xAbs, yAbs, width, height, cornerRadius, primary);
		int counter = elasticCounter;
		elasticCounter = NO_HIGHLIGHT;
		Element::render(parent);
		elasticCounter = counter;

		for (auto& child : elements) { child->x -= g; child->y -= g; }
		x += g; y += g; width -= g * 2; height -= g * 2; cornerRadius -= g;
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
	e->action = [action = std::move(action)]() {
		sfx("select");
		action();
	};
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
