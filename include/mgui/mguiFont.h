#pragma once

#include "common.h"

#include <map>
#include <memory>
#include <string>

namespace mgui
{
	class Font
	{
	private:
		std::string _fontName;
		std::string _fontFile;
		void* _sft;
		uint8_t* _fileBuffer;
		std::map<char, ImgA*> _charCache;

		// Get rendered character size
		void GetCharSize(char c, Vec2<uint16_t>* size);

		// Get character glyph
		uint_fast32_t GetCharGlyph(char c);

		// Remove all character cache
		void RemoveAllCharacterCache();

	protected:
		// Constructor/Desctructor
		Font(std::string fontName, std::string fontFile, uint16_t size);
		~Font();

	public:
		// Get full rendered text size
		void GetTextSize(std::string text, Vec2<uint16_t>* size);

		// Render text to &mguiImgA
		void RenderText(std::string text, ImgA* img);

		friend class Fonts; // Create friend for generator
	};
}
