#pragma once

#include <mgui/mgui.h>

#include <SDL.h>

namespace mgui::sdl_host
{
	struct Context
	{
		SDL_Window* window = nullptr;
		SDL_Surface* screen = nullptr;
		SDL_Surface* frame = nullptr;
		mgui::ImgRGB* lastImg = nullptr;
		int width = 0;
		int height = 0;
	};

	bool Init(Context& ctx, const char* title, int width, int height);
	void Shutdown(Context& ctx);

	// Convert SDL mouse/keyboard into mgui events. Returns false on SDL_QUIT.
	bool PumpEvents(
		Context& ctx,
		mgui::Components::Window& ui,
		mgui::Event& baseEvent,
		mgui::MouseEvent& mouse,
		mgui::KeyboardEvent& keyboard);

	void Present(Context& ctx, mgui::ImgRGB* img);

	float TimeSeconds();
}
