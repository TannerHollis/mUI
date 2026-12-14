#include "Components/mguiSlider.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"


#include <algorithm>

using namespace std;



mgui::Components::Slider::Slider(uint16_t width, uint16_t thickness)
	: Interactable("Slider", width, thickness)
	, _value(0.0f)
	, _min(0.0f)
	, _max(1.0f)
	, _thickness(thickness)
	, _onChanged(nullptr)
{
	RegisterCallback_OnSelected([this](MouseEvent* e) { OnSelected(e); });
	RegisterCallback_OnDrag([this](MouseEvent* e) { OnDrag(e); });
}

void mgui::Components::Slider::SetRange(float minValue, float maxValue)
{
	_min = minValue;
	_max = maxValue > minValue ? maxValue : minValue + 1.0f;
	SetValue(_value);
}

void mgui::Components::Slider::SetValue(float value)
{
	const float clamped = std::clamp(value, _min, _max);
	if (clamped == _value)
		return;
	_value = clamped;
	Event ev{ this, GetLastTimeStamp() };
	TriggerCallback(&_onChanged, &ev);
}

float mgui::Components::Slider::GetValue() const
{
	return _value;
}

float mgui::Components::Slider::GetNormalized() const
{
	return (_value - _min) / (_max - _min);
}

void mgui::Components::Slider::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::Slider::UpdateFromMouse(MouseEvent* e)
{
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	if (size.x <= _thickness)
		return;

	const float usable = static_cast<float>(size.x - _thickness);
	float t = (static_cast<float>(e->pos.x) - static_cast<float>(anchor.x) - _thickness * 0.5f) / usable;
	t = std::clamp(t, 0.0f, 1.0f);
	SetValue(_min + t * (_max - _min));
}

void mgui::Components::Slider::OnSelected(MouseEvent* e)
{
	UpdateFromMouse(e);
}

void mgui::Components::Slider::OnDrag(MouseEvent* e)
{
	UpdateFromMouse(e);
}

void mgui::Components::Slider::SendEvent(MouseEvent* e)
{
	Interactable::SendEvent(e);
}

void mgui::Components::Slider::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA track = style->GetComponentColor(IsEnabled());
	ColorRGBA fill = style->GetComponentAccentColor(IsEnabled(), IsHovered(), IsSelected());

	const uint16_t midY = anchor.y + size.y / 2;
	const uint16_t trackH = std::max<uint16_t>(4, size.y / 3);
	Drawing::DrawRectangle(
		layer,
		anchor.x,
		static_cast<uint16_t>(midY - trackH / 2),
		anchor.x + size.x,
		static_cast<uint16_t>(midY + trackH / 2),
		track,
		true);

	const uint16_t thumbX = static_cast<uint16_t>(
		anchor.x + GetNormalized() * (size.x - _thickness));
	Drawing::DrawRectangle(
		layer,
		thumbX,
		anchor.y,
		thumbX + _thickness,
		anchor.y + size.y,
		fill,
		true);

	Component::Render(layer, timeStamp);
}
