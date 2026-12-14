#pragma once

#include "mguiInteractable.h"
#include "mguiCheckbox.h"

#define CHECKPADDING 3

namespace mgui
{
	class Animation;

	namespace Components
	{
		class Checkbox::Box : public Interactable
		{
		private:
			bool _checked;
			Animation* _animation;
			float _animStartTime;
			bool _animating;
			bool _animToChecked;

			EventCallback _onChecked;
			EventCallback _onUnchecked;
			EventCallback _onChanged;

			void UpdateChecked(MouseEvent* e);

		public:
			Box(uint16_t size);

			void SetAnimation(Animation* animation);

			void Render(ImgRGB* layer, float timeStamp) override;

			void SetChecked(bool value);
			bool IsChecked();

			void RegisterCallback_OnChecked(EventCallback function);
			void RegisterCallback_OnUnchecked(EventCallback function);
			void RegisterCallback_OnChanged(EventCallback function);

			void SendEvent(MouseEvent* e) override;
			void SendEvent(KeyboardEvent* e) override;
		};
	}
}
