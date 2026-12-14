// SDL desktop demo: showcase of modelled mgui components.
#include "main.h"
#include "sdl_host.h"

#include <mgui/mgui.h>
#include <mgui_builder/mgui_builder.h>

#include <format>
#include <iostream>

using namespace mgui;
using namespace mgui::Components;
using namespace mgui::Layouts;

namespace
{
	constexpr int kWidth = 1100;
	constexpr int kHeight = 720;

	Animation g_checkboxAnim;

	void LoadCheckboxAnimation()
	{
		g_checkboxAnim.AddFrame(0.0f, "resources/animations/checkbox/base.png", "cb_base");
		for (int i = 0; i <= 8; ++i)
		{
			const std::string name = "cb_check_" + std::to_string(i);
			const std::string path = "resources/animations/checkbox/check_" + std::to_string(i) + ".png";
			g_checkboxAnim.AddFrame(0.05f * static_cast<float>(i + 1), path, name);
		}
	}
}

int main(int argc, char* argv[])
{
	(void)argc;
	(void)argv;

	DesignStyle ds;
	Window window("mgui component showcase", kWidth, kHeight, &ds);
	window.SetMargin(10, 10);

	Fonts::AddFont("Title", "resources/fonts/Ubuntu-Regular.ttf", 36);
	Fonts::AddFont("Header", "resources/fonts/Ubuntu-Regular.ttf", 24);
	Fonts::AddFont("Body", "resources/fonts/Ubuntu-Regular.ttf", 18);
	Fonts::AddFont("Debug", "resources/fonts/Ubuntu-Regular.ttf", 14);

	LoadCheckboxAnimation();
	Imgs::AddImage("resources/test_image.png", "demo_image");

	Grid root(3, 1);
	root.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 44 });
	root.SetRow(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	root.SetRow(2, Grid::SizeStruct{ Grid::SizeType::FIXED, 26 });
	root.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	window.SetLayout(&root);

	TextLabel title("mgui component showcase", "Title");
	root.AddComponent(&title, 0, 0, Grid::Position::LEFT);

	// Middle shell: content + zero-height tooltip host (still receives events)
	Grid shell(2, 1);
	shell.SetRow(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	shell.SetRow(1, Grid::SizeStruct{ Grid::SizeType::FIXED, 0 });
	shell.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	root.AddComponent(&shell, 1, 0, Grid::Position::FILL);

	Grid content(3, 3);
	content.SetRow(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 42 });
	content.SetRow(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 36 });
	content.SetRow(2, Grid::SizeStruct{ Grid::SizeType::PERCENT, 22 });
	content.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 34 });
	content.SetColumn(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 33 });
	content.SetColumn(2, Grid::SizeStruct{ Grid::SizeType::PERCENT, 33 });
	shell.AddComponent(&content, 0, 0, Grid::Position::FILL);

	// --- Row 0: labels / checkbox / textfield ---
	Grid col0(6, 1);
	for (int i = 0; i < 6; ++i)
		col0.SetRow(static_cast<uint8_t>(i), Grid::SizeStruct{ Grid::SizeType::FIXED, 32 });
	col0.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	content.AddComponent(&col0, 0, 0, Grid::Position::FILL);

	TextLabel hLabels("TextLabel / Button", "Header");
	TextLabel body("Body font sample", "Body");
	Button button("Click me", "Body", 120, 28);
	button.RegisterCallback_OnClick([](Event* e) {
		std::cout << "Button clicked at " << e->timeStamp << "s\n";
	});
	Separator sep0(Separator::HORIZONTAL, 200, 1);
	col0.AddComponent(&hLabels, 0, 0, Grid::Position::LEFT);
	col0.AddComponent(&body, 1, 0, Grid::Position::LEFT);
	col0.AddComponent(&button, 2, 0, Grid::Position::LEFT);
	col0.AddComponent(&sep0, 3, 0, Grid::Position::LEFT);

	Grid col1(7, 1);
	for (int i = 0; i < 7; ++i)
		col1.SetRow(static_cast<uint8_t>(i), Grid::SizeStruct{ Grid::SizeType::FIXED, 30 });
	col1.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	content.AddComponent(&col1, 0, 1, Grid::Position::FILL);

	TextLabel hCheck("Checkbox / Progress / Slider", "Header");
	Checkbox checkOn(20, "Animated on", "Body");
	Checkbox checkOff(20, "Animated off", "Body");
	checkOn.SetAnimation(&g_checkboxAnim);
	checkOff.SetAnimation(&g_checkboxAnim);
	checkOn.SetChecked(true);
	checkOn.RegisterCallback_OnChanged([](Event* e) {
		auto* cb = static_cast<Checkbox*>(e->component);
		std::cout << "Checkbox -> " << (cb->IsChecked() ? "true" : "false") << "\n";
	});
	ProgressBar progress(200, 16);
	progress.SetValue(0.35f);
	Slider slider(200, 20);
	slider.SetValue(0.35f);
	slider.RegisterCallback_OnChanged([&](Event*) {
		progress.SetValue(slider.GetNormalized());
	});
	col1.AddComponent(&hCheck, 0, 0, Grid::Position::LEFT);
	col1.AddComponent(&checkOn, 1, 0, Grid::Position::LEFT);
	col1.AddComponent(&checkOff, 2, 0, Grid::Position::LEFT);
	col1.AddComponent(&progress, 3, 0, Grid::Position::LEFT);
	col1.AddComponent(&slider, 4, 0, Grid::Position::LEFT);

	Grid col2(5, 1);
	col2.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 28 });
	col2.SetRow(1, Grid::SizeStruct{ Grid::SizeType::FIXED, 30 });
	col2.SetRow(2, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	col2.SetRow(3, Grid::SizeStruct{ Grid::SizeType::FIXED, 24 });
	col2.SetRow(4, Grid::SizeStruct{ Grid::SizeType::FIXED, 22 });
	col2.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	content.AddComponent(&col2, 0, 2, Grid::Position::FILL);

	TextLabel hField("TextField / Scrollbar", "Header");
	TextField field(240, 28, "Body");
	field.SetText("type here");
	Scrollbar scrollV(16, 30.0f, Scrollbar::Orientation::VERTICAL);
	uint16_t vTotal = 200, vStart = 20, vEnd = 80;
	scrollV.SetViewportReference(&vTotal, &vStart, &vEnd);
	Scrollbar scrollH(16, 30.0f, Scrollbar::Orientation::HORIZONTAL);
	uint16_t hTotal = 300, hStart = 40, hEnd = 140;
	scrollH.SetViewportReference(&hTotal, &hStart, &hEnd);
	col2.AddComponent(&hField, 0, 0, Grid::Position::LEFT);
	col2.AddComponent(&field, 1, 0, Grid::Position::LEFT);
	col2.AddComponent(&scrollV, 2, 0, Grid::Position::FILL);
	col2.AddComponent(&scrollH, 4, 0, Grid::Position::FILL);

	// --- Row 1: radio/toggle, list/combo, panel/image ---
	Grid mid0(4, 1);
	mid0.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 26 });
	mid0.SetRow(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	mid0.SetRow(2, Grid::SizeStruct{ Grid::SizeType::FIXED, 26 });
	mid0.SetRow(3, Grid::SizeStruct{ Grid::SizeType::FIXED, 28 });
	mid0.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	content.AddComponent(&mid0, 1, 0, Grid::Position::FILL);

	TextLabel hRadio("Radio / Toggle", "Header");
	RadioGroup radios("Body", 16);
	radios.AddOption("Option A");
	radios.AddOption("Option B");
	radios.AddOption("Option C");
	radios.RegisterCallback_OnChanged([&](Event*) {
		std::cout << "Radio -> " << radios.GetSelectedIndex() << "\n";
	});
	TextLabel toggleLabel("Toggle", "Body");
	Toggle toggle(44, 22);
	toggle.RegisterCallback_OnChanged([&](Event*) {
		std::cout << "Toggle -> " << (toggle.IsOn() ? "on" : "off") << "\n";
	});
	mid0.AddComponent(&hRadio, 0, 0, Grid::Position::LEFT);
	mid0.AddComponent(&radios, 1, 0, Grid::Position::LEFT);
	mid0.AddComponent(&toggleLabel, 2, 0, Grid::Position::LEFT);
	mid0.AddComponent(&toggle, 3, 0, Grid::Position::LEFT);

	Grid mid1(3, 1);
	mid1.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 26 });
	mid1.SetRow(1, Grid::SizeStruct{ Grid::SizeType::FIXED, 30 });
	mid1.SetRow(2, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	mid1.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	content.AddComponent(&mid1, 1, 1, Grid::Position::FILL);

	TextLabel hList("Combo / ListBox", "Header");
	ComboBox combo(220, 28, "Body", 22, 4);
	combo.AddItem("Apple");
	combo.AddItem("Banana");
	combo.AddItem("Cherry");
	combo.AddItem("Date");
	combo.RegisterCallback_OnChanged([&](Event*) {
		std::cout << "Combo -> " << combo.GetSelectedText() << "\n";
	});
	ListBox list(220, 110, "Body", 22);
	list.AddItem("Item 0");
	list.AddItem("Item 1");
	list.AddItem("Item 2");
	list.AddItem("Item 3");
	list.AddItem("Item 4");
	list.AddItem("Item 5");
	list.RegisterCallback_OnChanged([&](Event*) {
		std::cout << "List -> " << list.GetSelectedText() << "\n";
	});
	mid1.AddComponent(&hList, 0, 0, Grid::Position::LEFT);
	mid1.AddComponent(&combo, 1, 0, Grid::Position::LEFT);
	mid1.AddComponent(&list, 2, 0, Grid::Position::FILL);

	GroupBox group(300, 180, "Panel / Image", "Body");
	Grid groupInner(3, 1);
	groupInner.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 24 });
	groupInner.SetRow(1, Grid::SizeStruct{ Grid::SizeType::FIXED, 2 });
	groupInner.SetRow(2, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	groupInner.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	TextLabel groupHint("hover button for tooltip", "Debug");
	Separator groupSep(Separator::HORIZONTAL, 260, 1);
	Image icon("demo_image", true);
	icon.SetSize(96, 64);
	groupInner.AddComponent(&groupHint, 0, 0, Grid::Position::LEFT);
	groupInner.AddComponent(&groupSep, 1, 0, Grid::Position::LEFT);
	groupInner.AddComponent(&icon, 2, 0, Grid::Position::CENTER);
	group.SetContent(&groupInner);
	content.AddComponent(&group, 1, 2, Grid::Position::FILL);

	// --- Row 2: Scrollable ---
	TextLabel hScroll("Scrollable", "Header");
	Scrollable scrollable(16);
	Grid scrollContent(8, 1);
	for (uint8_t i = 0; i < 8; ++i)
		scrollContent.SetRow(i, Grid::SizeStruct{ Grid::SizeType::FIXED, 24 });
	scrollContent.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	TextLabel line0("Line 0 - scroll me", "Body");
	TextLabel line1("Line 1", "Body");
	TextLabel line2("Line 2", "Body");
	TextLabel line3("Line 3", "Body");
	TextLabel line4("Line 4", "Body");
	TextLabel line5("Line 5", "Body");
	TextLabel line6("Line 6", "Body");
	TextLabel line7("Line 7 - end", "Body");
	TextLabel* lines[] = { &line0, &line1, &line2, &line3, &line4, &line5, &line6, &line7 };
	for (uint8_t i = 0; i < 8; ++i)
		scrollContent.AddComponent(lines[i], i, 0, Grid::Position::LEFT);
	scrollable.SetContent(&scrollContent);
	scrollable.SetContentSize(400, 24 * 8);

	Grid bottom(2, 1);
	bottom.SetRow(0, Grid::SizeStruct{ Grid::SizeType::FIXED, 24 });
	bottom.SetRow(1, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	bottom.SetColumn(0, Grid::SizeStruct{ Grid::SizeType::PERCENT, 100 });
	bottom.AddComponent(&hScroll, 0, 0, Grid::Position::LEFT);
	bottom.AddComponent(&scrollable, 1, 0, Grid::Position::FILL);
	content.AddComponent(&bottom, 2, 0, 1, 3, Grid::Position::FILL);

	Tooltip tip("Tooltip: click me!", "Debug", 0.35f);
	tip.AttachTo(&button);
	shell.AddComponent(&tip, 1, 0, Grid::Position::LEFT);

	TextLabel status("0 FPS", "Debug");
	root.AddComponent(&status, 2, 0, Grid::Position::LEFT);

	ImgRGB* img = window.Render(0.0f);

	if (Components::Window* xmlWin = Builder::LoadFromXML("resources/test_window.xml"))
	{
		std::cout << "Builder loaded XML window: " << xmlWin->GetName() << "\n";
		(void)xmlWin;
	}

	mgui::sdl_host::Context host{};
	if (!mgui::sdl_host::Init(host, window.GetName().c_str(), kWidth, kHeight))
		return -1;

	Event base{};
	MouseEvent mouse{};
	mouse.e = &base;
	KeyboardEvent keyboard{};
	keyboard.e = &base;

	float prev = mgui::sdl_host::TimeSeconds();
	bool running = true;
	while (running)
	{
		running = mgui::sdl_host::PumpEvents(host, window, base, mouse, keyboard);

		const float now = mgui::sdl_host::TimeSeconds();
		const float dt = now - prev;
		prev = now;
		const float fps = dt > 0.0f ? 1.0f / dt : 0.0f;
		status.SetText(std::format("{:.1f} FPS | host contract via sdl_host", fps));

		img = window.Render(now);
		mgui::sdl_host::Present(host, img);
		SDL_Delay(1000 / 60);
	}

	mgui::sdl_host::Shutdown(host);
	return 0;
}
