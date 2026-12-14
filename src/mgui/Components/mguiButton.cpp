#include "Components/mguiButton.h"

#include "Components/mguiTextLabel.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

#include "Layouts/mguiLayoutGrid.h"

using namespace std;



mgui::Components::Button::Button(
	const std::string& text,
	const std::string& fontName,
	uint16_t width,
	uint16_t height)
	: Interactable("Button", width, height)
	, _label(nullptr)
	, _onClickUser(nullptr)
{
	_label = new TextLabel(text, fontName);
	auto* layout = new Layouts::Grid(1, 1);
	layout->SetRow(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::PERCENT, 100.0f });
	layout->SetColumn(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::PERCENT, 100.0f });
	layout->AddComponent(_label, 0, 0, Layouts::Grid::Position::CENTER);
	SetLayout(layout);

	Interactable::RegisterCallback_OnClick([this](MouseEvent* e) { OnClickInternal(e); });
}

mgui::Components::Button::~Button()
{
	delete GetLayout();
	delete _label;
}

void mgui::Components::Button::OnClickInternal(MouseEvent* e)
{
	e->e->component = this;
	Event ev{ this, e->e->timeStamp };
	TriggerCallback(&_onClickUser, &ev);
}

void mgui::Components::Button::SetText(const std::string& text)
{
	_label->SetText(text);
}

std::string mgui::Components::Button::GetText()
{
	return _label->GetText();
}

void mgui::Components::Button::RegisterCallback_OnClick(EventCallback function)
{
	_onClickUser = function;
}

void mgui::Components::Button::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	ColorRGBA fill = style->GetComponentAccentColor(IsEnabled(), IsHovered(), IsSelected() || IsClicked());
	Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, fill, true);

	Component::Render(layer, timeStamp);
}
