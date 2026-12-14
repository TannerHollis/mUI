#include <iostream>

int test_layout_grid_sizes();
int test_golden_render();

int main()
{
	int failures = 0;
	failures += test_layout_grid_sizes();
	failures += test_golden_render();

	if (failures == 0)
		std::cout << "All mgui tests passed\n";
	else
		std::cout << failures << " test suite(s) failed\n";

	return failures == 0 ? 0 : 1;
}
