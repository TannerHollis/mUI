#include "Components/Checkbox/mguiCheckbox.h"

#include "Components/Checkbox/mguiCheckboxBox.h"

#include "Components/mguiTextLabel.h"

#include "Layouts/mguiLayoutGrid.h"

#include "mguiInteractable.h"

#include "mguiAnimation.h"

using namespace std;



void mgui::Components::Checkbox::Checkbox::_onChecked_checkBox(Event* e)
{
    e->component = this;
    Interactable::TriggerCallback(&_onChecked, e);
}

void mgui::Components::Checkbox::Checkbox::_onUnchecked_checkBox(Event* e)
{
    e->component = this;
    Interactable::TriggerCallback(&_onUnchecked, e);
}

void mgui::Components::Checkbox::Checkbox::_onChanged_checkBox(Event* e)
{
    e->component = this;
    Interactable::TriggerCallback(&_onChanged, e);
}

mgui::Components::Checkbox::Checkbox(uint16_t size, string label, string fontName) : Component("Checkbox", 0, 0)
{
    // Initialize components
    _checkbox = new Checkbox::Box(size);
    _label = new TextLabel(label, fontName);
    
    // Format grid layout
    Layouts::Grid* layout = new Layouts::Grid(1, 2);

    // Set component padding
    _checkbox->SetPadding(DEFAULT_CHECKBOX_PADDING, DEFAULT_CHECKBOX_PADDING);
    _label->SetPadding(DEFAULT_CHECKBOX_PADDING, DEFAULT_CHECKBOX_PADDING);

    // Add layout
    SetLayout(layout);

    // Set Components
    layout->AddComponent(_checkbox, 0, 0, Layouts::Grid::Position::CENTER);
    layout->AddComponent(_label, 0, 1, Layouts::Grid::Position::CENTER);

    // Reseat components
    Reseat();

    // Register callback redirects 
    _checkbox->RegisterCallback_OnChecked( std::bind(&Checkbox::_onChecked_checkBox, this, std::placeholders::_1) );
    _checkbox->RegisterCallback_OnUnchecked( std::bind(&Checkbox::_onUnchecked_checkBox, this, std::placeholders::_1));
    _checkbox->RegisterCallback_OnChanged( std::bind(&Checkbox::_onChanged_checkBox, this, std::placeholders::_1));
}

mgui::Components::Checkbox::~Checkbox()
{
    delete Component::GetLayout();
    delete _checkbox;
    delete _label;
}

void mgui::Components::Checkbox::Reseat()
{
    // Get checkbox size
    Vec2<uint16_t> checkBoxSize;
    _checkbox->GetSize(&checkBoxSize);

    // Only care about one side
    uint16_t size = checkBoxSize.x;

    // Get label size
    Vec2<uint16_t> labelSize;
    _label->GetSize(&labelSize);

    // Get width and height
    uint16_t width = size + 4 * DEFAULT_CHECKBOX_PADDING + labelSize.x;
    uint16_t height = size + 2 * DEFAULT_CHECKBOX_PADDING > labelSize.y ? size + 2 * DEFAULT_CHECKBOX_PADDING : labelSize.y;

    // Format grid layout size
    Layouts::Grid* layout = (Layouts::Grid*)GetLayout();
    layout->SetRow(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::FIXED, static_cast<float>(height) });
    layout->SetColumn(0, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::FIXED, static_cast<float>(size) + DEFAULT_CHECKBOX_PADDING * 2 });
    layout->SetColumn(1, Layouts::Grid::SizeStruct{ Layouts::Grid::SizeType::FIXED, static_cast<float>(labelSize.x) + DEFAULT_CHECKBOX_PADDING * 2 });

    // Set component size
    SetSize(width, height);
}

void mgui::Components::Checkbox::SetChecked(bool value)
{
    _checkbox->SetChecked(value);
}

bool mgui::Components::Checkbox::IsChecked()
{
    return _checkbox->IsChecked();
}

void mgui::Components::Checkbox::SetAnimation(Animation* animation)
{
    _checkbox->SetAnimation(animation);
}

void mgui::Components::Checkbox::SetText(string text)
{
    _label->SetText(text);
    Reseat();
}

string mgui::Components::Checkbox::GetText()
{
    return _label->GetText();
}

void mgui::Components::Checkbox::RegisterCallback_OnChecked(EventCallback function)
{
    // Keep Boxâ†’Checkbox redirect installed in the ctor; store user callback here.
    _onChecked = function;
}

void mgui::Components::Checkbox::RegisterCallback_OnUnChecked(EventCallback function)
{
    _onUnchecked = function;
}

void mgui::Components::Checkbox::RegisterCallback_OnChanged(EventCallback function)
{
    _onChanged = function;
}
