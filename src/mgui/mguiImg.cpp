#include "mguiImg.h"

using namespace std;



float mgui::Drawing::ClampAngle(float a)
{
    a = std::fmod(a, 2 * static_cast<float>(M_PI));
    return a;
}

bool mgui::Drawing::IsAngleWithin(float a, float min, float max)
{
    a = ClampAngle(a);
    return a > ClampAngle(min) && a < ClampAngle(max);
}

bool mgui::Drawing::IsWithinTriangle(int16_t x, int16_t y, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    // Calculate the vectors from the point to the vertices
    int16_t vx0 = x - x0;
    int16_t vy0 = y - y0;
    int16_t vx1 = x - x1;
    int16_t vy1 = y - y1;
    int16_t vx2 = x - x2;
    int16_t vy2 = y - y2;

    // Calculate the cross products
    int crossProduct1 = (vx0 * (y1 - y0)) - ((x1 - x0) * vy0);
    int crossProduct2 = (vx1 * (y2 - y1)) - ((x2 - x1) * vy1);
    int crossProduct3 = (vx2 * (y0 - y2)) - ((x0 - x2) * vy2);

    // Check if the point is on the same side of all edges (or exactly on an edge)
    bool hasSameSign1 = (crossProduct1 >= 0);
    bool hasSameSign2 = (crossProduct2 >= 0);
    bool hasSameSign3 = (crossProduct3 >= 0);

    return hasSameSign1 == hasSameSign2 && hasSameSign2 == hasSameSign3;
}

mgui::ColorRGB mgui::Drawing::Blend(ColorRGB a, ColorRGB b, BlendType blendType)
{
    ColorRGBA c = Blend(ColorRGBA{ a }, ColorRGBA{ b }, blendType);
    return ColorRGB{ c.r, c.g, c.b };
}

mgui::ColorRGB mgui::Drawing::Blend(ColorRGB a, ColorRGBA b, BlendType blendType)
{
    switch (blendType)
    {
    case ALPHA:
    {
        uint16_t aN = 255 - b.a;
        return {
            static_cast<uint8_t>((a.r * aN + b.r * b.a) / 255),
            static_cast<uint8_t>((a.g * aN + b.g * b.a) / 255),
            static_cast<uint8_t>((a.b * aN + b.b * b.a) / 255),
        };
    }

    case AVERAGE:
    {
        uint16_t aN = 255 - b.a;
        return {
            static_cast<uint8_t>((a.r + b.r) / 2),
            static_cast<uint8_t>((a.g + b.g) / 2),
            static_cast<uint8_t>((a.b + b.b) / 2),
        };
    }

    case ADDITIVE_CLAMP:
    {
        return {
            static_cast<uint8_t>(std::min(a.r + b.r * b.a / 255, 255)),
            static_cast<uint8_t>(std::min(a.g + b.g * b.a / 255, 255)),
            static_cast<uint8_t>(std::min(a.b + b.b * b.a / 255, 255)),
        };
    }

    default:
    {
        return {
            0, 0, 0
        };
    }
    };
}

mgui::ColorRGBA mgui::Drawing::Blend(ColorRGBA a, ColorRGB b, BlendType blendType)
{
    return Blend(a, ColorRGBA{ b }, blendType);
}

mgui::ColorRGBA mgui::Drawing::Blend(ColorRGBA a, ColorRGBA b, BlendType blendType)
{
    switch (blendType)
    {
    case ALPHA:
    {
        float aFG = b.a / 255.0f;
        float aBG = a.a / 255.0f;

        float aOut = aFG + aBG * (1 - aFG);

        if (aOut == 0)
            return {0, 0, 0, 0};

        return {
            static_cast<uint8_t>((b.r * aFG + a.r * aBG * (1 - aFG)) / aOut),
            static_cast<uint8_t>((b.g * aFG + a.g * aBG * (1 - aFG)) / aOut),
            static_cast<uint8_t>((b.b * aFG + a.b * aBG * (1 - aFG)) / aOut),
            static_cast<uint8_t>(aOut * 255.0f)
        };
    }

    case AVERAGE:
    {
        return {
            static_cast<uint8_t>((a.r + b.r) / 2),
            static_cast<uint8_t>((a.g + b.g) / 2),
            static_cast<uint8_t>((a.b + b.b) / 2),
            static_cast<uint8_t>((a.a + b.a) / 2),
        };
    }

    case ADDITIVE_CLAMP:
    {
        return {
            static_cast<uint8_t>(std::min(a.r + b.r, 255)),
            static_cast<uint8_t>(std::min(a.g + b.g, 255)),
            static_cast<uint8_t>(std::min(a.b + b.b, 255)),
            static_cast<uint8_t>(std::min(a.a + b.a, 255)),
        };
    }

    case IGNORE_BG:
    {
        return {
            b.r,
            b.g,
            b.b, 255
        };
    }

    default:
    {
        return {
            0, 0, 0, 0
        };
    }
    };
}

void mgui::Drawing::DrawPixel(ImgRGB* bg, int16_t x, int16_t y, ColorRGBA color)
{
    if (x < 0 || y < 0 || x >= bg->size.x || y >= bg->size.y)
        return;

    *bg->get(x, y) = Blend(*bg->get(x, y), color);
}

void mgui::Drawing::DrawPixel(ImgRGBA* bg, int16_t x, int16_t y, ColorRGBA color)
{
    if (x < 0 || y < 0 || x >= bg->size.x || y >= bg->size.y)
        return;

    uint32_t n = y * bg->size.x + x;
    bg->data[n] = Blend(bg->data[n], color);
}
