#include "Components/Scrollbar/mguiScrollbarCap.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



void mgui::Components::Scrollbar::Cap::_onSelected(MouseEvent* e)
{

}

mgui::Components::Scrollbar::Cap::Cap(uint16_t size, float clickAndHoldRate, Direction direction) :
	Interactable("Scrollbar::Cap", 0, 0)
{
	// Save direction
	_scrollbarCap.direction = direction;
	_scrollbarCap.size = size;
	_scrollbarCap.clickAndHoldRate = clickAndHoldRate;

	// Set size
	SetSize(size, size);

	// Set hold time to zero
	_selectedStartTime = 0.0f;
	
	// Register callback
	RegisterCallback_OnSelected(std::bind(&Cap::_onSelected, this, std::placeholders::_1));
	
}

void mgui::Components::Scrollbar::Cap::SetViewportReference(uint16_t* totalLength, uint16_t* start, uint16_t* end)
{
	_scrollbarCap.viewPortStart = start;
	_scrollbarCap.viewPortEnd = end;
	_scrollbarCap.viewPortTotalLength = totalLength;
}

void mgui::Components::Scrollbar::Cap::Render(ImgRGB* layer, float timeStamp)
{
	Component::Render(layer, timeStamp);

	if (!IsVisible())
		return;

	// Get anchor
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	// Get component size
	Vec2<uint16_t> size;
	GetSize(&size);

	// Get center
	Vec2<uint16_t> center;
	GetCenter(&center);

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
		// Initialize all triangle points
		uint16_t x0, x1, x2;
		uint16_t y0, y1, y2;
		switch (_scrollbarCap.direction)
		{
			case UP:
			{
				x0 = anchor.x + CAPPADDING;
				x1 = anchor.x + size.x - CAPPADDING;
				x2 = center.x;
				y0 = anchor.y + size.y - CAPPADDING;
				y1 = y0;
				y2 = anchor.y + CAPPADDING;
				break;
			}

			case DOWN:
			{
				x0 = anchor.x + CAPPADDING;
				x1 = anchor.x + size.x - CAPPADDING;
				x2 = center.x;
				y0 = anchor.y + CAPPADDING;
				y1 = y0;
				y2 = anchor.y + size.y - CAPPADDING;
				break;
			}

			case LEFT:
			{
				x0 = anchor.x + size.x - CAPPADDING;
				x1 = anchor.x + size.x - CAPPADDING;
				x2 = anchor.x + CAPPADDING;
				y0 = anchor.y + CAPPADDING;
				y1 = anchor.y + size.y - CAPPADDING;
				y2 = center.y;
				break;
			}

			case RIGHT:
			{
				x0 = anchor.x + CAPPADDING;
				x1 = anchor.x + CAPPADDING;
				x2 = anchor.x + size.x - CAPPADDING;
				y0 = anchor.y + CAPPADDING;
				y1 = anchor.y + size.y - CAPPADDING;
				y2 = center.y;
				break;
			}

			default:
			{
				// Do nothing...
				break;
			}
		}

		Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, componentColor, true);
		Drawing::DrawTriangle(layer, x0, y0, x1, y1, x2, y2, accentColor, true);
		break;
	}

	case DesignStyle::ComponentShape::ROUNDED:
	{
		uint16_t cornerRadius = designStyle->GetFilletRadius();
		//
		//
		break;
	}

	case DesignStyle::ComponentShape::CIRCULAR:
	{
		// TODO: Implement circular
		break;
	}
	}
}
