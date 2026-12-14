#pragma once

#include "mguiComponent.h"

namespace mgui
{
	namespace Components
	{
		class ProgressBar : public Component
		{
		private:
			float _value; // 0..1
			float _min;
			float _max;

		public:
			ProgressBar(uint16_t width, uint16_t height);

			void SetRange(float minValue, float maxValue);
			void SetValue(float value);
			float GetValue() const;
			float GetNormalized() const;

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
