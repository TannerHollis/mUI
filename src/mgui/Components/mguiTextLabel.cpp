#include "Components/mguiTextLabel.h"

#include "mguiFont.h"

#include "mguiFonts.h"

#include "mguiImg.h"

#include "mguiDesignStyle.h"

using namespace std;



mgui::Components::TextLabel::TextLabel(string text, string fontName) : Component("TextLabel", 0, 0), _img(0, 0)
{
	// Store color and text
	_text = text;

	// Get font
	SetFont(fontName);
}

void mgui::Components::TextLabel::SetFont(string fontName)
{
	// Store font name
	_fontName = fontName;

	// Get font name
	Fonts::GetFont(fontName, &_font);

	// Re-render text
	SetText(_text);
}

void mgui::Components::TextLabel::SetText(string text)
{
	_text = text;

	// If image data is not null, deallocate memory
	if (_img.data != nullptr)
	{
		delete[] _img.data;
		_img.data = nullptr;
	}

	if (_font == nullptr)
	{
		_img.size.x = 0;
		_img.size.y = 0;
		SetSize(0, 0);
		return;
	}

	_font->RenderText(text, &_img);

	// Set component size
	SetSize(_img.size.x, _img.size.y);
}

string mgui::Components::TextLabel::GetText()
{
	return _text;
}

void mgui::Components::TextLabel::Render(ImgRGB* layer, float timeStamp)
{
	Component::Render(layer, timeStamp);

	if (!IsVisible())
		return;

	// Get anchor and blend string buffer
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	ColorRGBA color = Component::GetDesignStyle()->GetTextColor();

	// Blend text onto layer 
	Drawing::BlendImg(layer, &_img, color, anchor.x, anchor.y);
}
