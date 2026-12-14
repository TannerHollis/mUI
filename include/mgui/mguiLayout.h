#pragma once

#include "mguiComponent.h"

#include "events.h"

namespace mgui
{
	class Layout : public Component
	{
	protected:
		std::vector<Component*> _components;

		Layout(std::string name);

	public:
		// Flag repositioning
		void FlagRecalculatePosition();

		virtual void AddComponent(Component* comp);
		void SetVisible(bool visible);
		void SetEnabled(bool enabled);
		virtual void Render(ImgRGB* layer, float timeStamp);
		void SetDesignStyle(DesignStyle* style);

		void SendEvent(KeyboardEvent* e) override;
		void SendEvent(MouseEvent* e) override;
	};

}