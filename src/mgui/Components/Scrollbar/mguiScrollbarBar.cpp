#include "Components/Scrollbar/mguiScrollbarBar.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



void mgui::Components::Scrollbar::Bar::_onDrag(MouseEvent* e)
{
	// Calculate new positions
	int16_t dragDistance = ((_scrollbar.orientation == VERTICAL ? e->pos.y : e->pos.x) - _dragStart);
	uint16_t viewPortDistance = *_scrollbar.viewPortEnd - *_scrollbar.viewPortStart;
	uint16_t* start = _scrollbar.viewPortStart;
	uint16_t* end = _scrollbar.viewPortEnd;
	
	// Get component size
	Vec2<uint16_t> compSize;
	GetSize(&compSize);

	// Caclulate actual distance
	int16_t dragDistanceActual = dragDistance * *_scrollbar.viewPortTotalLength / \
		(_scrollbar.orientation == VERTICAL ? compSize.y : compSize.x);

	// Check bounds
	if (_viewDragStart + dragDistanceActual < 0)
	{
		*start = 0;
		*end = viewPortDistance;
	}
	else if (_viewDragEnd + dragDistanceActual > *_scrollbar.viewPortTotalLength)
	{
		*start = *_scrollbar.viewPortTotalLength - viewPortDistance;
		*end = *_scrollbar.viewPortTotalLength;
	}
	else
	{
		*start = _viewDragStart + dragDistanceActual;
		*end = _viewDragEnd + dragDistanceActual;
	}
}

void mgui::Components::Scrollbar::Bar::_onSelected(MouseEvent* e)
{
	_dragStart = _scrollbar.orientation == VERTICAL ? e->pos.y : e->pos.x;
	_viewDragStart = *_scrollbar.viewPortStart;
	_viewDragEnd = *_scrollbar.viewPortEnd;
}

void mgui::Components::Scrollbar::Bar::GetBarAnchor(Vec2<uint16_t>* anchor)
{
	// Get bar start position
	float start = static_cast<float>(*_scrollbar.viewPortStart) / static_cast<float>(*_scrollbar.viewPortTotalLength);

	// Get component anchor
	Vec2<uint16_t> compAnchor;
	GetGlobalPosition(&compAnchor);

	// Get component size
	Vec2<uint16_t> compSize;
	GetSize(&compSize);

	Vec2<uint16_t> barSize;
	GetBarSize(&barSize);

	const uint16_t thickness = _scrollbar.size;

	// Set bar anchor (center on the thickness axis)
	if (_scrollbar.orientation == VERTICAL)
	{
		anchor->x = compAnchor.x + (thickness - barSize.x) / 2;
		anchor->y = compAnchor.y + static_cast<uint16_t>(start * static_cast<float>(compSize.y));
	}
	else
	{
		anchor->x = compAnchor.x + static_cast<uint16_t>(start * static_cast<float>(compSize.x));
		anchor->y = compAnchor.y + (thickness - barSize.y) / 2;
	}
}

void mgui::Components::Scrollbar::Bar::GetBarSize(Vec2<uint16_t>* size)
{
	// Calculate bar size in percentage
	float percentage = static_cast<float>(*_scrollbar.viewPortEnd - *_scrollbar.viewPortStart) / static_cast<float>(*_scrollbar.viewPortTotalLength);

	// Get component size
	Vec2<uint16_t> compSize;
	GetSize(&compSize);

	const uint16_t thickness = _scrollbar.size;
	const uint16_t thumbThickness = thickness > (BARPADDING * 2)
		? static_cast<uint16_t>(thickness - BARPADDING * 2)
		: thickness;

	// Set bar size
	if (_scrollbar.orientation == VERTICAL)
	{
		size->x = thumbThickness;
		size->y = static_cast<uint16_t>(percentage * static_cast<float>(compSize.y));
	}
	else
	{
		size->x = static_cast<uint16_t>(percentage * static_cast<float>(compSize.x));
		size->y = thumbThickness;
	}
}

mgui::Components::Scrollbar::Bar::Bar(uint16_t size, Orientation orientation) :
	Interactable("Scrollbar::Bar", 0, 0)
{
	// Save orientation
	_scrollbar.orientation = orientation;
	_scrollbar.size = size;
	
	// Set size
	SetSize(size, size);

	// Set to zero
	_dragStart = 0;
	_viewDragEnd = 0;
	_viewDragStart = 0;

	// Register callbacks
	RegisterCallback_OnSelected(std::bind(&Bar::_onSelected, this, std::placeholders::_1));
	RegisterCallback_OnDrag(std::bind(&Bar::_onDrag, this, std::placeholders::_1));
}

void mgui::Components::Scrollbar::Bar::SetViewportReference(uint16_t* totalLength, uint16_t* start, uint16_t* end)
{
	_scrollbar.viewPortStart = start;
	_scrollbar.viewPortEnd = end;
	_scrollbar.viewPortTotalLength = totalLength;
}

void mgui::Components::Scrollbar::Bar::Render(ImgRGB* layer, float timeStamp)
{
	Component::Render(layer, timeStamp);

	if (!IsVisible())
		return;

	// Get anchor
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	// Get size
	Vec2<uint16_t> size;
	GetSize(&size);
	if (_scrollbar.orientation == VERTICAL)
		size.x = _scrollbar.size;
	else
		size.y = _scrollbar.size;

	// Get bar size
	Vec2<uint16_t> barSize;
	GetBarSize(&barSize);

	// Get bar position
	Vec2<uint16_t> barAnchor;
	GetBarAnchor(&barAnchor);

	// Get design style
	DesignStyle* designStyle = GetDesignStyle();
	
	// Get universal mguiDesignStyle
	DesignStyle::ComponentShape shape = designStyle->GetComponentShape();

	// Get component colors
	ColorRGBA componentColor = designStyle->GetComponentColor(IsEnabled());
	ColorRGBA accentColor = designStyle->GetComponentAccentColor(IsEnabled(), IsHovered(), IsSelected());

	switch (shape)
	{
	case DesignStyle::ComponentShape::SQUARE:
	{
		Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, componentColor, true);
		Drawing::DrawRectangle(layer, barAnchor.x, barAnchor.y, barAnchor.x + barSize.x, barAnchor.y + barSize.y, accentColor, true);
		break;
	}

	case DesignStyle::ComponentShape::ROUNDED:
	{
		uint16_t cornerRadius = designStyle->GetFilletRadius();
		Drawing::DrawRoundedRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, cornerRadius, componentColor, true);
		Drawing::DrawRoundedRectangle(layer, barAnchor.x, barAnchor.y, barAnchor.x + barSize.x, barAnchor.y + barSize.y, cornerRadius, accentColor, true);
		break;
	}

	case DesignStyle::ComponentShape::CIRCULAR:
	{
		// TODO: Implement circular
		break;
	}
	}
}
