#pragma once

#include "mguiComponent.h"

namespace mgui
{
	class Layout;
	class DesignStyle;

	namespace Components
	{
		class Window : public Component
		{
		private:
			ImgRGB** _layers;
			uint8_t _currentLayer; // TODO: implement double buffer and flip

			// Set window size
			void SetSize(uint16_t width, uint16_t height);

		public:
			// Render
			ImgRGB* Render(float timeStamp);

			// Flip image to next layer, which WAS the current render layer 
			// TODO: Implement background rendering
			void Flip();

			// Constructors/Deconstructor
			Window(std::string name, uint16_t width, uint16_t height, mgui::DesignStyle* designStyle);
			Window(std::string name, uint16_t width, uint16_t height);
			~Window();

			// Event handling entry point
			void SendEvent(MouseEvent* e) override;
			void SendEvent(KeyboardEvent* e) override;
		};
	}
}