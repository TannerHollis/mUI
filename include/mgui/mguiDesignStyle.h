#pragma once

#include "common.h"

namespace mgui
{
// Default design colors
#define DEFAULT_BACKGROUND_COLOR		ColorRGB(240, 240, 240)
#define DEFAULT_MAIN_FOREGROUND_COLOR	ColorRGB(204, 204, 204)
#define DEFAULT_COMPONENT_COLOR			ColorRGB(180, 180, 180)
#define DEFAULT_COMPONENT_ACCENT_COLOR  ColorRGB(91, 155, 213)
#define DEFAULT_COMPONENT_SHAPE			ComponentShape::SQUARE
#define DEFAULT_ACCENT_COLOR_1			ColorRGB(91, 155, 213)
#define DEFAULT_TEXT_COLOR				ColorRGB(80, 80, 80)
#define DEFAULT_FILLET_RADIUS			3
#define DEFAULT_DARK_MODE				false
#define DISABLED_FACTOR 0.9f
#define NOT_HOVERED_FACTOR 1.1f
#define HOVERED_FACTOR 1.05f

	class DesignStyle
	{
	public:
		typedef enum ComponentShape
		{
			SQUARE = 0,
			ROUNDED = 1,
			CIRCULAR = 2
		} ComponentShape;

	private:
		// BG & FG Colors
		ColorRGB _bg;
		ColorRGBA _fg;

		// Component colors
		ColorRGBA _component;
		ColorRGBA _componentAccent;
		ComponentShape _componentShape;

		// Text colors
		ColorRGBA _defaultText;

		// Fillet radius for components
		uint16_t _filletRadius;

		// Darkmode
		bool _darkMode;

	public:
		DesignStyle(
			ColorRGB background,
			ColorRGBA foreground,
			ColorRGBA component,
			ColorRGBA componentAccent,
			ComponentShape componentShape,
			ColorRGBA defaultText,
			uint16_t filletRadius,
			bool darkMode) :
			_bg(background),
			_fg(foreground),
			_component(component),
			_componentAccent(componentAccent),
			_componentShape(componentShape),
			_defaultText(defaultText),
			_filletRadius(filletRadius),
			_darkMode(darkMode) { }

		// Default Design style
		DesignStyle() :
			_bg(DEFAULT_BACKGROUND_COLOR),
			_fg(DEFAULT_MAIN_FOREGROUND_COLOR),
			_component(DEFAULT_COMPONENT_COLOR),
			_componentAccent(DEFAULT_COMPONENT_ACCENT_COLOR),
			_componentShape(DEFAULT_COMPONENT_SHAPE),
			_defaultText(DEFAULT_TEXT_COLOR),
			_filletRadius(DEFAULT_FILLET_RADIUS),
			_darkMode(DEFAULT_DARK_MODE) {}

		// Get background color
		ColorRGB GetBGColor()
		{
			return _darkMode ? _bg.Invert() : _bg;
		}

		// Get foreground color
		ColorRGBA GetFGColor(bool enabled)
		{
			ColorRGBA color = enabled ? _fg : (_fg * DISABLED_FACTOR);
			return _darkMode ? color.Invert() : color;
		}

		// Get Component Color
		ColorRGBA GetComponentColor(bool enabled)
		{
			ColorRGBA color = enabled ? _component : (_component * DISABLED_FACTOR);
			return _darkMode ? color.Invert() : color;
		}

		// Get Component Accent Color
		ColorRGBA GetComponentAccentColor(bool enabled, bool hovered, bool selected)
		{
			ColorRGBA color = !enabled ? (_componentAccent * DISABLED_FACTOR) : // Disabled color
				selected ? _componentAccent : // Selected color
				hovered ? (_componentAccent * HOVERED_FACTOR) : (_componentAccent * NOT_HOVERED_FACTOR); // Hovered or not hovered
			return _darkMode ? color.Invert() : color;
		}

		// Get default text color
		ColorRGBA GetTextColor()
		{
			return _darkMode ? _defaultText.Invert() : _defaultText;
		}

		// Get component shape
		ComponentShape GetComponentShape() { return _componentShape; }

		// Get component shape radius
		uint16_t GetFilletRadius() { return _filletRadius; }

		bool GetDarkMode() { return _darkMode; }
		void SetDarkMode(bool mode) { _darkMode = mode; }
	};
}