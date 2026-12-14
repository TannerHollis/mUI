#include "Components/mguiSeparator.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::Separator::Separator(Orientation orientation, uint16_t length, uint16_t thickness)
	: Component("Separator", 0, 0)
	, _orientation(orientation)
	, _thickness(thickness == 0 ? 1 : thickness)
{
	if (_orientation == HORIZONTAL)
		SetSize(length, _thickness);
	else
		SetSize(_thickness, length);
}

void mgui::Components::Separator::SetThickness(uint16_t thickness)
{
	_thickness = thickness == 0 ? 1 : thickness;
	Vec2<uint16_t> size;
	GetSize(&size);
	if (_orientation == HORIZONTAL)
		SetSize(size.x, _thickness);
	else
		SetSize(_thickness, size.y);
}

mgui::Components::Separator::Orientation mgui::Components::Separator::GetOrientation() const
{
	return _orientation;
}

void mgui::Components::Separator::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA color = style != nullptr ? style->GetComponentColor(IsEnabled()) : ColorRGBA(160, 160, 160);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, color, true);

	Component::Render(layer, timeStamp);
}
