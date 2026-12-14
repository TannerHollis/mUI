#include "Components/mguiTextField.h"

#include "mguiDesignStyle.h"

#include "mguiFont.h"

#include "mguiFonts.h"

#include "mguiImg.h"


#include <cmath>

using namespace std;



mgui::Components::TextField::TextField(uint16_t width, uint16_t height, const std::string& fontName)
	: Interactable("TextField", width, height)
	, _text()
	, _fontName(fontName)
	, _focused(false)
	, _caretBlinkStart(0.0f)
	, _onChanged(nullptr)
{
}

void mgui::Components::TextField::SetText(const std::string& text)
{
	if (_text == text)
		return;
	_text = text;
	Event ev{ this, GetLastTimeStamp() };
	TriggerCallback(&_onChanged, &ev);
}

std::string mgui::Components::TextField::GetText() const
{
	return _text;
}

void mgui::Components::TextField::SetFocused(bool focused)
{
	_focused = focused;
	if (_focused)
		_caretBlinkStart = GetLastTimeStamp();
}

bool mgui::Components::TextField::IsFocused() const
{
	return _focused;
}

void mgui::Components::TextField::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::TextField::EnsureFocus(MouseEvent* e)
{
	if (IsWithin(e->pos) && e->buttons.left && e->buttons.clicks > 0)
		SetFocused(true);
	else if (e->buttons.left && e->buttons.clicks > 0 && !IsWithin(e->pos))
		SetFocused(false);
}

void mgui::Components::TextField::SendEvent(MouseEvent* e)
{
	Interactable::SendEvent(e);
	EnsureFocus(e);
}

void mgui::Components::TextField::SendEvent(KeyboardEvent* e)
{
	Interactable::SendEvent(e);
	if (!_focused || e->type != KEY_PRESS)
		return;

	bool changed = false;
	if (e->keyCode == 8) // backspace
	{
		if (!_text.empty())
		{
			_text.pop_back();
			changed = true;
		}
	}
	else if (e->key >= 32 && e->key < 127)
	{
		_text.push_back(e->key);
		changed = true;
	}

	if (changed)
	{
		Event ev{ this, e->e->timeStamp };
		TriggerCallback(&_onChanged, &ev);
	}
}

void mgui::Components::TextField::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA bg = style->GetComponentColor(IsEnabled());
	ColorRGBA border = _focused
		? style->GetComponentAccentColor(true, true, true)
		: style->GetComponentColor(IsEnabled());
	ColorRGBA textColor = style->GetTextColor();

	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, bg, true);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, border, false);

	Font* font = nullptr;
	Fonts::GetFont(_fontName, &font);
	if (font != nullptr && !_text.empty())
	{
		ImgA glyph(0, 0);
		// Avoid double-free: TextLabel pattern deletes data; use stack ImgA carefully
		font->RenderText(_text, &glyph);
		Drawing::BlendImg(layer, &glyph, textColor, static_cast<uint16_t>(anchor.x + 4), static_cast<uint16_t>(anchor.y + 4));
		delete[] glyph.data;
		glyph.data = nullptr;
	}

	const bool caretOn = _focused && (std::fmod(timeStamp - _caretBlinkStart, 1.0f) < 0.5f);
	if (caretOn)
	{
		Vec2<uint16_t> textSize;
		textSize.x = 0;
		textSize.y = size.y;
		if (font != nullptr)
			font->GetTextSize(_text, &textSize);
		const uint16_t caretX = static_cast<uint16_t>(anchor.x + 4 + textSize.x);
		Drawing::DrawRectangle(
			layer,
			caretX,
			static_cast<uint16_t>(anchor.y + 3),
			static_cast<uint16_t>(caretX + 1),
			static_cast<uint16_t>(anchor.y + size.y - 3),
			textColor,
			true);
	}

	Component::Render(layer, timeStamp);
}
