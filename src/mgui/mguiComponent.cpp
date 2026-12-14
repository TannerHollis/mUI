#include "mguiComponent.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

#include "mguiLayout.h"

#include "mguiImgs.h"

using namespace std;



uint32_t mgui::Component::_idCounter = ID_START;

uint32_t mgui::Component::GetNextID()
{
	_idCounter++;
	return _idCounter;
}

mgui::Component::Component(string name, uint16_t width, uint16_t height)
{
	// Get ID from static ID allocation
	_id = GetNextID();

	// Set parent
	_parent = nullptr;

	// Flag for repositioning
	_needsPositionRecalculated = true;
	_needsRepositioning = true;

	// Set name
	_name = name;

	// Set nullptr
	_layout = nullptr;

	// Set size
	SetSize(width, height);	

	// Set design style
	_designStyle = nullptr;

	// Set controls
	SetVisible(true);
	SetEnabled(true);
}

uint32_t mgui::Component::GetID() const
{
	return _id;
}

void mgui::Component::GetGlobalPosition(Vec2<uint16_t>* pos)
{
	// If component needs repositioning, recalculate positions
	if(_needsPositionRecalculated)
	{
		if(_parent != nullptr) //  If parent, add offset to parents position
		{
			Vec2<uint16_t> parentPos;
			_parent->GetGlobalPosition(&parentPos);

			// Store global position
			_globalPosition.x = static_cast<uint16_t>(parentPos.x + _localPosition.x);
			_globalPosition.y = static_cast<uint16_t>(parentPos.y + _localPosition.y);
		}
		else //  Otherwise, must be a window root set to just offset
		{
			_globalPosition.x = static_cast<uint16_t>(_localPosition.x);
			_globalPosition.y = static_cast<uint16_t>(_localPosition.y);
		}

		// Unflag positioning
		_needsPositionRecalculated = false;
	}

	pos->x = _globalPosition.x;
	pos->y = _globalPosition.y;
}

void mgui::Component::FlagRecalculatePosition()
{
	_needsPositionRecalculated = true;

	if(_layout != nullptr)
		_layout->FlagRecalculatePosition();
}

void mgui::Component::FlagNeedsRepositioning()
{
	_needsRepositioning = true;

	if (_layout != nullptr)
		_layout->FlagNeedsRepositioning();

	FlagRecalculatePosition();
}

bool mgui::Component::NeedsRepositioning()
{
	return _needsRepositioning;
}

void mgui::Component::SetSize(uint16_t width, uint16_t height)
{
	if (_width != width || _height != height) // If size is different than before, flag for repositioning
		FlagRecalculatePosition();

	_width = width;
	_height = height;

	// Apply sizing to layout
	if (_layout)
	{
		_layout->SetLocalPosition(_margin.x, _margin.y);
		_layout->SetSize(_width - _margin.x * 2, _height - _margin.y * 2);
	}
}

void mgui::Component::GetSize(Vec2<uint16_t>* size)
{
	size->x = _width;
	size->y = _height;
}

void mgui::Component::SetLocalPosition(int16_t x, int16_t y)
{
	if (_localPosition.x != x || _localPosition.y != y)
		FlagNeedsRepositioning();

	_localPosition.x = x;
	_localPosition.y = y;
}

void mgui::Component::GetLocalPosition(Vec2<uint16_t>* pos)
{
	pos->x = _localPosition.x;
	pos->y = _localPosition.y;
}

void mgui::Component::SetLayout(Layout* layout)
{
	_layout = layout;
	if (_layout == nullptr)
		return;

	// Assing parent to layout
	_layout->SetParent(this);

	// Assign Design Style
	SetDesignStyle(_designStyle);

	// Assign sizing to newly added layout
	SetSize(_width, _height);
}

mgui::Layout *mgui::Component::GetLayout()
{
	return _layout;
}

