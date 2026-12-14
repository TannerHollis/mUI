#include "Layouts/mguiLayoutScrollable.h"

#include "Layouts/mguiLayoutGrid.h"

using namespace std;



namespace mgui::Layouts
{
	class Scrollable::ContentSlot : public Component
	{
	public:
		Component* child = nullptr;

		ContentSlot() : Component("ScrollableContentSlot", 0, 0) {}

		void Render(ImgRGB* layer, float timeStamp) override
		{
			Component::Render(layer, timeStamp);
			if (child == nullptr || !child->IsVisible())
				return;

			Vec2<uint16_t> slotPos, slotSize, contentPos, contentSize;
			GetGlobalPosition(&slotPos);
			GetSize(&slotSize);
			child->GetGlobalPosition(&contentPos);
			child->GetSize(&contentSize);

			const bool outside =
				static_cast<int>(contentPos.y) + contentSize.y <= static_cast<int>(slotPos.y)
				|| contentPos.y >= slotPos.y + slotSize.y
				|| static_cast<int>(contentPos.x) + contentSize.x <= static_cast<int>(slotPos.x)
				|| contentPos.x >= slotPos.x + slotSize.x;
			if (outside)
				return;

			child->Render(layer, timeStamp);
		}

		void SendEvent(MouseEvent* e) override
		{
			if (child != nullptr)
				child->SendEvent(e);
		}

		void SendEvent(KeyboardEvent* e) override
		{
			if (child != nullptr)
				child->SendEvent(e);
		}

		void SetDesignStyle(DesignStyle* style) override
		{
			Component::SetDesignStyle(style);
			if (child != nullptr)
				child->SetDesignStyle(style);
		}
	};
}

mgui::Layouts::Scrollable::Scrollable(uint16_t scrollbarThickness)
	: Layout("LayoutScrollable")
	, _scrollbar(nullptr)
	, _contentSlot(nullptr)
	, _content(nullptr)
	, _scrollbarThickness(scrollbarThickness)
	, _viewTotal(1)
	, _viewStart(0)
	, _viewEnd(1)
{
	_scrollbar = new Components::Scrollbar(
		scrollbarThickness,
		40.0f,
		Components::Scrollbar::Orientation::VERTICAL);
	_contentSlot = new ContentSlot();

	auto* layout = new Grid(1, 2);
	layout->SetRow(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100.0f });
	layout->SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100.0f });
	layout->SetColumn(1, Grid::SizeStruct{ Grid::SizeType::FIXED, static_cast<float>(scrollbarThickness) });
	layout->AddComponent(_contentSlot, 0, 0, Grid::Position::FILL);
	layout->AddComponent(_scrollbar, 0, 1, Grid::Position::FILL);
	SetLayout(layout);

	_scrollbar->SetViewportReference(&_viewTotal, &_viewStart, &_viewEnd);
}

mgui::Layouts::Scrollable::~Scrollable()
{
	delete GetLayout();
	delete _contentSlot;
	delete _scrollbar;
}

void mgui::Layouts::Scrollable::SetContent(Component* content)
{
	_content = content;
	_contentSlot->child = content;
	if (_content == nullptr)
		return;

	_content->SetParent(_contentSlot);
	_content->SetDesignStyle(GetDesignStyle());
	SyncViewport();
	ApplyContentOffset();
}

void mgui::Layouts::Scrollable::SetContentSize(uint16_t width, uint16_t height)
{
	_viewTotal = height == 0 ? 1 : height;
	if (_content != nullptr)
		_content->SetSize(width, height);

	SyncViewport();
	ApplyContentOffset();
	_scrollbar->SetViewportReference(&_viewTotal, &_viewStart, &_viewEnd);
}

void mgui::Layouts::Scrollable::SyncViewport()
{
	Vec2<uint16_t> hostSize;
	_contentSlot->GetSize(&hostSize);

	const uint16_t viewH = hostSize.y > 0 ? hostSize.y : 1;
	if (_viewTotal < viewH)
		_viewTotal = viewH;

	if (_viewStart + viewH > _viewTotal)
		_viewStart = _viewTotal > viewH ? static_cast<uint16_t>(_viewTotal - viewH) : 0;

	_viewEnd = static_cast<uint16_t>(_viewStart + viewH);
	if (_viewEnd > _viewTotal)
		_viewEnd = _viewTotal;
}

void mgui::Layouts::Scrollable::ApplyContentOffset()
{
	if (_content == nullptr)
		return;

	_content->SetLocalPosition(0, -static_cast<int16_t>(_viewStart));
	_content->FlagNeedsRepositioning();
}

void mgui::Layouts::Scrollable::SetSize(uint16_t width, uint16_t height)
{
	Component::SetSize(width, height);
	SyncViewport();
	ApplyContentOffset();
	_scrollbar->SetViewportReference(&_viewTotal, &_viewStart, &_viewEnd);
}

void mgui::Layouts::Scrollable::SetDesignStyle(DesignStyle* style)
{
	Layout::SetDesignStyle(style);
	if (_content != nullptr)
		_content->SetDesignStyle(style);
	if (_contentSlot != nullptr)
		_contentSlot->SetDesignStyle(style);
	if (_scrollbar != nullptr)
		_scrollbar->SetDesignStyle(style);
}

void mgui::Layouts::Scrollable::Render(ImgRGB* layer, float timeStamp)
{
	SyncViewport();
	ApplyContentOffset();
	Layout::Render(layer, timeStamp);
}

void mgui::Layouts::Scrollable::SendEvent(MouseEvent* e)
{
	SyncViewport();
	ApplyContentOffset();
	Component::SendEvent(e); // forward into inner layout (content + scrollbar)
}

void mgui::Layouts::Scrollable::SendEvent(KeyboardEvent* e)
{
	Component::SendEvent(e);
}
