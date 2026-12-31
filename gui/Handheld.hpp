#pragma once
// a small handheld console that plays a silent looping video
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
class Handheld : public Element
{
public:
	std::string clip; // .mpg file (MPEG-1 video)
	std::string still; // shown when there is no video

	Handheld() { width = 660; height = 330; }

	void render(Element* parent) override
	{
		if (hidden) return;
		recalcPosition(parent);
		int cx = xAbs, cy = yAbs;

		// body and screen border
		fill(cx, cy, width, height, 0x3a3d46, 60);
		fill(cx + 3, cy + 3, width - 6, height - 6, 0x202228, 57);
		fill(cx + 90, cy + 24, 480, 282, 0x000000, 12);
		// sticks
		for (int sx : { 22, 590 })
		{
			fill(cx + sx, cy + 60, 48, 48, 0x4a4e59, 24);
			fill(cx + sx + 8, cy + 68, 32, 32, 0x2b2e36, 16);
		}
		// direction pad and four buttons
		fill(cx + 36, cy + 150, 20, 60, 0x4a4e59, 4);
		fill(cx + 16, cy + 170, 60, 20, 0x4a4e59, 4);
		const int dots[4][2] = { { 604, 146 }, { 604, 190 }, { 582, 168 }, { 626, 168 } };
		for (auto& d : dots)
			fill(cx + d[0], cy + d[1], 20, 20, 0x4a4e59, 10);

		SDL_Rect to = { cx + 98, cy + 34, 464, 261 };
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
