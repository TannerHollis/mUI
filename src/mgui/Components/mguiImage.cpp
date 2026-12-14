#include "Components/mguiImage.h"

#include "mguiImg.h"

#include "mguiImgs.h"

using namespace std;



mgui::Components::Image::Image(const std::string& imageName, bool stretch)
	: Component("Image", 32, 32)
	, _imageName(imageName)
	, _stretch(stretch)
{
	ImgRGBA* img = Imgs::GetImage(_imageName);
	if (img != nullptr)
		SetSize(img->size.x, img->size.y);
}

mgui::Components::Image::Image(const std::string& filePath, const std::string& imageName, bool stretch)
	: Component("Image", 32, 32)
	, _imageName(imageName)
	, _stretch(stretch)
{
	Imgs::AddImage(filePath, imageName);
	ImgRGBA* img = Imgs::GetImage(_imageName);
	if (img != nullptr)
		SetSize(img->size.x, img->size.y);
}

void mgui::Components::Image::SetImage(const std::string& imageName)
{
	_imageName = imageName;
	ImgRGBA* img = Imgs::GetImage(_imageName);
	if (img != nullptr && !_stretch)
		SetSize(img->size.x, img->size.y);
}

std::string mgui::Components::Image::GetImageName() const
{
	return _imageName;
}

void mgui::Components::Image::SetStretch(bool stretch)
{
	_stretch = stretch;
}

bool mgui::Components::Image::IsStretch() const
{
	return _stretch;
}

void mgui::Components::Image::Render(ImgRGB* layer, float timeStamp)
{
	if (!IsVisible())
		return;

	ImgRGBA* img = Imgs::GetImage(_imageName);
	Vec2<uint16_t> anchor;
	GetGlobalPosition(&anchor);
	Vec2<uint16_t> size;
	GetSize(&size);

	if (img == nullptr)
	{
		Drawing::DrawRectangle(layer, anchor.x, anchor.y, anchor.x + size.x, anchor.y + size.y, ColorRGBA(200, 80, 80), false);
		Component::Render(layer, timeStamp);
		return;
	}

	if (!_stretch || (img->size.x == size.x && img->size.y == size.y))
	{
		Drawing::BlendImg(layer, img, static_cast<int16_t>(anchor.x), static_cast<int16_t>(anchor.y));
	}
	else
	{
		for (uint16_t y = 0; y < size.y; ++y)
		{
			const uint16_t sy = static_cast<uint16_t>((static_cast<uint32_t>(y) * img->size.y) / size.y);
			for (uint16_t x = 0; x < size.x; ++x)
			{
				const uint16_t sx = static_cast<uint16_t>((static_cast<uint32_t>(x) * img->size.x) / size.x);
				ColorRGBA* src = img->get(sx, sy);
				if (src == nullptr)
					continue;
				Drawing::DrawPixel(layer, static_cast<int16_t>(anchor.x + x), static_cast<int16_t>(anchor.y + y), *src);
			}
		}
	}

	Component::Render(layer, timeStamp);
}
