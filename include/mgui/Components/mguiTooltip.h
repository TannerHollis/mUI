#pragma once

#include "mguiComponent.h"

#include <string>

namespace mgui
{
	namespace Components
	{
		// Floating tip that appears after hovering an attached target.
		// Place late in the scene tree so it observes mouse moves.
		class Tooltip : public Component
		{
		private:
			Component* _target;
			std::string _text;
			std::string _fontName;
			float _delay;
			float _hoverStart;
			bool _hovering;
			bool _showing;
			uint16_t _padding;

		public:
			Tooltip(const std::string& text, const std::string& fontName, float delaySeconds = 0.45f);

			void AttachTo(Component* target);
			Component* GetTarget() const;

			void SetText(const std::string& text);
			std::string GetText() const;

			void SetDelay(float seconds);

			void SendEvent(MouseEvent* e) override;
			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
