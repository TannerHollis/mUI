#pragma once

#include "mguiComponent.h"

namespace mgui
{
	namespace Components
	{
		class Separator : public Component
		{
		public:
			enum Orientation
			{
				HORIZONTAL = 0,
				VERTICAL = 1
			};

		private:
			Orientation _orientation;
			uint16_t _thickness;

		public:
			Separator(Orientation orientation, uint16_t length, uint16_t thickness = 1);

			void SetThickness(uint16_t thickness);
			Orientation GetOrientation() const;

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
