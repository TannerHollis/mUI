#pragma once

#include "mguiInteractable.h"

namespace mgui
{
	namespace Components
	{
		class TextField : public Interactable
		{
		private:
			std::string _text;
			std::string _fontName;
			bool _focused;
			float _caretBlinkStart;
			EventCallback _onChanged;

			void EnsureFocus(MouseEvent* e);

		public:
			TextField(uint16_t width, uint16_t height, const std::string& fontName);

			void SetText(const std::string& text);
			std::string GetText() const;

			void SetFocused(bool focused);
			bool IsFocused() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
			void SendEvent(MouseEvent* e) override;
			void SendEvent(KeyboardEvent* e) override;
		};
	}
}
