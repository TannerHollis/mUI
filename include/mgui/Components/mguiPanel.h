#pragma once

#include "mguiComponent.h"

#include <string>

namespace mgui
{
	namespace Components
	{
		// Bordered container that hosts a single content root via SetLayout or SetContent.
		class Panel : public Component
		{
		private:
			bool _drawBorder;
			bool _drawBackground;
			Component* _content;

		public:
			Panel(uint16_t width, uint16_t height, bool drawBorder = true, bool drawBackground = true);
			~Panel();

			void SetContent(Component* content);
			Component* GetContent() const;

			void SetDrawBorder(bool draw);
			void SetDrawBackground(bool draw);

			void Render(ImgRGB* layer, float timeStamp) override;
		};

		// Panel with an optional title drawn along the top border.
		class GroupBox : public Panel
		{
		private:
			class TextLabel* _title;
			std::string _fontName;

			void RebuildTitleLayout();

		public:
			GroupBox(uint16_t width, uint16_t height, const std::string& title, const std::string& fontName);
			~GroupBox();

			void SetTitle(const std::string& title);
			std::string GetTitle() const;

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