void mgui::Component::SetPadding(int16_t x, int16_t y)
{
	if (_padding.x != x || _padding.y != y)
		FlagNeedsRepositioning();

	_padding.x = x;
	_padding.y = y;
}

void mgui::Component::GetPadding(Vec2<uint16_t>* padding)
{
	padding->x = _padding.x;
	padding->y = _padding.y;
}

void mgui::Component::SetParent(Component *parent)
{
	_parent = parent;
}

mgui::Component* mgui::Component::GetParent()
{
	return _parent;
}

void mgui::Component::SetMargin(int16_t x, int16_t y)
{
	if (_margin.x != x || _margin.y != y)
		FlagNeedsRepositioning();

	_margin.x = x;
	_margin.y = y;
}

void mgui::Component::GetMargin(Vec2<uint16_t>* margin)
{
	margin->x = _margin.x;
	margin->y = _margin.y;
}


void mgui::Component::SetVisible(bool visible)
{
	_visible = visible;
	_enabled = visible ? _enabled : visible;

	if (_layout != nullptr)
		_layout->SetVisible(visible);
}

bool mgui::Component::IsVisible()
{
	return _visible;
}

void mgui::Component::SetEnabled(bool enabled)
{
	_enabled = enabled;

	if (_layout != nullptr)
		_layout->SetEnabled(enabled);
}

bool mgui::Component::IsEnabled()
{
	return _enabled;
}

void mgui::Component::SetUserData(void *data)
{
	_userData = data;
}

void *mgui::Component::GetUserData()
{
	return _userData;
}

void mgui::Component::SetDesignStyle(DesignStyle* style)
{
	_designStyle = style;
	
	if (_layout != nullptr)
		_layout->SetDesignStyle(style);
}

mgui::DesignStyle* mgui::Component::GetDesignStyle()
{
	return _designStyle;
}

bool mgui::Component::ContainsPoint(Vec2<uint16_t> pos)
{
	if (!_visible)
		return false;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	return pos.x >= anchor.x
		&& pos.x < static_cast<uint16_t>(anchor.x + _width)
		&& pos.y >= anchor.y
		&& pos.y < static_cast<uint16_t>(anchor.y + _height);
}

void mgui::Component::SendEvent(MouseEvent *e)
{
	_lastTimeStamp = e->e->timeStamp;

	if (_layout != nullptr)
		_layout->SendEvent(e);
}

void mgui::Component::SendEvent(KeyboardEvent *e)
{
	_lastTimeStamp = e->e->timeStamp;

	if (_layout != nullptr)
		_layout->SendEvent(e);
}

void mgui::Component::GetCenter(Vec2<uint16_t>* center)
{
	Vec2<uint16_t> pos;
	GetGlobalPosition(&pos);

	center->x = pos.x + _width / 2;
	center->y = pos.y + _height / 2;
}

void mgui::Component::Render(ImgRGB* layer, float timeStamp)
{
	if(!_visible)
		return;

	// Store timeStamp
	_lastTimeStamp = timeStamp;

#if DEBUG_DRAW
	ColorRGB uniqueColor = ColorRGB::GetUniqueColor(GetID());
	Vec2<uint16_t> pos;
	GetGlobalPosition(&pos);
	uint16_t x0 = pos.x;
	uint16_t y0 = pos.y;
	uint16_t x1 = x0 + _width - 1;
	uint16_t y1 = y0 + _height - 1;
	Drawing::DrawRectangle(layer, x0, y0, x1, y1, uniqueColor, false);
#endif

	// If layout, iterate through children
	if (_layout != nullptr)
		_layout->Render(layer, timeStamp);
}

float mgui::Component::GetLastTimeStamp()
{
	return _lastTimeStamp;
}

string mgui::Component::GetName()
{
	return _name;
}

string mgui::Component::GetComponentPath()
{
	if (_parent != nullptr)
		return _parent->GetComponentPath() + "." + _name;
	else
		return _name;
}
