#include "Layouts/mguiLayoutGrid.h"

#include "mguiImg.h"

using namespace std;



mgui::Layouts::Grid::Grid(uint8_t rows, uint8_t cols) : Layout("LayoutGrid")
{
	SetGrid(rows, cols);
}

float mgui::Layouts::Grid::CalculateVariableSize(bool width)
{
	// Get layoutSize
	Vec2<uint16_t> layoutSize;
	GetSize(&layoutSize);

	// Declare fixed/variables
	uint16_t fixed = 0;
	float variable = 0;
	float variableSum = 0;

	// Get spans if row
	vector<SizeStruct> sizes = width ? _colSizes : _rowSizes;

	// Iterate through all spans
	for (SizeStruct span : sizes)
	{
		if (span.type == SizeType::FIXED)
			fixed += (uint16_t)span.value;
		else
			variableSum += span.value;
	}

	// Get remaining
	uint16_t max = width ? layoutSize.x : layoutSize.y;
	variable =  static_cast<float>(max - fixed);

	if(variableSum != 0)
		return variable / variableSum;

	return -1.0f;
}

void mgui::Layouts::Grid::CalculateVariableSizes()
{
	if (_recalculateSizing)
	{
		_variableSize.width = CalculateVariableSize(true);
		_variableSize.height = CalculateVariableSize(false);
		_recalculateSizing = false;
	}
}

uint16_t mgui::Layouts::Grid::GetCellIndex(uint8_t row, uint8_t col)
{
	return row * + _cols + col;
}

void mgui::Layouts::Grid::GetCellAnchor(uint8_t row, uint8_t col, Vec2<uint16_t>* anchor)
{
	// Handle sizing if changed
	CalculateVariableSizes();

	// Calculate y position
	anchor->y = 0;
	for (uint8_t i = 0; i < row; i++)
	{
		if (_rowSizes[i].type == SizeType::FIXED)
			anchor->y += static_cast<uint16_t>(_rowSizes[i].value);
		else
			anchor->y += static_cast<uint16_t>(_rowSizes[i].value * _variableSize.height);
	}

	// Calculate x position
	anchor->x = 0;
	for (uint8_t i = 0; i < col; i++)
	{
		if (_colSizes[i].type == SizeType::FIXED)
			anchor->x += static_cast<uint16_t>(_colSizes[i].value);
		else
			anchor->x += static_cast<uint16_t>(_colSizes[i].value * _variableSize.width);
	}
}

void mgui::Layouts::Grid::SetComponentPosition(uint8_t row, uint8_t col)
{
	// Get cell index
	uint16_t n = GetCellIndex(row, col);
	
	// Assign component
	Component* comp = _components[n];

	// If component is null
	if (comp == nullptr)
		return;

	// Get component size
	Vec2<uint16_t> compSize;
	comp->GetSize(&compSize);

	// Get component padding
	Vec2<uint16_t> padding;
	comp->GetPadding(&padding);

	// Get cell anchor position
	Vec2<uint16_t> cellAnchor;
	GetCellAnchor(row, col, &cellAnchor);

	// Get cell size including span
	Vec2<uint16_t> cellSize;
	GetCellSize(row, col, _spans[n], &cellSize);

	// Set component anchor
	int16_t x = 0;
	int16_t y = 0;

	// Calculate anchor position
	switch (_positions[n])
	{
		case TOP_LEFT:
		{
			x = padding.x;
			y = padding.y;
			break;
		}

		case TOP:
		{
			x = cellSize.x/2 - compSize.x/2;
			y = padding.y;
			break;
		}

		case TOP_RIGHT:
		{
			x = cellSize.x - compSize.x - padding.x;
			y = padding.y;
			break;
		}

		case RIGHT:
		{
			x = cellSize.x - compSize.x - padding.x;
			y = cellSize.y - compSize.y;
			break;
		}

		case BOTTOM_RIGHT:
		{
			x = cellSize.x - compSize.x - padding.x;
			y = cellSize.y - compSize.y - padding.y;
			break;
		}

		case BOTTOM:
		{
			x = cellSize.x / 2 - compSize.x / 2;
			y = cellSize.y - padding.y;
			break;
		}

		case BOTTOM_LEFT:
		{
			x = padding.x;
			y = cellSize.y - compSize.y - padding.y;
			break;
		}

		case LEFT:
		{
			x = padding.x;
			y = cellSize.y / 2 - compSize.y / 2;
			break;
		}

		case CENTER:
		{
			x = cellSize.x / 2 - compSize.x / 2;
			y = cellSize.y / 2 - compSize.y / 2;
			break;
		}

		case FILL:
		{
			x = padding.x;
			y = padding.y;
			comp->SetSize(cellSize.x - padding.x * 2, cellSize.y - padding.y * 2);
		}

		default:
			break;
	}

	// Set anchor
	comp->SetLocalPosition(cellAnchor.x + x, cellAnchor.y + y);
}

void mgui::Layouts::Grid::AddComponent(Component* comp, uint8_t row, uint8_t col, uint8_t rowSpan, uint8_t colSpan, Position pos)
{
	// Calculate index, n
	uint16_t n = GetCellIndex(row, col);

	// Store all parameters into vectors: component ref, span, and position
	_components[n] = comp;
	_spans[n] = SpanStruct { row, col, rowSpan, colSpan };
	_positions[n] = pos;

	// Set component position
	SetComponentPosition(row, col);

	// Set component Design style
	comp->SetDesignStyle(GetDesignStyle());

	// Set component parent
	comp->SetParent(this);
}

