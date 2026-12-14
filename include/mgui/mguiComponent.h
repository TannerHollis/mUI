#pragma once

#include "common.h"
#include "events.h"

#include <string>

namespace mgui
{
	class Layout;
	class DesignStyle;

	class Component
	{
	private:
		// Parameters
		uint32_t _id;
		std::string _name;
		uint16_t _width;
		uint16_t _height;

		// Global position control
		Component* _parent;
		Vec2<int16_t> _localPosition;
		Vec2<uint16_t> _globalPosition;
		bool _needsPositionRecalculated;
		bool _needsRepositioning;

		// Component margins/padding
		Vec2<int16_t> _padding; // Spacing of adjacent components
		Vec2<int16_t> _margin; // Spacing of internal layout

		// Layout
		Layout* _layout;

		// Control statuses
		bool _visible;
		bool _enabled;

		// Time struct
		float _lastTimeStamp;

		// ID incrementer
		static uint32_t _idCounter;
		static uint32_t GetNextID();

		// Design style
		DesignStyle* _designStyle;

		// Image
		ImgRGBA* _img;

		// Data
		void* _userData;

	protected:
		Component(std::string name, uint16_t width, uint16_t height);
		uint32_t GetID() const;

	public:
		// Parent component
		void SetParent(Component* parent);
		Component* GetParent();

		// Size
		virtual void SetSize(uint16_t width, uint16_t height);
		void GetSize(Vec2<uint16_t>* size);

		// Set local position
		void SetLocalPosition(int16_t x, int16_t y);
		void GetLocalPosition(Vec2<uint16_t>* pos);

		// Anchor position top-left
		void GetGlobalPosition(Vec2<uint16_t>* pos);

		// Set component global position to be recalculated
		virtual void FlagRecalculatePosition();

		// Set component position to be recalculated
		virtual void FlagNeedsRepositioning();
		bool NeedsRepositioning();

		// Padding within layout
		void GetPadding(Vec2<uint16_t>* padding);
		void SetPadding(int16_t x, int16_t y);

		// Margin against layout
		void SetMargin(int16_t x, int16_t y);
		void GetMargin(Vec2<uint16_t>* margin);

		// Layout
		void SetLayout(Layout* layout);
		Layout* GetLayout();

		// Center
		void GetCenter(Vec2<uint16_t>* center);

		// Controls
		virtual void SetVisible(bool visible);
		bool IsVisible();

		// Enabled
		virtual void SetEnabled(bool enabled);
		bool IsEnabled();

		// Set User data
		virtual void SetUserData(void* data);
		void* GetUserData();

		// Set design style
		virtual void SetDesignStyle(DesignStyle* style);
		DesignStyle* GetDesignStyle();

		// Get last time stamp
		float GetLastTimeStamp();

		// Get component name
		std::string GetName();

		// Get component path
		std::string GetComponentPath();

		// Hit test against global bounds
		bool ContainsPoint(Vec2<uint16_t> pos);

		// Event dispatch (layouts recurse; interactables handle hits)
		virtual void SendEvent(MouseEvent* e);
		virtual void SendEvent(KeyboardEvent* e);

		virtual void Render(ImgRGB* layer, float timeStamp);
	};
}