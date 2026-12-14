#pragma once

#include "mguiInteractable.h"
#include "mguiScrollbar.h"

#define CAPPADDING 3

namespace mgui
{
	namespace Components
	{
		class Scrollbar::Cap : public Interactable
		{

		public:
			typedef enum
			{
				UP = 0,
				DOWN = 1,
				LEFT = 2,
				RIGHT = 3
			} Direction;

		private:
			void _onSelected(MouseEvent* e);

			float _selectedStartTime;

			EventCallback _onClick;
			EventCallback _onClickAndHold;

			struct
			{
				uint16_t* viewPortStart;
				uint16_t* viewPortEnd;
				uint16_t* viewPortTotalLength;
				Direction direction;
				uint16_t size;
				float clickAndHoldRate; // Pixels per second
			} _scrollbarCap;

		public:
			Cap(uint16_t size, float clickAndHoldRate, Direction direction);

			void SetViewportReference(uint16_t* totalLength, uint16_t* x0, uint16_t* x1);

			void Render(ImgRGB* layer, float timeStamp);
		};
	}
}