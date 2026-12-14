#pragma once

#include "mguiInteractable.h"

#include <string>
#include <vector>

namespace mgui
{
	namespace Components
	{
		// Closed field + expandable dropdown list (draws below when open).
		class ComboBox : public Interactable
		{
		private:
			std::vector<std::string> _items;
			std::string _fontName;
			int _selected;
			bool _open;
			uint16_t _closedHeight;
			uint16_t _itemHeight;
			uint16_t _maxVisible;
			EventCallback _onChanged;

			int HitDropdownIndex(Vec2<uint16_t> pos) const;
			void SyncSize();
			void OnClickInternal(MouseEvent* e);

		public:
			ComboBox(
				uint16_t width,
				uint16_t closedHeight,
				const std::string& fontName,
				uint16_t itemHeight = 22,
				uint16_t maxVisible = 5);

			void AddItem(const std::string& text);
			void Clear();
			size_t GetItemCount() const;

			void SetSelectedIndex(int index, bool notify = true);
			int GetSelectedIndex() const;
			std::string GetSelectedText() const;

			void SetOpen(bool open);
			bool IsOpen() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
			void SendEvent(MouseEvent* e) override;
		};
	}
}
