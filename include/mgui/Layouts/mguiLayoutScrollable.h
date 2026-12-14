#pragma once

#include "mguiLayout.h"
#include "Components/Scrollbar/mguiScrollbar.h"

namespace mgui
{
	namespace Layouts
	{
		// Viewport + vertical scrollbar. Content is offset by -viewportStart on Y.
		class Scrollable : public Layout
		{
		private:
			class ContentSlot;

			Components::Scrollbar* _scrollbar;
			ContentSlot* _contentSlot;
			Component* _content;
			uint16_t _scrollbarThickness;

			uint16_t _viewTotal;
			uint16_t _viewStart;
			uint16_t _viewEnd;

			void SyncViewport();
			void ApplyContentOffset();

		public:
			explicit Scrollable(uint16_t scrollbarThickness);
			~Scrollable();

			void SetContent(Component* content);
			void SetContentSize(uint16_t width, uint16_t height);

			void SetSize(uint16_t width, uint16_t height) override;
			void SetDesignStyle(DesignStyle* style) override;
			void Render(ImgRGB* layer, float timeStamp) override;
			void SendEvent(MouseEvent* e) override;
			void SendEvent(KeyboardEvent* e) override;
		};
	}
}
