#pragma once

// Add c std libraries
#include "stdint.h"
#include "stdlib.h"

// Add c++ std libraries
#include <string>
#include <cstring>
#include <vector>
#include <cmath>
#include <map>

// Defines
#define ID_START 200
#define DEBUG_DRAW 0
#define DEBUG_PRINT 1
#define BUFFER_LAYERS 2

// Define pi constants
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923f
#endif

namespace mgui
{
	// Typedefs prototypes
	typedef struct ColorRGB ColorRGB;
	typedef struct ColorRGBA ColorRGBA;
	typedef struct ColorImgA ColorImgA;
	typedef struct ColorImgRGB ColorImgRGB;
	typedef struct ColorImgRGBA ColorImgRGBA;

	// private typedefs
	template <typename T>
	struct Vec2
	{
		T x;
		T y;

		Vec2()
		{
			x = 0;
			y = 0;
		}
	};

	template <typename T>
	struct Vec3
	{
		T x;
		T y;
		T z;

		Vec3()
		{
			x = 0;
			y = 0;
			z = 0;
		}
	};

	// Single RGB color
	struct ColorRGB
	{
	public:
		uint8_t r;
		uint8_t g;
		uint8_t b;

		// Color RGB constructor
		ColorRGB(uint8_t r, uint8_t g, uint8_t b)
		{
			this->r = r;
			this->g = g;
			this->b = b;
		}

		// Default RGBA constructor
		ColorRGB() : ColorRGB(0, 0, 0) {}

		// Get unique color from id
		static ColorRGB GetUniqueColor(uint32_t n)
		{
			// Map the input to a hue value between 0 and 360
			float hue = static_cast<float>(n % 360);
			// Use full saturation and brightness for vibrancy
			float saturation = 100.0f; // Saturation at 100%
			float brightness = 100.0f; // Brightness at 100%
			// Convert HSV to RGB
			return FromHSV(hue, saturation, brightness);
		}

		static ColorRGB FromHSV(float H, float S, float V) {
			float s = S / 100.0f;
			float v = V / 100.0f;
			float C = s * v;
			float X = static_cast<float>(C * (1 - std::fabs(fmod(H / 60.0, 2) - 1)));
			float m = v - C;
			float r, g, b;
			if (H >= 0 && H < 60) {
				r = C, g = X, b = 0;
			}
			else if (H >= 60 && H < 120) {
				r = X, g = C, b = 0;
			}
			else if (H >= 120 && H < 180) {
				r = 0, g = C, b = X;
			}
			else if (H >= 180 && H < 240) {
				r = 0, g = X, b = C;
			}
			else if (H >= 240 && H < 300) {
				r = X, g = 0, b = C;
			}
			else {
				r = C, g = 0, b = X;
			}
			return { static_cast<uint8_t>((r + m) * 255),
					static_cast<uint8_t>((g + m) * 255),
					static_cast<uint8_t>((b + m) * 255) };
		}

		ColorRGB operator*(float scalar)
		{
			uint8_t _r = static_cast<uint8_t>(std::min(static_cast<int>(r * scalar), 255));
			uint8_t _g = static_cast<uint8_t>(std::min(static_cast<int>(g * scalar), 255));
			uint8_t _b = static_cast<uint8_t>(std::min(static_cast<int>(b * scalar), 255));
			return { _r, _g, _b };
		}

		ColorRGB Invert()
		{
			return {
				static_cast<uint8_t>(255 - r),
				static_cast<uint8_t>(255 - g),
				static_cast<uint8_t>(255 - b)
			};
		}
	};

	// Single RGBA Color
	struct ColorRGBA
	{
	public:
		uint8_t r;
		uint8_t g;
		uint8_t b;
		uint8_t a;

		// Color RGBA constructor
		ColorRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
		{
			this->r = r;
			this->g = g;
			this->b = b;
			this->a = a;
		}

		// RGB constructor
		ColorRGBA(uint8_t r, uint8_t g, uint8_t b) : ColorRGBA(r, g, b, 255) {}

