#pragma once

#include "mguiComponent.h"

#include "events.h"

#include <string>

namespace mgui
{
	class Interactable : public Component
	{
	private:
		bool _hovered;
		bool _clicked;
		bool _selected;
		std::string _chars;

		// Callbacks
		EventCallback _onEnter;
		EventCallback _onLeave;
		MouseEventCallback _onClick;
		MouseEventCallback _onRelease;
		MouseEventCallback _onSelected;
		MouseEventCallback _onUnselected;
		MouseEventCallback _onDrag;

		// Click region
		Vec2<int16_t> _interactableMaskLocalPosition;
		Vec2<uint16_t> _interactableMaskSize;
		bool _interactableMask;

		// Update events
		void UpdateHovered(MouseEvent* e);
		void UpdateClicked(MouseEvent* e);
		void UpdateSelected(MouseEvent* e);

	public:
		// Hovered controls
		void SetHovered(bool value);
		bool IsHovered();

		// Click controls
		void SetClicked(bool value);
		bool IsClicked();

		// Selected controls
		void SetSelected(bool value);
		bool IsSelected();

	protected:
		Interactable(std::string name, uint16_t width, uint16_t height);

		// Check is position is within component boundary
		bool IsWithin(Vec2<uint16_t> pos);

		// Set Interactable Region in local coordinates
		void SetInteractableRegion(int16_t x, int16_t y, uint16_t width, uint16_t height);
		void DisableInteractableRegion();

	public:
		// Callback helper functions
		static void TriggerCallback(EventCallback* callback, Event* e);
		static void TriggerCallback(MouseEventCallback* callback, MouseEvent* e);
		static void TriggerCallback(KeyboardEventCallback* callback, KeyboardEvent* e);

		// Register callback functions
		static void RegisterCallback(EventCallback function, EventCallback* callback);
		static void RegisterCallback(MouseEventCallback function, MouseEventCallback* callback);
		static void RegisterCallback(KeyboardEventCallback function, KeyboardEventCallback* callback);

		// Register callback functions
		void RegisterCallback_OnEnter(EventCallback function);
		void RegisterCallback_OnLeave(EventCallback function);
		void RegisterCallback_OnClick(MouseEventCallback function);
		void RegisterCallback_OnRelease(MouseEventCallback function);
		void RegisterCallback_OnSelected(MouseEventCallback function);
		void RegisterCallback_OnUnselected(MouseEventCallback function);
		void RegisterCallback_OnDrag(MouseEventCallback function);

		// Update functions
		void SendEvent(KeyboardEvent* e) override;
		void SendEvent(MouseEvent* e) override;
	};
}