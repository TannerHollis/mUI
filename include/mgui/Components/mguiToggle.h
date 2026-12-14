#pragma once

#include "mguiInteractable.h"

namespace mgui
{
	namespace Components
	{
		// Compact on/off switch (no label).
		class Toggle : public Interactable
		{
		private:
			bool _on;
			EventCallback _onChanged;

			void OnClickInternal(MouseEvent* e);

		public:
			Toggle(uint16_t width = 44, uint16_t height = 22);

			void SetOn(bool on, bool notify = true);
			bool IsOn() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
