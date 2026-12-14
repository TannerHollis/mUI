#pragma once

#include "mguiComponent.h"

namespace mgui
{
	namespace Components
	{
		class Scrollbar : public Component
		{
		public:
			class Cap;
			class Bar;

			typedef enum Orientation
			{
				VERTICAL = 0,
				HORIZONTAL = 1
			} Orientation;

		private:
			struct {
				Bar* bar;
				Cap* lower;
				Cap* upper;
				Orientation orientation;
				uint16_t size;
			} _scrollbar;

		public:
			// Default constructor/destructor
			Scrollbar(uint16_t size, float clickAndHoldRate, Orientation orientation);
			~Scrollbar();

			// Link viewport reference
			void SetViewportReference(uint16_t* totalLength, uint16_t* start, uint16_t* end);

			// Keep the thickness axis fixed when a parent layout uses FILL
			void SetSize(uint16_t width, uint16_t height) override;

			void Reseat();
		};
	}
}