#pragma once

#include "common.h"

#include <functional>

namespace mgui
{
	class Component;

	// Define event types
	typedef enum MouseEventType
	{
		MOUSE_MOTION = 0,
		MOUSE_CLICK = 1,
		MOUSE_RELEASE = 2,
		MOUSE_SCROLL = 3
	} MouseEventType;

	typedef enum KeyboardEventType
	{
		KEY_PRESS = 0,
		KEY_RELEASE = 1
	} KeyboardEventType;

	// Define events
	typedef struct Event
	{
		Component* component; // Component associated with callback
		float timeStamp; // last event timestamp
	} Event;

	// Define mouse event
	typedef struct MouseEvent
	{
		Event* e;
		Vec2<uint16_t> pos;
		struct {
			bool left;
			bool right;
			bool middle;
			int16_t scroll;
			uint8_t clicks;
		} buttons;
		struct {
			Vec2<uint16_t> start;
			Vec2<uint16_t> end;
		} motion;
		MouseEventType type;
	} MouseEvent;

	// Define keyboard event
	typedef struct KeyboardEvent
	{
		Event* e;
		char key;           // Printable character when available (0 otherwise)
		int keyCode;        // Host key code (e.g. SDL_Keycode); 8 = backspace

		struct {
			bool leftAlt;
			bool leftCtrl;
			bool leftShift;
			bool rightAlt;
			bool rightCtrl;
			bool rightShift;
		} modifiers;

		KeyboardEventType type;
	} KeyboardEvent;

	// Define event callbacks
	typedef std::function<void(Event* e)> EventCallback;
	typedef std::function<void(KeyboardEvent* e)> KeyboardEventCallback;
	typedef std::function<void(MouseEvent* e)> MouseEventCallback;
}