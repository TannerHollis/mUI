#pragma once

#include "common.h"

#include <algorithm>

#define ARC_LINE_DISTANCE 2.0f // Pixels / radius
#define CIRCLE_LINE_DISTANCE 4.0f // Pixels / radius

namespace mgui
{
    // Common blend functions
    namespace Drawing
    {
        typedef enum BlendType
        {
            ALPHA = 0,
            AVERAGE = 1,
            ADDITIVE_CLAMP = 2,
            IGNORE_BG = 3
        } BlendType;

        float ClampAngle(float a);
        bool IsAngleWithin(float a, float min, float max);
        bool IsWithinTriangle(int16_t x, int16_t y, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

        ColorRGB Blend(ColorRGB a, ColorRGB b, BlendType blendType = ALPHA);
        ColorRGB Blend(ColorRGB a, ColorRGBA b, BlendType blendType = ALPHA);
        ColorRGBA Blend(ColorRGBA a, ColorRGB b, BlendType blendType = ALPHA);
        ColorRGBA Blend(ColorRGBA a, ColorRGBA b, BlendType blendType = ALPHA);

        void DrawPixel(ImgRGB* bg, int16_t x, int16_t y, ColorRGBA color);
        void DrawPixel(ImgRGBA* bg, int16_t x, int16_t y, ColorRGBA color);

        // Forward declarations for C++20 two-phase lookup inside later templates
        template<typename _bgType, typename _colorType>
        void Fill(_bgType* bg, int16_t x, int16_t y, uint16_t width, uint16_t height, _colorType color);

        template<typename _bgType, typename _colorType>
        void DrawSlice(_bgType* bg, uint16_t x, uint16_t y, float r, float angleStart, float angleStop, _colorType color);

        template<typename _bgType, typename _colorType>
        void DrawRectangle(_bgType* bg, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, _colorType color, bool fill);

        template<typename _bgType, typename _colorType>
        void DrawLine(_bgType* bg, int16_t x0, int16_t y0, int16_t x1, int16_t y1, _colorType color);

        template<typename _bgType, typename _colorType>
        void DrawArc(_bgType* bg, uint16_t x, uint16_t y, float r, float angleStart, float angleStop, _colorType color);

        // ------------------------------- TEMPLATED FUNCTIONS ------------------------------------------- //
        /*
        *   Since I have no idea how to achieve this in an easier way, I have gone the route of messing around
        * with templated functions... I have two types of images, RGB and RGB+A. Each of which should be
        * able to support any type of Blend function.
        *   This makes a total combination of nImgTypes*nColorTypes = shit ton overloads for each function I
        * wanted to implement...
        *  Tedious right? Fuck it.
        *
        */

        template<typename _bgType, typename _fgType>
        void BlendImg(_bgType* bg, _fgType* fg, int16_t x, int16_t y)
        {
            // Get min
            int16_t minX = std::max(x, (int16_t)0);
            int16_t minY = std::max(y, (int16_t)0);

            // Get max
            int16_t maxX = std::min((int16_t)(x + fg->size.x), (int16_t)fg->size.x);
            int16_t maxY = std::min((int16_t)(y + fg->size.y), (int16_t)fg->size.y);

            // Check that image has any pixels to be blended onto the bg
            if (maxX < minX || maxY < minY)
                return;

            // Iterate through all pixels
            for (uint16_t j = minY; j < maxY; j++)
            {
                for (uint16_t i = minX; i < maxX; i++)
                {
                    // Get src indicies
                    uint32_t nDst = j * bg->size.x + i;
                    uint32_t nSrc = (j - minY) * fg->size.x + (i - minX);

                    // Blend colors
                    bg->data[nDst] = Blend(bg->data[nDst], fg->data[nSrc]);
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void BlendImg(_bgType* bg, ImgA* fg, _colorType color, uint16_t x, uint16_t y)
        {
            // Define color
            ColorRGBA colorOut = ColorRGBA{ color };

            // Get min
            uint16_t minX = std::max(static_cast<uint16_t>(0), x);
            uint16_t minY = std::max(static_cast<uint16_t>(0), y);

            // Get max
            uint16_t maxX = std::min(static_cast<uint16_t>(fg->size.x + x), bg->size.x);
            uint16_t maxY = std::min(static_cast<uint16_t>(fg->size.y + y), bg->size.y);

            // Check that image has any pixels to be blended onto the bg
            if (maxX < minX || maxY < minY)
                return;

            // Iterate through all pixels
            for (uint16_t j = minY; j < maxY; j++)
            {
                for (uint16_t i = minX; i < maxX; i++)
                {
                    // Get src indicies
                    uint32_t nDst = j * bg->size.x + i;
                    uint32_t nSrc = (j - minY) * fg->size.x + (i - minX);

                    // Define alpha channel
                    colorOut.a = fg->data[nSrc];

                    // Blend colors
                    bg->data[nDst] = Blend(bg->data[nDst], colorOut);
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawLine(_bgType* bg, int16_t x0, int16_t y0, int16_t x1, int16_t y1, _colorType color)
        {
            int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
            int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
            int err = dx + dy, e2;

            while (true)
            {
                DrawPixel(bg, x0, y0, color);

                if (x0 == x1 && y0 == y1) break;
                e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawRectangle(_bgType* bg, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, _colorType color, bool fill)
        {
            if (!fill)
            {
                DrawLine(bg, x0, y0, x1, y0, color);
                DrawLine(bg, x0, y0, x0, y1, color);
                DrawLine(bg, x1, y0, x1, y1, color);
                DrawLine(bg, x0, y1, x1, y1, color);
            }
            else
            {
                uint16_t _x0 = std::min(x0, x1);
                uint16_t _x1 = std::max(x0, x1);
                uint16_t _y0 = std::min(y0, y1);
                uint16_t _y1 = std::max(y0, y1);
                uint16_t width = (_x1 - _x0);
                uint16_t height = (_y1 - _y0);
                Fill(bg, _x0, _y0, width, height, color);
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawArc(_bgType* bg, uint16_t x, uint16_t y, float r, float angleStart, float angleStop, _colorType color)
        {
            float angle0 = std::min(angleStart, angleStop);
            float angle1 = std::max(angleStart, angleStop);
            float angleTotal = angle1 - angle0;
            float arcLength = angleTotal * r; // TODO: verify this calculation, doesn't seem right
            float nSegments = arcLength / ARC_LINE_DISTANCE;
            float angleInc = angleTotal / nSegments;
            for (float i = angle0; i < angle1; i += angleInc)
            {
                // Get points for arc
                int16_t dx0 = static_cast<uint16_t>(r * std::cos(i));
                int16_t dy0 = -static_cast<uint16_t>(r * std::sin(i));
                int16_t dx1 = static_cast<uint16_t>(r * std::cos(i + angleInc));
                int16_t dy1 = -static_cast<uint16_t>(r * std::sin(i + angleInc));
                DrawLine(bg, x + dx0, y + dy0, x + dx1, y + dy1, color);
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawRoundedRectangle(_bgType* bg, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, float r, _colorType color, bool fill)
        {
            uint16_t _r = static_cast<uint16_t>(r); // For use with common instructions

            if (!fill)
            {
                // Draw top line
                DrawLine(bg, x0 + _r, y0, x1 - _r, y0, color);
                // Draw right line
                DrawLine(bg, x1, y0 + _r, x1, y1 - _r, color);
                // Draw bottom line
                DrawLine(bg, x0 + _r, y1, x1 - _r, y1, color);
                // Draw left line
                DrawLine(bg, x0, y0 + _r, x0, y1 - _r, color);

                // Draw top-left corner
                DrawArc(bg, x0 + _r, y0 + _r, r, M_PI_2, M_PI, color);
                // Draw top-right corner
                DrawArc(bg, x1 - _r, y0 + _r, r, 0, M_PI_2, color);
                // Draw bottom-right corner
                DrawArc(bg, x1 - _r, y1 - _r, r, -M_PI_2, 0, color);
                // Draw bottom-left corner
                DrawArc(bg, x0 + _r, y1 - _r, r, -M_PI, -M_PI_2, color);
            }
            else
            {
                // Draw top rectangle
                DrawRectangle(bg, x0 + _r, y0, x1 - _r, y0 + _r, color, true);
                // Draw bottom rectangle
                DrawRectangle(bg, x0 + _r, y1 - _r, x1 - _r, y1, color, true);
                // Draw middle rectangle
                DrawRectangle(bg, x0, y0 + _r, x1, y1 - _r, color, true);

                // Draw top-left corner
                DrawSlice(bg, x0 + _r, y0 + _r, r, M_PI_2, M_PI, color);
                // Draw top-right corner
                DrawSlice(bg, x1 - _r - 1, y0 + _r, r, 0, M_PI_2, color);
                // Draw bottom-right corner
                DrawSlice(bg, x1 - _r - 1, y1 - _r - 1, r, -M_PI_2, 0, color);
                // Draw bottom-left corner
                DrawSlice(bg, x0 + _r, y1 - _r - 1, r, -M_PI, -M_PI_2, color);
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawCircle(_bgType* bg, uint16_t x, uint16_t y, float r, _colorType color, bool fill)
        {
            if (!fill)
            {
                float nSegments = (M_PI * r * 2.0f) / CIRCLE_LINE_DISTANCE;
                float angleInc = 2.0f * M_PI / nSegments;
                for (float i = 0; i < M_PI / 2.0f; i += angleInc)
                {
                    // Get points for right & left-hand side
                    int16_t dx0 = static_cast<int16_t>(r * std::cos(i));
                    int16_t dy0 = static_cast<int16_t>(r * std::sin(i));
                    int16_t dx1 = static_cast<int16_t>(r * std::cos(i + angleInc));
                    int16_t dy1 = static_cast<int16_t>(r * std::sin(i + angleInc));

                    // 0-
                    DrawLine(bg, x + dx0, y + dy0, x + dx1, y + dy1, color);
                    // 0+
                    DrawLine(bg, x + dx0, y - dy0, x + dx1, y - dy1, color);

                    // 180-
                    DrawLine(bg, x - dx0, y - dy0, x - dx1, y - dy1, color);
                    // 180+
                    DrawLine(bg, x - dx0, y + dy0, x - dx1, y + dy1, color);
                }
            }
            else
            {
                uint16_t _r = static_cast<uint16_t>(r * r);
                uint16_t xMin = x - _r;
                uint16_t xMax = x + _r;
                uint16_t yMin = y - _r;
                uint16_t yMax = y + _r;
                for (uint16_t j = yMin; j < yMax; j++)
                {
                    // Calculate ydiff
                    uint16_t dy = (j - y) * (j - y);

                    for (uint16_t i = xMin; i < xMax; i++)
                    {
                        // Calculate xdiff
                        uint16_t dx = (x - i) * (x - i);

                        // If outside of circle, don't render
                        if (dx + dy > r)
                            continue;

                        uint32_t nDst = j * bg->size.x + i;
                        bg->data[nDst] = Blend(bg->data[nDst], color);
                    }
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawSlice(_bgType* bg, uint16_t x, uint16_t y, float r, float angleStart, float angleStop, _colorType color)
        {
            float angle0 = std::min(angleStart, angleStop);
            float angle1 = std::max(angleStart, angleStop);
            uint16_t _r = static_cast<uint16_t>(r);
            uint16_t xMin = x - _r;
            uint16_t xMax = std::min(static_cast<uint16_t>(x + _r), bg->size.x);
            uint16_t yMin = y - _r;
            uint16_t yMax = std::min(static_cast<uint16_t>(y + _r), bg->size.y);
            for (uint16_t j = yMin; j < yMax; j++)
            {
                for (uint16_t i = xMin; i < xMax; i++)
                {
                    float dx = static_cast<float>(i - x);
                    float dy = static_cast<float>(y - j); // Downward y, invert y
                    float rXY = dx * dx + dy * dy;

                    // If point is outside of radius squared, continue
                    if (rXY > r * r)
                        continue;

                    // If point angle is outside of bounds, continue
                    float angleXY = std::atan2(dy, dx);
                    if (!IsAngleWithin(angleXY, angleStart, angleStop))
                        continue;

                    uint32_t nDst = j * bg->size.x + i;
                    bg->data[nDst] = Blend(bg->data[nDst], color);
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void DrawTriangle(_bgType* bg, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, _colorType color, bool fill)
        {
            if (!fill)
            {
                DrawLine(bg, x0, y0, x1, y1, color);
                DrawLine(bg, x1, y1, x2, y2, color);
                DrawLine(bg, x2, y2, x0, y0, color);
            }
            else
            {
                uint16_t xMin = std::min(std::min(x0, x1), x2);
                uint16_t xMax = std::max(std::max(x0, x1), x2);
                uint16_t yMin = std::min(std::min(y0, y1), y2);
                uint16_t yMax = std::max(std::max(y0, y1), y2);
                // Iterate through all pixels
                for (uint16_t j = yMin; j < yMax; j++)
                {
                    for (uint16_t i = xMin; i < xMax; i++)
                    {
                        uint32_t nDst = (j)*bg->size.x + i;
                        if (IsWithinTriangle(i, j, x0, y0, x1, y1, x2, y2))
                            bg->data[nDst] = Blend(bg->data[nDst], color);
                    }
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void Fill(_bgType* bg, int16_t x, int16_t y, uint16_t width, uint16_t height, _colorType color)
        {
            // Clamp the rectangle to fit inside bg->size
            int16_t startX = std::max<int16_t>(0, x);
            int16_t startY = std::max<int16_t>(0, y);
            int16_t endX = std::min<int16_t>(x + width, bg->size.x);
            int16_t endY = std::min<int16_t>(y + height, bg->size.y);

            // Skip if entirely out of bounds
            if (startX >= endX || startY >= endY)
                return;

            // Iterate through the valid region
            for (int16_t j = startY; j < endY; j++)
            {
                for (int16_t i = startX; i < endX; i++)
                {
                    uint32_t nDst = j * bg->size.x + i;
                    bg->data[nDst] = Blend(bg->data[nDst], color);
                }
            }
        }

        template<typename _bgType, typename _colorType>
        void Set(_bgType* bg, int16_t x, int16_t y, uint16_t width, uint16_t height, _colorType value)
        {
            // Clamp the rectangle to fit inside bg->size
            int16_t startX = std::max<int16_t>(0, x);
            int16_t startY = std::max<int16_t>(0, y);
            int16_t endX = std::min<int16_t>(x + width, bg->size.x);
            int16_t endY = std::min<int16_t>(y + height, bg->size.y);

            // Skip if entirely out of bounds
            if (startX >= endX || startY >= endY)
                return;

            // Iterate through the valid region
            for (int16_t j = startY; j < endY; j++)
            {
                for (int16_t i = startX; i < endX; i++)
                {
                    uint32_t nDst = j * bg->size.x + i;
                    bg->data[nDst] = value;
                }
            }
        }
    };
}