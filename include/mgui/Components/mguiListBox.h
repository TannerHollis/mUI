#pragma once

#include "mguiInteractable.h"

#include <string>
#include <vector>

namespace mgui
{
	namespace Components
	{
		class ListBox : public Interactable
		{
		private:
			std::vector<std::string> _items;
			std::string _fontName;
			int _selected;
			int _scroll;
			uint16_t _itemHeight;
			EventCallback _onChanged;

			int HitIndex(Vec2<uint16_t> pos) const;
			int VisibleCount() const;
			void ClampScroll();
			void OnClickInternal(MouseEvent* e);

		public:
			ListBox(uint16_t width, uint16_t height, const std::string& fontName, uint16_t itemHeight = 22);

			void AddItem(const std::string& text);
			void Clear();
			size_t GetItemCount() const;

			void SetSelectedIndex(int index, bool notify = true);
			int GetSelectedIndex() const;
			std::string GetSelectedText() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
			void SendEvent(MouseEvent* e) override;
		};
	}
}
