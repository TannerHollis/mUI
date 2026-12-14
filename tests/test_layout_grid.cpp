#include <mgui/mgui.h>
#include <iostream>

int test_layout_grid_sizes()
{
	using namespace mgui;
	using namespace mgui::Layouts;

	DesignStyle ds;
	Components::Window window("test", 200, 100, &ds);

	Grid grid(2, 2);
	grid.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 40 });
	grid.SetRow(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	grid.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 50 });
	grid.SetColumn(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	window.SetLayout(&grid);

	Fonts::AddFont("Body", "resources/fonts/Ubuntu-Regular.ttf", 16);
	Components::TextLabel a("A", "Body");
	grid.AddComponent(&a, 0, 0, Grid::Position::FILL);

	window.Render(0.0f);

	Vec2<uint16_t> size;
	grid.GetSize(&size);
	if (size.x != 200 || size.y != 100)
	{
		std::cerr << "grid size expected 200x100 got " << size.x << "x" << size.y << "\n";
		return 1;
	}

	std::cout << "test_layout_grid_sizes OK\n";
	return 0;
}
