#include "Components/mguiRadio.h"

#include "Components/mguiTextLabel.h"

#include "Layouts/mguiLayoutGrid.h"

#include "mguiDesignStyle.h"

#include "mguiImg.h"

using namespace std;



mgui::Components::RadioButton::RadioButton(uint16_t boxSize, const std::string& label, const std::string& fontName)
	: Interactable("RadioButton", 0, 0)
	, _label(nullptr)
	, _group(nullptr)
	, _checked(false)
	, _boxSize(boxSize)
	, _onChanged(nullptr)
{
	_label = new TextLabel(label, fontName);
	Reseat();
	Interactable::RegisterCallback_OnClick([this](MouseEvent* e) { OnClickInternal(e); });
}

mgui::Components::RadioButton::~RadioButton()
{
	delete _label;
}

void mgui::Components::RadioButton::Reseat()
{
	Vec2<uint16_t> labelSize;
	_label->GetSize(&labelSize);
	const uint16_t height = std::max<uint16_t>(_boxSize, labelSize.y);
	const uint16_t width = static_cast<uint16_t>(_boxSize + 8 + labelSize.x);
	SetSize(width, height);
}

void mgui::Components::RadioButton::OnClickInternal(MouseEvent* e)
{
	e->e->component = this;
	if (_group != nullptr)
		_group->Select(this, true);
	else
		SetChecked(true, true);
}

void mgui::Components::RadioButton::SetGroup(RadioGroup* group)
{
	_group = group;
}

mgui::Components::RadioGroup* mgui::Components::RadioButton::GetGroup() const
{
	return _group;
}

void mgui::Components::RadioButton::SetChecked(bool checked, bool notify)
{
	if (_checked == checked)
		return;
	_checked = checked;
	if (notify)
	{
		Event ev{ this, GetLastTimeStamp() };
		TriggerCallback(&_onChanged, &ev);
	}
}

bool mgui::Components::RadioButton::IsChecked() const
{
	return _checked;
}

void mgui::Components::RadioButton::SetText(const std::string& text)
{
	_label->SetText(text);
	Reseat();
}

std::string mgui::Components::RadioButton::GetText() const
{
	return _label->GetText();
}

void mgui::Components::RadioButton::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}

void mgui::Components::RadioButton::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	DesignStyle* style = GetDesignStyle();
	const uint16_t cx = static_cast<uint16_t>(anchor.x + _boxSize / 2);
	const uint16_t cy = static_cast<uint16_t>(anchor.y + size.y / 2);
	const float r = static_cast<float>(_boxSize / 2);

	ColorRGBA ring = style->GetComponentColor(IsEnabled());
	Drawing::DrawCircle(layer, cx, cy, r, ring, false);

	if (_checked)
	{
		ColorRGBA fill = style->GetComponentAccentColor(IsEnabled(), IsHovered(), true);
		Drawing::DrawCircle(layer, cx, cy, r * 0.55f, fill, true);
	}

	_label->SetDesignStyle(style);
	_label->SetParent(this);
	_label->SetLocalPosition(static_cast<int16_t>(_boxSize + 6), static_cast<int16_t>((size.y - _label->GetText().empty() ? 0 : 0)));
	Vec2<uint16_t> labelSize;
	_label->GetSize(&labelSize);
	_label->SetLocalPosition(static_cast<int16_t>(_boxSize + 6), static_cast<int16_t>((size.y - labelSize.y) / 2));
	_label->FlagRecalculatePosition();
	_label->Render(layer, timeStamp);

	Component::Render(layer, timeStamp);
}

mgui::Components::RadioGroup::RadioGroup(const std::string& fontName, uint16_t boxSize)
	: Component("RadioGroup", 0, 0)
	, _fontName(fontName)
	, _boxSize(boxSize)
	, _selected(-1)
	, _onChanged(nullptr)
{
}

mgui::Components::RadioGroup::~RadioGroup()
{
	delete GetLayout();
	for (RadioButton* b : _buttons)
		delete b;
}

void mgui::Components::RadioGroup::RebuildLayout()
{
	Layout* old = GetLayout();
	if (old != nullptr)
		delete old;
	SetLayout(nullptr);

	const uint8_t n = static_cast<uint8_t>(_buttons.size());
	if (n == 0)
	{
		SetSize(0, 0);
		return;
	}

	auto* layout = new Layouts::Grid(n, 1);
	uint16_t maxW = 0;
	uint16_t totalH = 0;
	for (uint8_t i = 0; i < n; ++i)
	{
		Vec2<uint16_t> s;
		_buttons[i]->GetSize(&s);
		maxW = std::max(maxW, s.x);
		totalH = static_cast<uint16_t>(totalH + s.y + 4);
		layout->SetRow(i, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::FIXED, static_cast<float>(s.y + 4) });
	}
	layout->SetColumn(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::FIXED, static_cast<float>(maxW) });
	for (uint8_t i = 0; i < n; ++i)
		layout->AddComponent(_buttons[i], i, 0, Layouts::Grid::Position::LEFT);

	SetLayout(layout);
	SetSize(maxW, totalH);
}

void mgui::Components::RadioGroup::NotifyChanged()
{
	Event ev{ this, GetLastTimeStamp() };
	Interactable::TriggerCallback(&_onChanged, &ev);
}

mgui::Components::RadioButton* mgui::Components::RadioGroup::AddOption(const std::string& label)
{
	auto* button = new RadioButton(_boxSize, label, _fontName);
	button->SetGroup(this);
	_buttons.push_back(button);
	if (_selected < 0)
		Select(0, false);
	RebuildLayout();
	return button;
}

void mgui::Components::RadioGroup::Clear()
{
	Layout* old = GetLayout();
	if (old != nullptr)
		delete old;
	SetLayout(nullptr);
	for (RadioButton* b : _buttons)
		delete b;
	_buttons.clear();
	_selected = -1;
	SetSize(0, 0);
}

void mgui::Components::RadioGroup::Select(int index, bool notify)
{
	if (index < 0 || index >= static_cast<int>(_buttons.size()))
		return;
	Select(_buttons[static_cast<size_t>(index)], notify);
}

void mgui::Components::RadioGroup::Select(RadioButton* button, bool notify)
{
	int index = -1;
	for (size_t i = 0; i < _buttons.size(); ++i)
	{
		const bool match = _buttons[i] == button;
		_buttons[i]->SetChecked(match, false);
		if (match)
			index = static_cast<int>(i);
	}
	if (index < 0)
		return;
	const bool changed = _selected != index;
	_selected = index;
	if (notify && changed)
		NotifyChanged();
}

int mgui::Components::RadioGroup::GetSelectedIndex() const
{
	return _selected;
}

mgui::Components::RadioButton* mgui::Components::RadioGroup::GetSelected() const
{
	if (_selected < 0 || _selected >= static_cast<int>(_buttons.size()))
		return nullptr;
	return _buttons[static_cast<size_t>(_selected)];
}

void mgui::Components::RadioGroup::RegisterCallback_OnChanged(EventCallback function)
{
	_onChanged = function;
}
