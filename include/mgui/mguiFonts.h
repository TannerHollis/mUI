#pragma once

#include "common.h"

#include <map>
#include <memory>
#include <string>

namespace mgui
{
	class Font;

	class Fonts
	{
	private:
		static std::map<std::string, Font*> _fontsByName;

		// Private instance of class for managing memory
		static Fonts _fonts;

		// Constructor/Destructor
		Fonts();
		~Fonts();

		// Remove all fonts
		static void RemoveAllFonts();

	public:
		static void AddFont(std::string fontName, std::string fontFile, uint16_t fontSize);
		static void GetFont(std::string fontName, Font** font);
		static void RemoveFont(std::string fontName);

		friend class Font;
	};
}