#include "Components/mguiProgressBar.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"


#include <algorithm>

using namespace std;



mgui::Components::ProgressBar::ProgressBar(uint16_t width, uint16_t height)
	: Component("ProgressBar", width, height)
	, _value(0.0f)
	, _min(0.0f)
	, _max(1.0f)
{
}

void mgui::Components::ProgressBar::SetRange(float minValue, float maxValue)
{
	_min = minValue;
	_max = maxValue > minValue ? maxValue : minValue + 1.0f;
	SetValue(_value);
}

void mgui::Components::ProgressBar::SetValue(float value)
{
	_value = std::clamp(value, _min, _max);
}

float mgui::Components::ProgressBar::GetValue() const
{
	return _value;
}

float mgui::Components::ProgressBar::GetNormalized() const
{
	return (_value - _min) / (_max - _min);
}

void mgui::Components::ProgressBar::Render(ImgRGB* layer, float timeStamp)
{
	Component::Render(layer, timeStamp);
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA track = style->GetComponentColor(IsEnabled());
	ColorRGBA fill = style->GetComponentAccentColor(IsEnabled(), false, false);

	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, track, true);

	const uint16_t fillW = static_cast<uint16_t>(GetNormalized() * size.x);
	if (fillW > 0)
		Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + fillW, anchor.y + size.y, fill, true);
}
