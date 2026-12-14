#pragma once

#include "mguiLayout.h"

namespace mgui
{
	namespace Layouts
	{
		class Grid : public Layout
		{
		public:
			// Define the cell size type (percent of size or fixed pixel size)
			typedef enum
			{
				FIXED = 0,
				PERCENT = 1
			} SizeType;

			// Define the cell size struct, holds the enum and actual value
			typedef struct
			{
				SizeType type;
				float value;
			} SizeStruct;

			// Define the cell span struct
			typedef struct
			{
				uint8_t row;
				uint8_t col;
				uint8_t rowSpan;
				uint8_t colSpan;
			} SpanStruct;

			// Define all possible component positions for each cell
			typedef enum
			{
				LEFT = 0,
				TOP_LEFT = 1,
				TOP = 2,
				TOP_RIGHT = 3,
				RIGHT = 4,
				BOTTOM_RIGHT = 5,
				BOTTOM = 6,
				BOTTOM_LEFT = 7,
				CENTER = 8,
				FILL = 9
			} Position;

		private:
			uint8_t _rows;
			uint8_t _cols;
			std::vector<SizeStruct> _rowSizes;
			std::vector<SizeStruct> _colSizes;
			std::vector<SpanStruct> _spans;
			std::vector<Position> _positions;
			bool _recalculateSizing; // Recalculate sizing flag

			// Variable cell size data
			struct
			{
				float width;
				float height;
			} _variableSize;

			float CalculateVariableSize(bool width);
			void CalculateVariableSizes();

			uint16_t GetCellIndex(uint8_t row, uint8_t col);
			void GetCellAnchor(uint8_t row, uint8_t col, Vec2<uint16_t>* pos);
			void GetCellSize(uint8_t row, uint8_t col, Vec2<uint16_t>* size);
			void GetCellSize(uint8_t row, uint8_t col, SpanStruct span, Vec2<uint16_t>* size);
			void SetComponentPosition(uint8_t row, uint8_t col);

		public:
			Grid(uint8_t rows, uint8_t cols);

			void SetGrid(uint8_t rows, uint8_t cols);
			void SetSize(uint16_t width, uint16_t height);
			void SetRow(uint8_t row, SizeStruct type);
			void SetColumn(uint8_t col, SizeStruct type);
			void AddComponent(Component* comp, uint8_t row, uint8_t col, uint8_t rowSpan, uint8_t colSpan, Position pos);
			void AddComponent(Component* comp, uint8_t row, uint8_t col, Position pos);
			void Render(ImgRGB* layer, float timeStamp);
		};
	}
}