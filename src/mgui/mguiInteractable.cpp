#include "mguiInteractable.h"

using namespace std;



mgui::Interactable::Interactable(string name, uint16_t width, uint16_t height) : Component(name, width, height) 
{
	// Initialize variables
	_clicked = false;
	_hovered = false;
	_selected = false;
	_chars = "";

	// Initialize callbacks
	_onEnter = nullptr;
	_onLeave = nullptr;
	_onClick = nullptr;
	_onRelease = nullptr;

	// Initialize interactable mask
	_interactableMask = false;
}

void mgui::Interactable::SendEvent(KeyboardEvent *e)
{
	Component::SendEvent(e);
}

void mgui::Interactable::SendEvent(MouseEvent *e)
{
	UpdateHovered(e);
	UpdateClicked(e);
	UpdateSelected(e);

	// Nested children (composite widgets) still receive events
	Component::SendEvent(e);
}

void mgui::Interactable::RegisterCallback(EventCallback function, EventCallback *callback)
{
	*callback = function;
}

void mgui::Interactable::RegisterCallback(MouseEventCallback function, MouseEventCallback *callback)
{
	*callback = function;
}

void mgui::Interactable::RegisterCallback(KeyboardEventCallback function, KeyboardEventCallback *callback)
{
	*callback = function;
}

void mgui::Interactable::RegisterCallback_OnEnter(EventCallback function)
{
	RegisterCallback(function, &_onEnter);
}

void mgui::Interactable::RegisterCallback_OnLeave(EventCallback function)
{
	RegisterCallback(function, &_onLeave);
}

void mgui::Interactable::RegisterCallback_OnClick(MouseEventCallback function)
{
	RegisterCallback(function, &_onClick);
}

void mgui::Interactable::RegisterCallback_OnRelease(MouseEventCallback function)
{
	RegisterCallback(function, &_onRelease);
}

void mgui::Interactable::RegisterCallback_OnSelected(MouseEventCallback function)
{
	RegisterCallback(function, &_onSelected);
}

void mgui::Interactable::RegisterCallback_OnUnselected(MouseEventCallback function)
{
	RegisterCallback(function, &_onUnselected);
}

void mgui::Interactable::RegisterCallback_OnDrag(MouseEventCallback function)
{
	RegisterCallback(function, &_onDrag);
}

bool mgui::Interactable::IsWithin(Vec2<uint16_t> pos)
{
	// If not visible, never check
	if(!IsVisible())
		return false;

	// Get anchor
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	// Get size
	Vec2<uint16_t> size;
	GetSize(&size);

	// Get enabled
	bool enabled = IsEnabled();

	if (enabled) // Must be enabled to check within bounding box
	{
		if(!_interactableMask) // If mask is not set, use component size
			return (pos.x > anchor.x
				&& pos.x < anchor.x + size.x
				&& pos.y > anchor.y
				&& pos.y < anchor.y + size.y);
		else // If mask is set, use mask size and coordinates
			return (pos.x > anchor.x + _interactableMaskLocalPosition.x
				&& pos.x < anchor.x + _interactableMaskLocalPosition.x + _interactableMaskSize.x
				&& pos.y > anchor.y + _interactableMaskLocalPosition.y
				&& pos.y < anchor.y + _interactableMaskLocalPosition.y + _interactableMaskSize.y);
	}
	
	return false;
}

void mgui::Interactable::SetInteractableRegion(int16_t x, int16_t y, uint16_t width, uint16_t height)
{
	_interactableMask = true;
	
	// Set local coordinates
	_interactableMaskLocalPosition.x = x;
	_interactableMaskLocalPosition.y = y;

	// Set size
	_interactableMaskSize.x = width;
	_interactableMaskSize.y = height;
}

void mgui::Interactable::DisableInteractableRegion()
{
	_interactableMask = false;

	// Set to default (0,0)
	_interactableMaskLocalPosition = Vec2<int16_t>();
	_interactableMaskSize = Vec2<uint16_t>();
}


// Trigger onEnter and onLeave if hovered
void mgui::Interactable::UpdateHovered(MouseEvent *e)
{
	bool within = IsWithin(e->pos);
	if(!IsHovered())
	{
		if(within)
		{
			SetHovered(true);
			TriggerCallback(&_onEnter, e->e);
		}
	}
	else
	{
		if(!within)
		{
			SetHovered(false);
			TriggerCallback(&_onLeave, e->e);
		}
	}
}

// Trigger update if clicked
void mgui::Interactable::UpdateClicked(MouseEvent *e)
{
	bool within = IsWithin(e->pos);
	if(!IsClicked())
	{
		if(within && e->buttons.left)
		{
			SetClicked(true);
			e->e->component = this;
			TriggerCallback(&_onClick, e);
		}
	}
	else
	{
		if(!e->buttons.left)
		{
			SetClicked(false);
			e->e->component = this;
			TriggerCallback(&_onRelease, e);
		}
	}
}

// Trigger update if selected or selected and dragging
void mgui::Interactable::UpdateSelected(MouseEvent* e)
{
	bool within = IsWithin(e->pos);
	if (!IsSelected())
	{
		if (within && e->buttons.left)
		{
			SetSelected(true);
			e->e->component = this;
			TriggerCallback(&_onSelected, e);
		}
	}
	else
	{
		if (!e->buttons.left)
		{
			SetSelected(false);
			e->e->component = this;
			TriggerCallback(&_onRelease, e);
		}
		else
		{
			e->e->component = this;
			TriggerCallback(&_onDrag, e);
		}
	}
}

void mgui::Interactable::SetHovered(bool value)
{
	_hovered = value;
}

bool mgui::Interactable::IsHovered()
{
	return _hovered;
}

void mgui::Interactable::SetClicked(bool value)
{
	_clicked = value;
}

bool mgui::Interactable::IsClicked()
{
	return _clicked;
}

void mgui::Interactable::SetSelected(bool value)
{
	_selected = value;
}

bool mgui::Interactable::IsSelected()
{
	return _selected;
}

void mgui::Interactable::TriggerCallback(EventCallback *callback, Event* e)
{
	// If function pointer is null return
	if(!*callback)
		return;

	// Dereference function pointer and run function
	(*callback)(e);
}

void mgui::Interactable::TriggerCallback(MouseEventCallback *callback, MouseEvent *e)
{
	// If function pointer is null return
	if(!*callback)
		return;
	
	// Dereference function pointer and run function
	(*callback)(e);
}

void mgui::Interactable::TriggerCallback(KeyboardEventCallback *callback, KeyboardEvent *e)
{
	// If function pointer is null return
	if(!*callback)
		return;
	
	// Dereference function pointer and run function
	(*callback)(e);
}
