#include "Components/Scrollbar/mguiScrollbar.h"

#include "Components/Scrollbar/mguiScrollbarBar.h"

#include "Components/Scrollbar/mguiScrollbarCap.h"

#include "Layouts/mguiLayoutGrid.h"

using namespace std;



mgui::Components::Scrollbar::Scrollbar(
	uint16_t size, 
	float clickAndHoldRate, 
	Orientation orientation) :
	Component("Scrollbar", 0, 0)
{
	// Save orientation
	_scrollbar.orientation = orientation;
	_scrollbar.size = size;

	// Set initial size (overridden when parent uses FILL)
	if (orientation == VERTICAL)
		SetSize(size, 5 * size);
	else
		SetSize(5 * size, size);

	// Initialize components
	mgui::Layouts::Grid* layout;
	if (orientation == VERTICAL)
	{
		_scrollbar.bar = new Bar(
			size, 
			Orientation::VERTICAL); // Initialize the bar
		_scrollbar.upper = new Cap(
			size, 
			clickAndHoldRate, 
			Cap::Direction::UP); // Up arrow cap
		_scrollbar.lower = new Cap(
			size,
			clickAndHoldRate,
			Cap::Direction::DOWN); // Down arrow cap

		layout = new Layouts::Grid(3, 1);
		layout->SetColumn(
			0,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);
		layout->SetRow(
			0,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);
		layout->SetRow(
			1,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::PERCENT,
				100
			}
		);
		layout->SetRow(
			2,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);
		
		layout->AddComponent(_scrollbar.upper, 0, 0, Layouts::Grid::Position::CENTER);
		layout->AddComponent(_scrollbar.bar, 1, 0, Layouts::Grid::Position::FILL);
		layout->AddComponent(_scrollbar.lower, 2, 0, Layouts::Grid::Position::CENTER);
		SetLayout(layout);
	}
	else
	{
		_scrollbar.bar = new Bar(
			size,
			Orientation::HORIZONTAL); // Initialize the bar
		_scrollbar.upper = new Cap(
			size,
			clickAndHoldRate,
			Cap::Direction::RIGHT); // Increase / scroll right
		_scrollbar.lower = new Cap(
			size,
			clickAndHoldRate,
			Cap::Direction::LEFT); // Decrease / scroll left

		layout = new Layouts::Grid(1, 3);
		layout->SetRow(
			0,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);
		layout->SetColumn(
			0,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);
		layout->SetColumn(
			1,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::PERCENT,
				100.0f
			}
		);
		layout->SetColumn(
			2,
			Layouts::Grid::SizeStruct{
				Layouts::Grid::SizeType::FIXED,
				static_cast<float>(size)
			}
		);

		layout->AddComponent(_scrollbar.lower, 0, 0, Layouts::Grid::Position::CENTER);
		layout->AddComponent(_scrollbar.bar, 0, 1, Layouts::Grid::Position::FILL);
		layout->AddComponent(_scrollbar.upper, 0, 2, Layouts::Grid::Position::CENTER);
		SetLayout(layout);
	}

	// Register callbacks
	//RegisterCallback_OnSelected(std::bind(&mguiScrollbarBaseBar::_onSelected, this, std::placeholders::_1));
	//RegisterCallback_OnDrag(std::bind(&mguiScrollbarBaseBar::_onDrag, this, std::placeholders::_1));
}

mgui::Components::Scrollbar::~Scrollbar()
{
	// Deallocate components
	delete GetLayout();
	delete _scrollbar.bar;
	delete _scrollbar.upper;
	delete _scrollbar.lower;
}

void mgui::Components::Scrollbar::SetViewportReference(uint16_t* totalLength, uint16_t* start, uint16_t* end)
{
	// Set all bar component references
	_scrollbar.bar->SetViewportReference(totalLength, start, end);
	_scrollbar.upper->SetViewportReference(totalLength, start, end);
	_scrollbar.lower->SetViewportReference(totalLength, start, end);
}

void mgui::Components::Scrollbar::SetSize(uint16_t width, uint16_t height)
{
	if (_scrollbar.orientation == VERTICAL)
		Component::SetSize(_scrollbar.size, height);
	else
		Component::SetSize(width, _scrollbar.size);
}

void mgui::Components::Scrollbar::Reseat()
{

}