void mgui::Layouts::Grid::AddComponent(Component* comp, uint8_t row, uint8_t col, Position pos)
{
	AddComponent(comp, row, col, 1, 1, pos);
}

void mgui::Layouts::Grid::Render(ImgRGB* layer, float timeStamp)
{
	// Check for repositioning flags, reposition if needed
	for (uint8_t row = 0; row < _rows; row++)
	{
		for (uint8_t col = 0; col < _cols; col++)
		{
			uint16_t n = GetCellIndex(row, col);
			Component* comp = _components[n];

			if (comp == nullptr)
				continue;

			if (comp->NeedsRepositioning())
				SetComponentPosition(row, col);
		}
	}

	// Render components
	Layout::Render(layer, timeStamp);

#if DEBUG_DRAW
	// Get layout position
	Vec2<uint16_t> layoutAnchor;
	GetGlobalPosition(&layoutAnchor);

	for (uint8_t col = 0; col < _cols; col++)
	{
		for (uint8_t row = 0; row < _rows; row++)
		{
			// Get cell anchor
			Vec2<uint16_t> cellAnchor;
			GetCellAnchor(row, col, &cellAnchor);

			// Get cell size
			Vec2<uint16_t> cellSize;
			GetCellSize(row, col, &cellSize);

			ColorRGB uniqueColor = ColorRGB::GetUniqueColor(GetID() + 16 * GetCellIndex(row, col));
			uint16_t x0 = cellAnchor.x + layoutAnchor.x + 1;
			uint16_t y0 = cellAnchor.y + layoutAnchor.y + 1;
			uint16_t x1 = x0 + cellSize.x - 1;
			uint16_t y1 = y0 + cellSize.y - 1;
			Drawing::DrawRectangle(layer, x0, y0, x1, y1, uniqueColor, false);
		}
	}
#endif
}

void mgui::Layouts::Grid::GetCellSize(uint8_t row, uint8_t col, Vec2<uint16_t>* size)
{
	// Handle sizing if changed
	CalculateVariableSizes();

	SizeStruct rowSize = _rowSizes[row];
	SizeStruct colSize = _colSizes[col];

	// Counter intuitive, but rows are y and Columns are x
	size->y = rowSize.type == FIXED ? static_cast<uint16_t>(rowSize.value) : static_cast<uint16_t>(rowSize.value * _variableSize.height);
	size->x = colSize.type == FIXED ? static_cast<uint16_t>(colSize.value) : static_cast<uint16_t>(colSize.value * _variableSize.width);
}

void mgui::Layouts::Grid::GetCellSize(uint8_t row, uint8_t col, SpanStruct span, Vec2<uint16_t>* size)
{
	// Get cell index
	uint16_t n = GetCellIndex(row, col);

	// Initialize x, y
	uint16_t x = 0;
	uint16_t y = 0;

	// Initialize cellSize
	Vec2<uint16_t> cellSize;
	
	// Calculate x adding column sizes
	for (uint8_t i = 0; i < span.colSpan; i++)
	{
		// Get next cellSize and add
		GetCellSize(row, col + i, &cellSize);
		x += cellSize.x;
	}

	// Calculate y adding row sizes
	for (uint8_t i = 0; i < span.rowSpan; i++)
	{
		// Get next cellSize and add
		GetCellSize(row + i, col, &cellSize);
		y += cellSize.y;
	}

	size->x = x;
	size->y = y;
}

void mgui::Layouts::Grid::SetGrid(uint8_t rows, uint8_t cols)
{
	uint16_t n = rows * cols;
	_rows = rows;
	_cols = cols;	
	
	// Set all rows to a fraction of amount of rows
	_rowSizes = vector<SizeStruct>(_rows);
	for(uint8_t i = 0; i < _rows; i++)
	{
		_rowSizes[i] = SizeStruct{PERCENT, 100.0f / (float)rows};
	}

	// Set all columns to a fraction of amount of coumns
	_colSizes = vector<SizeStruct>(_cols);
	for (uint8_t i = 0; i < _cols; i++)
	{
		_colSizes[i] = SizeStruct{PERCENT, 100.0f / (float)cols};
	}

	// Initialize components vector, spans and positions
	_components = vector<Component*>(n);
	for(uint16_t i = 0; i < n; i++)
	{
		_components[i] = nullptr;
	}
	_spans = vector<SpanStruct>(n);
	_positions = vector<Position>(n);

	// Set true to recalculate sizing
	_recalculateSizing = true;
}

void mgui::Layouts::Grid::SetSize(uint16_t width, uint16_t height)
{
	Component::SetSize(width, height);

	// Flag component for sizing calculation
	_recalculateSizing = true;

	// Reset component positions
	for (uint8_t col = 0; col < _cols; col++)
	{
		for (uint8_t row = 0; row < _rows; row++)
		{
			SetComponentPosition(row, col);
		}
	}
}

void mgui::Layouts::Grid::SetRow(uint8_t row, SizeStruct type)
{
	_rowSizes[row] = type;
	
	// Flag component for sizing calculation
	_recalculateSizing = true;
}

void mgui::Layouts::Grid::SetColumn(uint8_t col, SizeStruct type)
{
	_colSizes[col] = type;

	// Flag component for sizing calculation
	_recalculateSizing = true;
}
