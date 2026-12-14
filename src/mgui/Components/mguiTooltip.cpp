#include "Components/mguiTooltip.h"

#include "mguiDesignStyle.h"

#include "mguiFont.h"

#include "mguiFonts.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::Tooltip::Tooltip(const std::string& text, const std::string& fontName, float delaySeconds)
	: Component("Tooltip", 0, 0)
	, _target(nullptr)
	, _text(text)
	, _fontName(fontName)
	, _delay(delaySeconds)
	, _hoverStart(0.0f)
	, _hovering(false)
	, _showing(false)
	, _padding(6)
{
	// Stay visible so Layout still dispatches mouse events for hover tracking.
	SetVisible(true);
}

void mgui::Components::Tooltip::AttachTo(Component* target)
{
	_target = target;
}

mgui::Component* mgui::Components::Tooltip::GetTarget() const
{
	return _target;
}

void mgui::Components::Tooltip::SetText(const std::string& text)
{
	_text = text;
}

std::string mgui::Components::Tooltip::GetText() const
{
	return _text;
}

void mgui::Components::Tooltip::SetDelay(float seconds)
{
	_delay = seconds;
}

void mgui::Components::Tooltip::SendEvent(MouseEvent* e)
{
	if (_target == nullptr)
	{
		_hovering = false;
		_showing = false;
		return;
	}

	const bool over = _target->ContainsPoint(e->pos);
	if (over && !_hovering)
	{
		_hovering = true;
		_hoverStart = e->e->timeStamp;
		_showing = false;
	}
	else if (!over)
	{
		_hovering = false;
		_showing = false;
	}
	else if (_hovering && !_showing && (e->e->timeStamp - _hoverStart) >= _delay)
	{
		_showing = true;

		Font* font = nullptr;
		Fonts::GetFont(_fontName, &font);
		Vec2<uint16_t> textSize;
		textSize.x = 40;
		textSize.y = 16;
		if (font != nullptr)
			font->GetTextSize(_text, &textSize);

		SetSize(
			static_cast<uint16_t>(textSize.x + _padding * 2),
			static_cast<uint16_t>(textSize.y + _padding * 2));

		Vec2<uint16_t> targetPos;
		Vec2<uint16_t> targetSize;
		_target->GetGlobalPosition(&targetPos);
		_target->GetSize(&targetSize);

		Vec2<uint16_t> parentPos;
		if (GetParent() != nullptr)
			GetParent()->GetGlobalPosition(&parentPos);
		else
			parentPos = Vec2<uint16_t>();

		SetLocalPosition(
			static_cast<int16_t>(targetPos.x - parentPos.x),
			static_cast<int16_t>(targetPos.y + targetSize.y + 4 - parentPos.y));
		FlagRecalculatePosition();
	}

	// Do not steal interaction; still allow nested layout if any
	Component::SendEvent(e);
}

void mgui::Components::Tooltip::Render(ImgRGB* layer, float timeStamp)
{
	(void)timeStamp;
	if (!IsVisible() || !_showing)
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA bg = style != nullptr ? style->GetFGColor(true) : ColorRGBA(250, 250, 210);
	ColorRGBA border = style != nullptr ? style->GetComponentColor(true) : ColorRGBA(120, 120, 120);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, bg, true);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, border, false);

	Font* font = nullptr;
	Fonts::GetFont(_fontName, &font);
	if (font != nullptr)
	{
		ImgA glyph(0, 0);
		font->RenderText(_text, &glyph);
		ColorRGBA textColor = style != nullptr ? style->GetTextColor() : ColorRGBA(40, 40, 40);
		Drawing::BlendImg(
			layer,
			&glyph,
			textColor,
			static_cast<uint16_t>(anchor.x + _padding),
			static_cast<uint16_t>(anchor.y + _padding));
		delete[] glyph.data;
		glyph.data = nullptr;
	}
}
