#include "Components/mguiToggle.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::Toggle::Toggle(uint16_t width, uint16_t height)
	: Interactable("Toggle", width, height)
	, _on(false)
	, _onChanged(nullptr)
{
	Interactable::RegisterCallback_OnClick([this](MouseEvent* e) { OnClickInternal(e); });
}

void mgui::Components::Toggle::OnClickInternal(MouseEvent* e)
{
	e->e->component = this;
	SetOn(!_on, true);
}

void mgui::Components::Toggle::SetOn(bool on, bool notify)
{
	if (_on == on)
		return;
	_on = on;
	if (notify)
	{
		Event ev{ this, GetLastTimeStamp() };
		TriggerCallback(&_onChanged, &ev);
	}
}

bool mgui::Components::Toggle::IsOn() const
{
	return _on;
}

void mgui::Components::Toggle::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::Toggle::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA track = _on
		? style->GetComponentAccentColor(IsEnabled(), IsHovered(), true)
		: style->GetComponentColor(IsEnabled());
	Drawing::DrawRoundedRectangle(
		layer,
		anchor.x,
		anchor.y,
		anchor.x + size.x,
		anchor.y + size.y,
		static_cast<float>(size.y / 2),
		track,
		true);

	const uint16_t pad = 2;
	const uint16_t thumb = size.y > pad * 2 ? static_cast<uint16_t>(size.y - pad * 2) : size.y;
	const uint16_t thumbX = _on
		? static_cast<uint16_t>(anchor.x + size.x - pad - thumb)
		: static_cast<uint16_t>(anchor.x + pad);
	Drawing::DrawCircle(
		layer,
		thumbX + thumb / 2,
		anchor.y + size.y / 2,
		static_cast<float>(thumb / 2),
		ColorRGBA(245, 245, 245),
		true);

	Component::Render(layer, timeStamp);
}
