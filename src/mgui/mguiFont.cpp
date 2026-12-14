#include "mguiFont.h"


#include "utils/fileio.h"


#include "schrift.h"

#include "utf8_to_utf32.h"

using namespace std;



void mgui::Font::RemoveAllCharacterCache()
{
	for (pair<char, ImgA*> element : _charCache)
	{
		delete element.second;
	}
}

mgui::Font::Font(string fontName, string fontFile, uint16_t size)
{
	// Save parameters
	_fontName = fontName;
	_fontFile = fontFile;

	// Initialize the dft
	_sft = new SFT;
	SFT* sft = static_cast<SFT*>(_sft);
	sft->xScale = (double)size;
	sft->yScale = (double)size;
	sft->xOffset = 0;
	sft->yOffset = 0;
	sft->flags = SFT_DOWNWARD_Y;
	
	// Load file to memory and then load the sft
	uint32_t fileSize;
	file_io_load(fontFile, &_fileBuffer, &fileSize);
	sft->font = sft_loadmem(_fileBuffer, fileSize);

	// Initialize character cache
	_charCache = map<char, ImgA*>();

	// Get font metrics
	SFT_LMetrics lmtx;
	sft_lmetrics(sft, &lmtx);

	// Free file buffer
	//free_file_io(file_buffer);
}

mgui::Font::~Font()
{
	// Get sft
	SFT* sft = static_cast<SFT*>(_sft);

	// Free sft font
	sft_freefont(sft->font);

	// Remove all cahracter caching
	RemoveAllCharacterCache();

	// Free file buffer
	file_io_free(_fileBuffer);
}

void mgui::Font::GetTextSize(string text, Vec2<uint16_t>* size)
{
	// Get sft
	SFT* sft = static_cast<SFT*>(_sft);

	// Set height according to line metrics
	SFT_LMetrics lmtx;
	sft_lmetrics(sft, &lmtx);
	size->y = static_cast<uint16_t>(ceil(lmtx.ascender - lmtx.descender));

	// Set width to the sum of all character minus the kerning spacing between.
	uint16_t width = 0;
	float kerningWidth = 0;
	for (uint16_t i = 0; i < text.length(); i++)
	{
		// Get character
		char character = text[i];

		// Get character size
		Vec2<uint16_t> charSize;
		GetCharSize(character, &charSize);
		
		// Get kerning if at second character, otherwise no kerning
		SFT_Kerning kmtx;
		if (i > 0)
		{
			SFT_Glyph gLeft = GetCharGlyph(text[i - 1]);
			SFT_Glyph gRight = GetCharGlyph(text[i]);
			sft_kerning(sft, gLeft, gRight, &kmtx);
		}
		else
		{
			kmtx.xShift = 0; 
			kmtx.yShift = 0;
		}

		// Add character width
		width += charSize.x;
		kerningWidth += static_cast<float>(kmtx.xShift);
	}

	size->x = width + static_cast<int16_t>(floorf(kerningWidth));
}

void mgui::Font::RenderText(string text, ImgA* img)
{
	// Get sft
	SFT* sft = static_cast<SFT*>(_sft);

	// Get text size
	GetTextSize(text, &img->size);

	// Get line metrics
	SFT_LMetrics lmtx;
	sft_lmetrics(sft, &lmtx);

	// Initialize write header
	float head = 0;

	// Initialize memory and fill with zeros
	img->data = new uint8_t[img->size.x * img->size.y];
	memset((img->data), 0, img->size.x * img->size.y);

	for (uint16_t i = 0; i < text.length(); i++)
	{
		// Get character
		char character = text[i];

		// Get character size
		Vec2<uint16_t> charSize;
		GetCharSize(character, &charSize);

		// Get Glyph
		SFT_Glyph gid = GetCharGlyph(character);

		// Check if character is in cache
		if (_charCache.find(character) == _charCache.end())
		{
			// Confiure SFT image and allocate memory for character image
			SFT_Image charImg;
			charImg.width = charSize.x;
			charImg.height = charSize.y;
			charImg.pixels = new uint8_t[charSize.x * charSize.y];

			// Render glyph
			sft_render(sft, gid, charImg);

			// Create new character image to save and copy data
			ImgA* newCharImg = new ImgA(charImg.width, charImg.height);
			memcpy(newCharImg->data, charImg.pixels, charSize.x * charSize.y);

			// Create a new character entry to cache
			_charCache.insert( make_pair(character, newCharImg) );

			delete[] charImg.pixels;
		}

		// Initialize pointer to character image
		ImgA* charImg = _charCache[character];

		//Get glyph metrics
		SFT_GMetrics gmtx;
		sft_gmetrics(sft, gid, &gmtx);

		// Get kerning if at second character, otherwise no kerning
		SFT_Kerning kmtx;
		if (i > 0)
			sft_kerning(sft, GetCharGlyph(text[i - 1]), gid, &kmtx);
		else
			kmtx.xShift = 0; kmtx.yShift = 0;

		// Copy char buffer to text buffer
		for (uint16_t j = 0; j < charSize.y; j++)
		{
			// Calculate destination coords
			uint16_t x = static_cast<uint16_t>(head + static_cast<float>(kmtx.xShift) + static_cast<float>(gmtx.leftSideBearing));
			uint16_t y = static_cast<int16_t>(floor(lmtx.ascender)) + gmtx.yOffset + j - 1;

			// Calculate destination index
			uint32_t dstIndex = y * img->size.x + x;
			uint32_t srcIndex = j * charSize.x;
			uint8_t* dst = &(img->data[dstIndex]);
			uint8_t* src = &charImg->data[srcIndex];

			// Copy buffer and blend
			for (uint16_t k = 0; k < charSize.x; k++)
			{
				dst[k] += dst[k] + src[k] > 255 ? 255 : src[k]; // Check if addition is larger than uint8_t max, otherwise add
			}
		}

		// Increment head
		head += static_cast<float>(gmtx.advanceWidth);
	}
}

void mgui::Font::GetCharSize(char c, Vec2<uint16_t>* size)
{
	// Get sft
	SFT* sft = static_cast<SFT*>(_sft);

	// Get glyph
	SFT_Glyph gid = GetCharGlyph(c);

	// Get metrics
	SFT_GMetrics mtx;
	sft_gmetrics(sft, gid, &mtx);

	// Set size
	size->x = static_cast<uint16_t>(std::max(mtx.minWidth, static_cast<int>(mtx.advanceWidth + mtx.leftSideBearing)));
	size->y = mtx.minHeight;
}

SFT_Glyph mgui::Font::GetCharGlyph(char c)
{
	// Get sft
	SFT* sft = static_cast<SFT*>(_sft);

	// Convert utf to utf32
	const char utf8chars[2] = {c, 0};
	uint32_t utf32chars[2];
	uint16_t n = utf8_to_utf32((const uint8_t*)&utf8chars, (uint32_t*)&utf32chars, 2);

	// Lookup glyph
	SFT_Glyph gid;
	sft_lookup(sft, utf32chars[0], &gid);

	return gid;
}
