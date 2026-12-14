#pragma once

#include "mguiInteractable.h"

namespace mgui
{
	namespace Components
	{
		class Slider : public Interactable
		{
		private:
			float _value; // normalized 0..1
			float _min;
			float _max;
			uint16_t _thickness;
			EventCallback _onChanged;

			void UpdateFromMouse(MouseEvent* e);
			void OnSelected(MouseEvent* e);
			void OnDrag(MouseEvent* e);

		public:
			Slider(uint16_t width, uint16_t thickness = 20);

			void SetRange(float minValue, float maxValue);
			void SetValue(float value);
			float GetValue() const;
			float GetNormalized() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
			void SendEvent(MouseEvent* e) override;
		};
	}
}
