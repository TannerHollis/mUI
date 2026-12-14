#include "mguiWindow.h"


#include "mguiImg.h"

#include "mguiDesignStyle.h"

using namespace std;



void mgui::Components::Window::SetSize(uint16_t width, uint16_t height)
{
    Component::SetSize(width, height);

    // Initialize layers
    _layers = new ImgRGB*[BUFFER_LAYERS];
    _currentLayer = 0;

    for (uint8_t i = 0; i < BUFFER_LAYERS; i++) {
        _layers[i] = new ImgRGB(width, height);
    }
}

mgui::Components::Window::~Window()
{
    if (_layers) {
        for (uint8_t i = 0; i < BUFFER_LAYERS; i++) {
            if(_layers[i])
                delete _layers[i];  // Properly delete each ImgRGB object
        }
        delete[] _layers;  // Then delete the array of pointers
    }
}

mgui::ImgRGB* mgui::Components::Window::Render(float timeStamp)
{
	// Get active layer
	ImgRGB* layer = _layers[(_currentLayer + 1) % BUFFER_LAYERS];

	// Fill Background with default color
	mgui::Drawing::Set(layer, 0, 0, layer->size.x, layer->size.y, GetDesignStyle()->GetBGColor());

	// Render all components through recursion
	Component::Render(layer, timeStamp);
	return layer;
}

void mgui::Components::Window::Flip()
{
	_currentLayer = (_currentLayer + 1) % BUFFER_LAYERS;
}

mgui::Components::Window::Window(string name, uint16_t width, uint16_t height, DesignStyle* designStyle) : Component(name, width, height)
{
	SetSize(width, height);

	SetDesignStyle(designStyle);
}

mgui::Components::Window::Window(string name, uint16_t width, uint16_t height) : Window(name, width, height, new DesignStyle()) { }

void mgui::Components::Window::SendEvent(MouseEvent *e)
{
	Component::SendEvent(e);
}

void mgui::Components::Window::SendEvent(KeyboardEvent *e)
{
	Component::SendEvent(e);
}
