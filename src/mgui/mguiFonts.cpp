#include "mguiFonts.h"

#include "mguiFont.h"

using namespace std;



map<string, mgui::Font*> mgui::Fonts::_fontsByName = map<string, Font*>();
mgui::Fonts mgui::Fonts::_fonts = mgui::Fonts();

mgui::Fonts::Fonts() {}

mgui::Fonts::~Fonts()
{
	// Remove all fonts
	RemoveAllFonts();
}

void mgui::Fonts::AddFont(string fontName, string fontFile, uint16_t fontSize)
{
	Font* font = new Font(fontName, fontFile, fontSize);
	_fontsByName.insert(pair<string, Font*>(fontName, font ));
}

void mgui::Fonts::GetFont(string fontName, Font** font)
{
	*font = _fontsByName[fontName];
}

void mgui::Fonts::RemoveFont(string fontName)
{
	// Get font
	Font* font;
	GetFont(fontName, &font);
	
	// Erase from map
	_fontsByName.erase(fontName);

	delete font;
}

void mgui::Fonts::RemoveAllFonts()
{
	for (pair<string, Font*> element : _fontsByName)
	{
		delete element.second;
	}
}
