#pragma once
// the Wii U GamePad, which plays a silent looping video
#include "Ui.hpp"
#include <SDL2/SDL_image.h>

// MPEG-1 video decoder (MIT licence), only included from AppList.cpp
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#define PL_MPEG_IMPLEMENTATION
#include "../libs/pl_mpeg/pl_mpeg.h"
#pragma GCC diagnostic pop

namespace Ui
{
// artwork that fades out at its edges, with the page's dots laid back over it
class Blend : public Element
{
public:
	Blend(const std::string& path, int w, int h) : path(path) { width = w; height = h; }

	void render(Element* parent) override
	{
		if (hidden) return;
		recalcPosition(parent);
		static std::map<std::string, SDL_Texture*> cache;
		auto& art = cache[path + std::to_string(width) + "x" + std::to_string(height)];
		if (!art) art = fade();
		SDL_Rect to = { xAbs, yAbs, width, height };
		if (art) SDL_RenderCopy(RootDisplay::renderer, art, nullptr, &to);
		// same 20px grid as drawBackdrop, so the dots line up while scrolling
		for (int y = std::max(0, yAbs / 20 * 20 + 9); y < std::min(SCREEN_HEIGHT, yAbs + height); y += 20)
			for (int x = xAbs / 20 * 20 + 9; x < xAbs + width; x += 20)
				fill(x, y, 2, 2, 0xa0b4bc, 1, 60);
	}

private:
	std::string path;

	SDL_Texture* fade()
	{
		SDL_Surface* file = IMG_Load(path.c_str());
		if (!file) return nullptr;
		SDL_Surface* from = SDL_ConvertSurfaceFormat(file, SDL_PIXELFORMAT_ARGB8888, 0);
		SDL_FreeSurface(file);
		if (!from) return nullptr;
		std::vector<Uint32> pixels(width * height);
		for (int y = 0; y < height; y++)
			for (int x = 0; x < width; x++)
			{
				auto row = (Uint32*)((Uint8*)from->pixels + (y * from->h / height) * from->pitch);
				float fx = std::min(1.0f, std::min(x, width - x) / (width * 0.25f));
				float fy = std::min(1.0f, std::min(y, height - y) / (height * 0.35f));
				Uint32 alpha = (Uint32)(150 * fx * fy);
				pixels[y * width + x] = (alpha << 24) | (row[x * from->w / width] & 0xffffff);
			}
		SDL_FreeSurface(from);
		return makeTexture(width, height, pixels);
	}
};

class Handheld : public Element
{
public:
	std::string clip; // .mpg file (MPEG-1 video)
	std::string still; // shown when there is no video

	Handheld() { width = 600; height = 318; }

	void render(Element* parent) override
	{
		if (hidden) return;
		recalcPosition(parent);
		int cx = xAbs, cy = yAbs;

		static SDL_Texture* pad = IMG_LoadTexture(RootDisplay::renderer, RAMFS "res/gamepad.png");
		SDL_Rect body = { cx, cy, width, height };
		if (pad) SDL_RenderCopy(RootDisplay::renderer, pad, nullptr, &body);

		SDL_Rect to = { cx + 137, cy + 69, 334, 186 };
		if (SDL_Texture* picture = videoFrame(clip))
			SDL_RenderCopy(RootDisplay::renderer, picture, nullptr, &to);
		else if (!still.empty())
		{
			static std::map<std::string, SDL_Texture*> cache;
			auto found = cache.find(still);
			if (found == cache.end())
				found = cache.emplace(still, IMG_LoadTexture(RootDisplay::renderer, still.c_str())).first;
			if (found->second) SDL_RenderCopy(RootDisplay::renderer, found->second, nullptr, &to);
		}
		Element::render(parent);
	}

private:
	struct Player
	{
		plm_t* video = nullptr;
		SDL_Texture* picture = nullptr;
		Uint32 last = 0;
		double due = 0; // seconds of video waiting to be decoded
	};

	// the newest picture of the video, or nothing if there is no file
	static SDL_Texture* videoFrame(const std::string& path)
	{
		static std::map<std::string, Player> players;
		bool fresh = !players.count(path);
		Player& p = players[path];
		if (fresh && (p.video = plm_create_with_filename(path.c_str())))
		{
			plm_set_audio_enabled(p.video, 0);
			plm_set_loop(p.video, 1);
		}
		if (!p.video || plm_get_framerate(p.video) <= 0) return nullptr;

		double step = 1.0 / plm_get_framerate(p.video);
		Uint32 now = SDL_GetTicks();
		p.due += p.last ? std::min<Uint32>(now - p.last, 100) / 1000.0 : step;
		p.last = now;

		plm_frame_t* frame = nullptr;
		// at most two per redraw, so a slow moment never snowballs
		for (int i = 0; i < 2 && p.due >= step; i++, p.due -= step)
			if (auto next = plm_decode_video(p.video)) frame = next;
		p.due = std::min(p.due, step);

		if (frame)
		{
			if (!p.picture)
				p.picture = SDL_CreateTexture(RootDisplay::renderer, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, frame->width, frame->height);
			if (p.picture)
				SDL_UpdateYUVTexture(p.picture, nullptr, frame->y.data, frame->y.width, frame->cb.data, frame->cb.width, frame->cr.data, frame->cr.width);
		}
		return p.picture;
	}
};
}
