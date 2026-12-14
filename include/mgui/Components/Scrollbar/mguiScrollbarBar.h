#pragma once

#include "mguiInteractable.h"
#include "mguiScrollbar.h"

#define BARPADDING 3

namespace mgui
{
	namespace Components
	{
		class Scrollbar::Bar : public Interactable
		{

		private:
			void _onDrag(MouseEvent* e);
			void _onSelected(MouseEvent* e);

			// Drag parameters
			uint16_t _dragStart;
			uint16_t _viewDragStart;
			uint16_t _viewDragEnd;

			// Define scrollbar properties
			struct
			{
				uint16_t* viewPortStart;
				uint16_t* viewPortEnd;
				uint16_t* viewPortTotalLength;
				Orientation orientation;
				uint16_t size;
			} _scrollbar;

			void GetBarSize(Vec2<uint16_t>* size);
			void GetBarAnchor(Vec2<uint16_t>* anchor);

		public:
			// Default constructor
			Bar(uint16_t size, Orientation orientation);

			// Set viewport size, sets the bar length and size
			void SetViewportReference(uint16_t* totalLength, uint16_t* x0, uint16_t* x1);

			// Render to layer
			void Render(ImgRGB* layer, float timeStamp);
		};
	}
}