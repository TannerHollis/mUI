#include "mguiLayout.h"

using namespace std;



mgui::Layout::Layout(string name) : Component(name, 0, 0)
{
	_components = vector<Component*>();
}

void mgui::Layout::FlagRecalculatePosition()
{
	Component::FlagRecalculatePosition();

	for (Component* comp : _components)
	{
		if (comp == nullptr)
			continue;

		comp->FlagRecalculatePosition();
	}
}

void mgui::Layout::AddComponent(Component *comp)
{
	_components.push_back(comp);
	comp->SetDesignStyle(GetDesignStyle());
}

void mgui::Layout::SetVisible(bool visible)
{
	Component::SetVisible(visible);
	for (Component* comp : _components)
	{
		if (comp == nullptr)
			continue;

		comp->SetVisible(visible);
	}
}

void mgui::Layout::SetEnabled(bool enabled)
{
	Component::SetEnabled(enabled);
	for (Component* comp : _components)
	{
		if (comp == nullptr)
			continue;

		comp->SetEnabled(enabled);
	}
}

void mgui::Layout::Render(ImgRGB* layer, float timeStamp)
{
	Component::Render(layer, timeStamp);

	for (Component* comp : _components)
	{
		if (comp != nullptr)
			comp->Render(layer, timeStamp);
	}
}

void mgui::Layout::SetDesignStyle(DesignStyle* style)
{
	Component::SetDesignStyle(style);

	for (Component* comp : _components)
	{
		if (comp != nullptr)
			comp->SetDesignStyle(style);
	}
}

void mgui::Layout::SendEvent(KeyboardEvent *e)
{
	// Reverse order so later/topmost children see the event first
	for (int i = static_cast<int>(_components.size()) - 1; i >= 0; --i)
	{
		Component* comp = _components[static_cast<size_t>(i)];
		if (comp == nullptr || !comp->IsVisible())
			continue;

		comp->SendEvent(e);
	}
}

void mgui::Layout::SendEvent(MouseEvent *e)
{
	for (int i = static_cast<int>(_components.size()) - 1; i >= 0; --i)
	{
		Component* comp = _components[static_cast<size_t>(i)];
		if (comp == nullptr || !comp->IsVisible())
			continue;

		comp->SendEvent(e);
	}
}
