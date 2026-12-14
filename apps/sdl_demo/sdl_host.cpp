#include "sdl_host.h"

#include <iostream>

namespace mgui::sdl_host
{
	namespace
	{
		SDL_Surface* CreateFrameSurface(mgui::ImgRGB* img)
		{
			return SDL_CreateRGBSurfaceFrom(
				static_cast<void*>(&img->data[0]),
				img->size.x,
				img->size.y,
				24,
				img->size.x * 3,
				0x0000FF,
				0x00FF00,
				0xFF0000,
				0);
		}

		void ConvertMouse(SDL_Event& e, mgui::Event& base, mgui::MouseEvent& mouse)
		{
			mouse.buttons.clicks = 0;
			switch (e.type)
			{
			case SDL_MOUSEBUTTONUP:
			case SDL_MOUSEBUTTONDOWN:
				base.timeStamp = static_cast<float>(e.button.timestamp) / 1000.0f;
				mouse.pos.x = static_cast<uint16_t>(e.button.x);
				mouse.pos.y = static_cast<uint16_t>(e.button.y);
				if (e.button.button == SDL_BUTTON_LEFT)
				{
					mouse.buttons.left = (e.type == SDL_MOUSEBUTTONDOWN);
					mouse.buttons.clicks = e.button.clicks;
				}
				else if (e.button.button == SDL_BUTTON_RIGHT)
					mouse.buttons.right = (e.type == SDL_MOUSEBUTTONDOWN);
				else if (e.button.button == SDL_BUTTON_MIDDLE)
					mouse.buttons.middle = (e.type == SDL_MOUSEBUTTONDOWN);
				break;
			case SDL_MOUSEMOTION:
				base.timeStamp = static_cast<float>(e.motion.timestamp) / 1000.0f;
				mouse.pos.x = static_cast<uint16_t>(e.motion.x);
				mouse.pos.y = static_cast<uint16_t>(e.motion.y);
				mouse.motion.end = mouse.pos;
				mouse.motion.start.x = static_cast<uint16_t>(mouse.pos.x - e.motion.xrel);
				mouse.motion.start.y = static_cast<uint16_t>(mouse.pos.y - e.motion.yrel);
				break;
			default:
				break;
			}
		}
	}

	bool Init(Context& ctx, const char* title, int width, int height)
	{
		if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) < 0)
		{
			std::cerr << "SDL_Init failed: " << SDL_GetError() << std::endl;
			return false;
		}

		ctx.width = width;
		ctx.height = height;
		ctx.window = SDL_CreateWindow(
			title,
			SDL_WINDOWPOS_UNDEFINED,
			SDL_WINDOWPOS_UNDEFINED,
			width,
			height,
			SDL_WINDOW_SHOWN);
		if (ctx.window == nullptr)
		{
			std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << std::endl;
			SDL_Quit();
			return false;
		}

		ctx.screen = SDL_GetWindowSurface(ctx.window);
		SDL_StartTextInput();
		return true;
	}

	void Shutdown(Context& ctx)
	{
		SDL_StopTextInput();
		if (ctx.frame != nullptr)
		{
			SDL_FreeSurface(ctx.frame);
			ctx.frame = nullptr;
		}
		if (ctx.window != nullptr)
		{
			SDL_DestroyWindow(ctx.window);
			ctx.window = nullptr;
		}
		SDL_Quit();
	}

	bool PumpEvents(
		Context& ctx,
		mgui::Components::Window& ui,
		mgui::Event& baseEvent,
		mgui::MouseEvent& mouse,
		mgui::KeyboardEvent& keyboard)
	{
		SDL_Event e;
		while (SDL_PollEvent(&e) != 0)
		{
			if (e.type == SDL_QUIT)
				return false;

			if (e.type == SDL_MOUSEMOTION
				|| e.type == SDL_MOUSEBUTTONDOWN
				|| e.type == SDL_MOUSEBUTTONUP)
			{
				ConvertMouse(e, baseEvent, mouse);
				baseEvent.timeStamp = TimeSeconds();
				ui.SendEvent(&mouse);
			}
			else if (e.type == SDL_TEXTINPUT)
			{
				keyboard.e = &baseEvent;
				keyboard.type = mgui::KEY_PRESS;
				keyboard.key = e.text.text[0];
				keyboard.keyCode = 0;
				baseEvent.timeStamp = TimeSeconds();
				ui.SendEvent(&keyboard);
			}
			else if (e.type == SDL_KEYDOWN)
			{
				keyboard.e = &baseEvent;
				keyboard.type = mgui::KEY_PRESS;
				keyboard.key = 0;
				keyboard.keyCode = static_cast<int>(e.key.keysym.sym);
				if (e.key.keysym.sym == SDLK_BACKSPACE)
					keyboard.keyCode = 8;
				baseEvent.timeStamp = TimeSeconds();
				ui.SendEvent(&keyboard);
			}
		}
		return true;
	}

	void Present(Context& ctx, mgui::ImgRGB* img)
	{
		if (img == nullptr)
			return;

		if (img != ctx.lastImg)
		{
			if (ctx.frame != nullptr)
				SDL_FreeSurface(ctx.frame);
			ctx.frame = CreateFrameSurface(img);
			ctx.lastImg = img;
		}

		ctx.screen = SDL_GetWindowSurface(ctx.window);
		if (ctx.frame != nullptr && ctx.screen != nullptr)
		{
			SDL_BlitSurface(ctx.frame, nullptr, ctx.screen, nullptr);
			SDL_UpdateWindowSurface(ctx.window);
		}
	}

	float TimeSeconds()
	{
		return static_cast<float>(SDL_GetTicks()) / 1000.0f;
	}
}
