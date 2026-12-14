#include "Components/Checkbox/mguiCheckboxBox.h"

#include "mguiAnimation.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::Checkbox::Box::Box(uint16_t size)
	: Interactable("Checkbox::Box", size, size)
	, _checked(false)
	, _animation(nullptr)
	, _animStartTime(0.0f)
	, _animating(false)
	, _animToChecked(false)
{
	_onChecked = nullptr;
	_onUnchecked = nullptr;
	_onChanged = nullptr;
}

void mgui::Components::Checkbox::Box::SetAnimation(Animation* animation)
{
	_animation = animation;
}

void mgui::Components::Checkbox::Box::Render(ImgRGB *layer, float timeStamp)
{
	Component::Render(layer, timeStamp);

	if (!IsVisible())
		return;

	DesignStyle* designStyle = GetDesignStyle();

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	Vec2<uint16_t> size;
	GetSize(&size);

	uint16_t checkPad = CHECKPADDING;
	DesignStyle::ComponentShape shape = designStyle->GetComponentShape();
	ColorRGBA componentColor = designStyle->GetComponentColor(IsEnabled());
	ColorRGBA accentColor = designStyle->GetComponentAccentColor(IsEnabled(), false, IsChecked());

	// Geometric base box
	switch (shape)
	{
	case DesignStyle::ComponentShape::SQUARE:
		Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x - 1, anchor.y + size.y - 1, componentColor, false);
		break;
	case DesignStyle::ComponentShape::ROUNDED:
	{
		uint16_t cornerRadius = designStyle->GetFilletRadius();
		Drawing::DrawRoundedRectangle(layer, anchor.x, anchor.y, anchor.x + size.x - 1, anchor.y + size.y - 1, cornerRadius, componentColor, false);
		break;
	}
	case DesignStyle::ComponentShape::CIRCULAR:
		Drawing::DrawCircle(layer, anchor.x + size.x / 2, anchor.y + size.y / 2, static_cast<float>(size.x / 2), componentColor, false);
		break;
	}

	bool drawChecked = _checked;
	ImgRGBA* frame = nullptr;

	if (_animation != nullptr && !_animation->Empty())
	{
		if (_animating)
		{
			const float elapsed = timeStamp - _animStartTime;
			const float run = _animation->GetRunLength();
			float t = elapsed;
			if (!_animToChecked)
				t = run - elapsed;

			if (elapsed >= run)
			{
				_animating = false;
				drawChecked = _checked;
			}
			else
			{
				frame = _animation->GetFrame(std::max(0.0f, t));
				drawChecked = true; // frame carries the mark
			}
		}
		else if (_checked)
		{
			frame = _animation->GetFrame(_animation->GetRunLength());
		}
	}

	if (frame != nullptr)
	{
		Drawing::BlendImg(layer, frame, static_cast<int16_t>(anchor.x), static_cast<int16_t>(anchor.y));
		return;
	}

	if (!drawChecked)
		return;

	switch (shape)
	{
	case DesignStyle::ComponentShape::SQUARE:
		Drawing::DrawRectangle(layer, anchor.x + checkPad, anchor.y + checkPad, anchor.x + size.x - checkPad, anchor.y + size.y - checkPad, accentColor, true);
		break;
	case DesignStyle::ComponentShape::ROUNDED:
	{
		uint16_t cornerRadius = designStyle->GetFilletRadius();
		Drawing::DrawRoundedRectangle(layer, anchor.x + checkPad, anchor.y + checkPad, anchor.x + size.x - checkPad, anchor.y + size.y - checkPad, cornerRadius, accentColor, true);
		break;
	}
	case DesignStyle::ComponentShape::CIRCULAR:
		Drawing::DrawCircle(layer, anchor.x + size.x / 2, anchor.y + size.y / 2, static_cast<float>(size.x / 2 - checkPad / 2), accentColor, true);
		break;
	}
}

void mgui::Components::Checkbox::Box::SetChecked(bool value)
{
	Event me{ this, GetLastTimeStamp() };

	if ((_checked && !value) || (!_checked && value))
	{
		_checked = value;
		if (_animation != nullptr && !_animation->Empty())
		{
			_animating = true;
			_animToChecked = value;
			_animStartTime = GetLastTimeStamp();
		}

		if (_checked)
			TriggerCallback(&_onChecked, &me);
		else
			TriggerCallback(&_onUnchecked, &me);
		TriggerCallback(&_onChanged, &me);
	}
}

bool mgui::Components::Checkbox::Box::IsChecked()
{
	return _checked;
}

void mgui::Components::Checkbox::Box::UpdateChecked(MouseEvent *e)
{
	bool within = Interactable::IsWithin(e->pos);
	if (within && e->buttons.left && e->buttons.clicks > 0)
		SetChecked(!_checked);
}

void mgui::Components::Checkbox::Box::RegisterCallback_OnChecked(EventCallback function)
{
	RegisterCallback(function, &_onChecked);
}

void mgui::Components::Checkbox::Box::RegisterCallback_OnUnchecked(EventCallback function)
{
	RegisterCallback(function, &_onUnchecked);
}

void mgui::Components::Checkbox::Box::RegisterCallback_OnChanged(EventCallback function)
{
	RegisterCallback(function, &_onChanged);
}

void mgui::Components::Checkbox::Box::SendEvent(MouseEvent *e)
{
	Interactable::SendEvent(e);
	UpdateChecked(e);
}

void mgui::Components::Checkbox::Box::SendEvent(KeyboardEvent *e)
{
	Interactable::SendEvent(e);
}
