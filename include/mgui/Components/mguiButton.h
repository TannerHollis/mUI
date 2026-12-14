#pragma once

#include "mguiInteractable.h"

namespace mgui
{
	namespace Components
	{
		class TextLabel;

		class Button : public Interactable
		{
		private:
			TextLabel* _label;
			EventCallback _onClickUser;

			void OnClickInternal(MouseEvent* e);

		public:
			Button(const std::string& text, const std::string& fontName, uint16_t width, uint16_t height);
			~Button();

			void SetText(const std::string& text);
			std::string GetText();

			void RegisterCallback_OnClick(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