		// mguiRGB constructor
		ColorRGBA(ColorRGB c) : ColorRGBA(c.r, c.g, c.b, 255) {}

		// Default RGBA constructor
		ColorRGBA() : ColorRGBA(0, 0, 0, 0) {}

		ColorRGBA operator*(float scalar)
		{
			uint8_t _r = static_cast<uint8_t>(std::min(static_cast<int>(r * scalar), 255));
			uint8_t _g = static_cast<uint8_t>(std::min(static_cast<int>(g * scalar), 255));
			uint8_t _b = static_cast<uint8_t>(std::min(static_cast<int>(b * scalar), 255));
			return { _r, _g, _b, a };
		}

		ColorRGBA Invert()
		{
			return {
				static_cast<uint8_t>(255 - r),
				static_cast<uint8_t>(255 - g),
				static_cast<uint8_t>(255 - b),
				a
			};
		}
	};

// Grayscale
#define GRAYSCALE(a) ColorRGB(static_cast<uint8_t>(x * 255.0f), \
 	static_cast<uint8_t>(x * 255.0f), \
  	static_cast<uint8_t>(x * 255.0f))
#define WHITE		ColorRGB(255, 255, 255) // 100%
#define GRAY_80		ColorRGB(204, 204, 204) // 80%
#define GRAY_60		ColorRGB(153, 153, 153) // 60%
#define GRAY_40		ColorRGB(102, 102, 102) // 40%
#define GRAY_20		ColorRGB(51, 51, 51)    // 20%
#define BLACK		ColorRGB(0, 0, 0)       // 0%

// Various colors
#define RED			ColorRGB(255, 0, 0)
#define GREEN		ColorRGB(0, 255, 0)
#define BLUE		ColorRGB(0, 0, 255)
#define YELLOW		ColorRGB(255, 255, 0)
#define CYAN		ColorRGB(0, 255, 255)
#define MAGENTA		ColorRGB(255, 0, 255)
#define ORANGE		ColorRGB(255, 165, 0)
#define PURPLE		ColorRGB(128, 0, 128)
#define BROWN		ColorRGB(165, 42, 42)
#define PINK		ColorRGB(255, 192, 203)
#define LIME		ColorRGB(50, 205, 50)
#define SKY_BLUE	ColorRGB(135, 206, 235)
#define NAVY_BLUE	ColorRGB(0, 0, 128)
#define OLIVE		ColorRGB(128, 128, 0)
#define MAROON		ColorRGB(128, 0, 0)
#define TEAL		ColorRGB(0, 128, 128)
#define DARK_GREEN	ColorRGB(0, 100, 0)
#define LIGHT_GREY	ColorRGB(211, 211, 211)
#define DARK_GREY	ColorRGB(169, 169, 169)
#define GOLD		ColorRGB(255, 215, 0)
#define SILVER		ColorRGB(192, 192, 192)

	// Generic Image struct
	template <typename T, uint8_t channels>
	struct ImgBase
	{
	public:
		Vec2<uint16_t> size;
		T* data;

		ImgBase(uint16_t width, uint16_t height)
		{
			allocate(width, height);
		}

		~ImgBase()
		{
			printf("%d ch. image destroyed: size(%d, %d)\n", channels, size.x, size.y);

			if (data) delete[] data;
		}

		// Get pixel at (x, y), returns pointer to the first channel of the pixel
		T* get(uint16_t x, uint16_t y)
		{
			if (x >= size.x || y >= size.y)
				return nullptr;

			return &data[(y * size.x + x)];
		}

	private:
		// Allocate memory for the image data
		void allocate(uint16_t width, uint16_t height)
		{
			size.x = width;
			size.y = height;
			data = new T[width * height]();
		}
	};

	// **Grayscale Image (1 Channel)**
	using ImgA = ImgBase<uint8_t, 1>;

	// **RGB Image (3 Channels)**
	using ImgRGB = ImgBase<ColorRGB, 3>;

	// **RGBA Image (4 Channels)**
	using ImgRGBA = ImgBase<ColorRGBA, 4>;
}