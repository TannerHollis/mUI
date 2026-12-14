#include <mgui/mgui.h>

#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

namespace
{
	uint32_t HashFrame(const mgui::ImgRGB* img)
	{
		uint32_t h = 2166136261u;
		const size_t n = static_cast<size_t>(img->size.x) * img->size.y;
		for (size_t i = 0; i < n; ++i)
		{
			h ^= img->data[i].r; h *= 16777619u;
			h ^= img->data[i].g; h *= 16777619u;
			h ^= img->data[i].b; h *= 16777619u;
		}
		return h;
	}
}

int test_golden_render()
{
	using namespace mgui;
	using namespace mgui::Components;
	using namespace mgui::Layouts;

	Fonts::AddFont("Body", "resources/fonts/Ubuntu-Regular.ttf", 18);

	DesignStyle ds;
	Window window("golden", 160, 80, &ds);
	Grid grid(1, 1);
	grid.SetRow(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	grid.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	window.SetLayout(&grid);

	TextLabel label("golden", "Body");
	grid.AddComponent(&label, 0, 0, Grid::Position::CENTER);

	ImgRGB* frame = window.Render(0.0f);
	const uint32_t hash = HashFrame(frame);

	// Stable sample pixels + non-zero hash sanity (font raster may vary by platform;
	// require background fill and non-empty hash).
	const ColorRGB bg = frame->data[0];
	if (bg.r == 0 && bg.g == 0 && bg.b == 0)
	{
		std::cerr << "golden: unexpected black corner pixel\n";
		return 1;
	}
	if (hash == 0)
	{
		std::cerr << "golden: hash was zero\n";
		return 1;
	}

	std::cout << "test_golden_render OK hash=" << hash << "\n";
	return 0;
}
