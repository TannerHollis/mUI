#include "Components/mguiListBox.h"

#include "mguiDesignStyle.h"

#include "mguiFont.h"

#include "mguiFonts.h"

#include "mguiImg.h"

#include <algorithm>

using namespace std;



mgui::Components::ListBox::ListBox(uint16_t width, uint16_t height, const std::string& fontName, uint16_t itemHeight)
	: Interactable("ListBox", width, height)
	, _fontName(fontName)
	, _selected(-1)
	, _scroll(0)
	, _itemHeight(itemHeight == 0 ? 22 : itemHeight)
	, _onChanged(nullptr)
{
	Interactable::RegisterCallback_OnClick([this](MouseEvent* e) { OnClickInternal(e); });
}

int mgui::Components::ListBox::VisibleCount() const
{
	Vec2<uint16_t> size;
	const_cast<ListBox*>(this)->GetSize(&size);
	return std::max(1, static_cast<int>(size.y / _itemHeight));
}

void mgui::Components::ListBox::ClampScroll()
{
	const int maxScroll = std::max(0, static_cast<int>(_items.size()) - VisibleCount());
	_scroll = std::clamp(_scroll, 0, maxScroll);
}

int mgui::Components::ListBox::HitIndex(Vec2<uint16_t> pos) const
{
	Vec2<uint16_t> anchor;
	const_cast<ListBox*>(this)->GetGlobalPosition(&anchor);
	if (pos.y < anchor.y)
		return -1;
	const int row = static_cast<int>((pos.y - anchor.y) / _itemHeight);
	const int index = _scroll + row;
	if (index < 0 || index >= static_cast<int>(_items.size()))
		return -1;
	if (row >= VisibleCount())
		return -1;
	return index;
}

void mgui::Components::ListBox::OnClickInternal(MouseEvent* e)
{
	e->e->component = this;
	const int index = HitIndex(e->pos);
	if (index >= 0)
		SetSelectedIndex(index, true);
}

void mgui::Components::ListBox::AddItem(const std::string& text)
{
	_items.push_back(text);
	if (_selected < 0 && !_items.empty())
		_selected = 0;
	ClampScroll();
}

void mgui::Components::ListBox::Clear()
{
	_items.clear();
	_selected = -1;
	_scroll = 0;
}

size_t mgui::Components::ListBox::GetItemCount() const
{
	return _items.size();
}

void mgui::Components::ListBox::SetSelectedIndex(int index, bool notify)
{
	if (index < 0 || index >= static_cast<int>(_items.size()))
		return;
	if (_selected == index)
		return;
	_selected = index;
	if (_selected < _scroll)
		_scroll = _selected;
	if (_selected >= _scroll + VisibleCount())
		_scroll = _selected - VisibleCount() + 1;
	ClampScroll();
	if (notify)
	{
		Event ev{ this, GetLastTimeStamp() };
		TriggerCallback(&_onChanged, &ev);
	}
}

int mgui::Components::ListBox::GetSelectedIndex() const
{
	return _selected;
}

std::string mgui::Components::ListBox::GetSelectedText() const
{
	if (_selected < 0 || _selected >= static_cast<int>(_items.size()))
		return {};
	return _items[static_cast<size_t>(_selected)];
}

void mgui::Components::ListBox::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::ListBox::SendEvent(MouseEvent* e)
{
	if (IsWithin(e->pos) && e->buttons.scroll != 0)
	{
		_scroll -= e->buttons.scroll > 0 ? 1 : -1;
		ClampScroll();
	}
	Interactable::SendEvent(e);
}

void mgui::Components::ListBox::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, style->GetFGColor(IsEnabled()), true);
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, style->GetComponentColor(IsEnabled()), false);

	Font* font = nullptr;
	Fonts::GetFont(_fontName, &font);

	const int visible = VisibleCount();
	for (int row = 0; row < visible; ++row)
	{
		const int index = _scroll + row;
		if (index >= static_cast<int>(_items.size()))
			break;

		const uint16_t y0 = static_cast<uint16_t>(anchor.y + row * _itemHeight);
		const uint16_t y1 = static_cast<uint16_t>(std::min<uint16_t>(y0 + _itemHeight, anchor.y + size.y));
		if (index == _selected)
		{
			Drawing::DrawRectangle(
				layer,
				anchor.x + 1,
				y0,
				anchor.x + size.x - 1,
				y1,
				style->GetComponentAccentColor(IsEnabled(), false, true),
				true);
		}

		if (font != nullptr)
		{
			ImgA glyph(0, 0);
			font->RenderText(_items[static_cast<size_t>(index)], &glyph);
			Drawing::BlendImg(
				layer,
				&glyph,
				style->GetTextColor(),
				static_cast<uint16_t>(anchor.x + 6),
				static_cast<uint16_t>(y0 + 3));
			delete[] glyph.data;
			glyph.data = nullptr;
		}
	}

	Component::Render(layer, timeStamp);
}
