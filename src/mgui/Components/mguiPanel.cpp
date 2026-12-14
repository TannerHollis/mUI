#include "Components/mguiPanel.h"

#include "Components/mguiTextLabel.h"

#include "Layouts/mguiLayoutGrid.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::Panel::Panel(uint16_t width, uint16_t height, bool drawBorder, bool drawBackground)
	: Component("Panel", width, height)
	, _drawBorder(drawBorder)
	, _drawBackground(drawBackground)
	, _content(nullptr)
{
}

mgui::Components::Panel::~Panel()
{
	delete GetLayout();
}

void mgui::Components::Panel::SetContent(Component* content)
{
	_content = content;
	Layout* old = GetLayout();
	if (old != nullptr)
		delete old;
	SetLayout(nullptr);

	if (_content == nullptr)
		return;

	auto* layout = new Layouts::Grid(1, 1);
	layout->SetRow(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::PERCENT, 100.0f });
	layout->SetColumn(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::PERCENT, 100.0f });
	layout->AddComponent(_content, 0, 0, Layouts::Grid::Position::FILL);
	SetLayout(layout);
}

mgui::Component* mgui::Components::Panel::GetContent() const
{
	return _content;
}

void mgui::Components::Panel::SetDrawBorder(bool draw)
{
	_drawBorder = draw;
}

void mgui::Components::Panel::SetDrawBackground(bool draw)
{
	_drawBackground = draw;
}

void mgui::Components::Panel::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	if (style != nullptr)
	{
		if (_drawBackground)
		{
			ColorRGBA bg = style->GetFGColor(IsEnabled());
			Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, bg, true);
		}
		if (_drawBorder)
		{
			ColorRGBA border = style->GetComponentColor(IsEnabled());
			Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, border, false);
		}
	}

	Component::Render(layer, timeStamp);
}

mgui::Components::GroupBox::GroupBox(
	uint16_t width,
	uint16_t height,
	const std::string& title,
	const std::string& fontName)
	: Panel(width, height, true, true)
	, _title(nullptr)
	, _fontName(fontName)
{
	_title = new TextLabel(title, fontName);
	SetMargin(8, 14);
}

mgui::Components::GroupBox::~GroupBox()
{
	delete _title;
}

void mgui::Components::GroupBox::SetTitle(const std::string& title)
{
	_title->SetText(title);
}

std::string mgui::Components::GroupBox::GetTitle() const
{
	return _title->GetText();
}

void mgui::Components::GroupBox::Render(ImgRGB* layer, float timeStamp)
{
	Panel::Render(layer, timeStamp);

	if (!IsVisible() || _title == nullptr)
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);

	_title->SetDesignStyle(GetDesignStyle());
	_title->SetParent(this);
	_title->SetLocalPosition(10, -2);
	_title->FlagRecalculatePosition();
	_title->Render(layer, timeStamp);
}
