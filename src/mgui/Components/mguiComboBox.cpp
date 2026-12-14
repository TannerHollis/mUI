#include "Components/mguiComboBox.h"

#include "mguiDesignStyle.h"

#include "mguiFont.h"

#include "mguiFonts.h"

#include "mguiImg.h"

#include <algorithm>

using namespace std;



mgui::Components::ComboBox::ComboBox(
	uint16_t width,
	uint16_t closedHeight,
	const std::string& fontName,
	uint16_t itemHeight,
	uint16_t maxVisible)
	: Interactable("ComboBox", width, closedHeight)
	, _fontName(fontName)
	, _selected(-1)
	, _open(false)
	, _closedHeight(closedHeight)
	, _itemHeight(itemHeight == 0 ? 22 : itemHeight)
	, _maxVisible(maxVisible == 0 ? 5 : maxVisible)
	, _onChanged(nullptr)
{
	Interactable::RegisterCallback_OnClick([this](MouseEvent* e) { OnClickInternal(e); });
}

void mgui::Components::ComboBox::SyncSize()
{
	Vec2<uint16_t> size;
	GetSize(&size);
	if (_open)
	{
		const uint16_t drop = static_cast<uint16_t>(
			std::min<size_t>(_items.size(), static_cast<size_t>(_maxVisible)) * _itemHeight);
		SetSize(size.x, static_cast<uint16_t>(_closedHeight + drop));
	}
	else
	{
		SetSize(size.x, _closedHeight);
	}
}

int mgui::Components::ComboBox::HitDropdownIndex(Vec2<uint16_t> pos) const
{
	if (!_open)
		return -1;

	Vec2<uint16_t> anchor;
	const_cast<ComboBox*>(this)->GetGlobalPosition(&anchor);
	const uint16_t dropTop = static_cast<uint16_t>(anchor.y + _closedHeight);
	if (pos.y < dropTop)
		return -1;

	const int row = static_cast<int>((pos.y - dropTop) / _itemHeight);
	const int visible = static_cast<int>(std::min<size_t>(_items.size(), static_cast<size_t>(_maxVisible)));
	if (row < 0 || row >= visible)
		return -1;
	return row;
}

void mgui::Components::ComboBox::OnClickInternal(MouseEvent* e)
{
	e->e->component = this;
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	if (!_open)
	{
		SetOpen(true);
		return;
	}

	if (e->pos.y < anchor.y + _closedHeight)
	{
		SetOpen(false);
		return;
	}

	const int index = HitDropdownIndex(e->pos);
	if (index >= 0)
	{
		SetSelectedIndex(index, true);
		SetOpen(false);
	}
}

void mgui::Components::ComboBox::AddItem(const std::string& text)
{
	_items.push_back(text);
	if (_selected < 0 && !_items.empty())
		_selected = 0;
	SyncSize();
}

void mgui::Components::ComboBox::Clear()
{
	_items.clear();
	_selected = -1;
	_open = false;
	SyncSize();
}

size_t mgui::Components::ComboBox::GetItemCount() const
{
	return _items.size();
}

void mgui::Components::ComboBox::SetSelectedIndex(int index, bool notify)
{
	if (index < 0 || index >= static_cast<int>(_items.size()))
		return;
	if (_selected == index)
		return;
	_selected = index;
	if (notify)
	{
		Event ev{ this, GetLastTimeStamp() };
		TriggerCallback(&_onChanged, &ev);
	}
}

int mgui::Components::ComboBox::GetSelectedIndex() const
{
	return _selected;
}

std::string mgui::Components::ComboBox::GetSelectedText() const
{
	if (_selected < 0 || _selected >= static_cast<int>(_items.size()))
		return {};
	return _items[static_cast<size_t>(_selected)];
}

void mgui::Components::ComboBox::SetOpen(bool open)
{
	_open = open;
	SyncSize();
}

bool mgui::Components::ComboBox::IsOpen() const
{
	return _open;
}

void mgui::Components::ComboBox::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::ComboBox::SendEvent(MouseEvent* e)
{
	Interactable::SendEvent(e);
}

void mgui::Components::ComboBox::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA field = style->GetComponentAccentColor(IsEnabled(), IsHovered(), IsSelected() || _open);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + _closedHeight, field, true);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + _closedHeight, style->GetComponentColor(IsEnabled()), false);

	Font* font = nullptr;
	Fonts::GetFont(_fontName, &font);
	const std::string shown = GetSelectedText().empty() ? std::string("(none)") : GetSelectedText();
	if (font != nullptr)
	{
		ImgA glyph(0, 0);
		font->RenderText(shown, &glyph);
		Drawing::BlendImg(layer, &glyph, style->GetTextColor(), static_cast<uint16_t>(anchor.x + 6), static_cast<uint16_t>(anchor.y + 4));
		delete[] glyph.data;
		glyph.data = nullptr;
	}

	// Chevron
	const uint16_t cx = static_cast<uint16_t>(anchor.x + size.x - 14);
	const uint16_t cy = static_cast<uint16_t>(anchor.y + _closedHeight / 2);
	Drawing::DrawTriangle(layer, cx - 5, cy - 3, cx + 5, cy - 3, cx, cy + 4, style->GetTextColor(), true);

	if (_open)
	{
		const uint16_t dropTop = static_cast<uint16_t>(anchor.y + _closedHeight);
		Drawing::DrawRectangle(layer, anchor.x, dropTop, anchor.x + size.x, anchor.y + size.y, style->GetFGColor(IsEnabled()), true);
		Drawing::DrawRectangle(layer, anchor.x, dropTop, anchor.x + size.x, anchor.y + size.y, style->GetComponentColor(IsEnabled()), false);

		const int visible = static_cast<int>(std::min<size_t>(_items.size(), static_cast<size_t>(_maxVisible)));
		for (int i = 0; i < visible; ++i)
		{
			const uint16_t y0 = static_cast<uint16_t>(dropTop + i * _itemHeight);
			if (i == _selected)
			{
				Drawing::DrawRectangle(
					layer,
					anchor.x + 1,
					y0,
					anchor.x + size.x - 1,
					static_cast<uint16_t>(y0 + _itemHeight),
					style->GetComponentAccentColor(IsEnabled(), false, true),
					true);
			}
			if (font != nullptr)
			{
				ImgA glyph(0, 0);
				font->RenderText(_items[static_cast<size_t>(i)], &glyph);
				Drawing::BlendImg(layer, &glyph, style->GetTextColor(), static_cast<uint16_t>(anchor.x + 6), static_cast<uint16_t>(y0 + 3));
				delete[] glyph.data;
				glyph.data = nullptr;
			}
		}
	}

	Component::Render(layer, timeStamp);
}
