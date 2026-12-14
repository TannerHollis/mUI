#pragma once

#include "mguiComponent.h"

#define DEFAULT_CHECKBOX_PADDING 5

namespace mgui
{
	class Animation;

	namespace Components
	{
		class TextLabel;

		class Checkbox : public Component
		{
		public:
			class Box;

		private:
			Box* _checkbox;
			TextLabel* _label;

			void Reseat();

			EventCallback _onChecked;
			EventCallback _onUnchecked;
			EventCallback _onChanged;

			void _onChecked_checkBox(Event* e);
			void _onUnchecked_checkBox(Event* e);
			void _onChanged_checkBox(Event* e);

		public:
			Checkbox(uint16_t size, std::string label, std::string fontName);
			~Checkbox();

			void SetChecked(bool value);
			bool IsChecked();

			void SetAnimation(Animation* animation);

			void SetText(std::string text);
			std::string GetText();

			void RegisterCallback_OnChecked(EventCallback function);
			void RegisterCallback_OnUnChecked(EventCallback function);
			void RegisterCallback_OnChanged(EventCallback function);
		};
	}
}
