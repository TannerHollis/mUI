#pragma once

#include "mguiComponent.h"

namespace mgui
{
	class Font;

	namespace Components
	{
		class TextLabel : public Component
		{
		private:
			std::string _text;
			std::string _fontName;
			Font* _font;
			ImgA _img;

		public:
			TextLabel(std::string text, std::string fontName);
			void SetFont(std::string fontName);

			// Text
			void SetText(std::string text);
			std::string GetText();

			void Render(ImgRGB* layer, float timeStamp);
		};
	}
}