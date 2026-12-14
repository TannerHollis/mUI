#include <mgui_builder/mgui_builder.h>


#include "mxml.h"


#include <cstdlib>

#include <cstring>

using namespace std;



namespace
{
	using namespace mgui;
	using namespace mgui::Components;
	using namespace mgui::Layouts;

	void LoadFonts(mxml_node_t* fontsNode)
	{
		if (fontsNode == nullptr)
			return;

		for (mxml_node_t* font = mxmlFindElement(fontsNode, fontsNode, "Font", nullptr, nullptr, MXML_DESCEND);
			font != nullptr;
			font = mxmlFindElement(font, fontsNode, "Font", nullptr, nullptr, MXML_DESCEND))
		{
			const char* name = mxmlElementGetAttr(font, "fontName");
			const char* file = mxmlElementGetAttr(font, "fontFile");
			const char* sizeAttr = mxmlElementGetAttr(font, "size");
			if (name == nullptr || file == nullptr || sizeAttr == nullptr)
				continue;
			Fonts::AddFont(name, file, static_cast<uint16_t>(std::atoi(sizeAttr)));
		}
	}

	Grid::SizeType ParseSizeType(const char* type)
	{
		if (type != nullptr && std::strcmp(type, "FIXED") == 0)
			return Grid::SizeType::FIXED;
		return Grid::SizeType::PERCENT;
	}

	Grid::Position ParsePosition(const char* pos)
	{
		if (pos == nullptr)
			return Grid::Position::CENTER;
		if (std::strcmp(pos, "LEFT") == 0) return Grid::Position::LEFT;
		if (std::strcmp(pos, "RIGHT") == 0) return Grid::Position::RIGHT;
		if (std::strcmp(pos, "TOP") == 0) return Grid::Position::TOP;
		if (std::strcmp(pos, "BOTTOM") == 0) return Grid::Position::BOTTOM;
		if (std::strcmp(pos, "FILL") == 0) return Grid::Position::FILL;
		if (std::strcmp(pos, "TOP_LEFT") == 0) return Grid::Position::TOP_LEFT;
		return Grid::Position::CENTER;
	}

	Component* BuildComponent(mxml_node_t* node)
	{
		const char* name = mxmlGetElement(node);
		if (name == nullptr)
			return nullptr;

		if (std::strcmp(name, "TextLabel") == 0)
		{
			const char* font = mxmlElementGetAttr(node, "font");
			const char* text = mxmlGetOpaque(node);
			if (font == nullptr)
				font = "Body";
			if (text == nullptr)
				text = "";
			return new TextLabel(text, font);
		}

		if (std::strcmp(name, "Checkbox") == 0)
		{
			const char* font = mxmlElementGetAttr(node, "font");
			const char* label = mxmlElementGetAttr(node, "label");
			const char* sizeAttr = mxmlElementGetAttr(node, "size");
			uint16_t size = sizeAttr ? static_cast<uint16_t>(std::atoi(sizeAttr)) : 20;
			return new Checkbox(size, label ? label : "", font ? font : "Body");
		}

		if (std::strcmp(name, "Button") == 0)
		{
			const char* font = mxmlElementGetAttr(node, "font");
			const char* text = mxmlElementGetAttr(node, "text");
			const char* w = mxmlElementGetAttr(node, "width");
			const char* h = mxmlElementGetAttr(node, "height");
			return new Button(
				text ? text : "Button",
				font ? font : "Body",
				w ? static_cast<uint16_t>(std::atoi(w)) : 100,
				h ? static_cast<uint16_t>(std::atoi(h)) : 32);
		}

		return nullptr;
	}

	void LoadGrid(Grid* grid, mxml_node_t* layoutNode)
	{
		for (mxml_node_t* row = mxmlFindElement(layoutNode, layoutNode, "Row", nullptr, nullptr, MXML_DESCEND);
			row != nullptr;
			row = mxmlFindElement(row, layoutNode, "Row", nullptr, nullptr, MXML_DESCEND))
		{
			const char* index = mxmlElementGetAttr(row, "index");
			const char* type = mxmlElementGetAttr(row, "type");
			const char* value = mxmlElementGetAttr(row, "value");
			if (index == nullptr || value == nullptr)
				continue;
			grid->SetRow(
				static_cast<uint8_t>(std::atoi(index)),
				Grid::SizeStruct{ ParseSizeType(type), static_cast<float>(std::atof(value)) });
		}

		for (mxml_node_t* col = mxmlFindElement(layoutNode, layoutNode, "Column", nullptr, nullptr, MXML_DESCEND);
			col != nullptr;
			col = mxmlFindElement(col, layoutNode, "Column", nullptr, nullptr, MXML_DESCEND))
		{
			const char* index = mxmlElementGetAttr(col, "index");
			const char* type = mxmlElementGetAttr(col, "type");
			const char* value = mxmlElementGetAttr(col, "value");
			if (index == nullptr || value == nullptr)
				continue;
			grid->SetColumn(
				static_cast<uint8_t>(std::atoi(index)),
				Grid::SizeStruct{ ParseSizeType(type), static_cast<float>(std::atof(value)) });
		}

		for (mxml_node_t* cell = mxmlFindElement(layoutNode, layoutNode, "Cell", nullptr, nullptr, MXML_DESCEND);
			cell != nullptr;
			cell = mxmlFindElement(cell, layoutNode, "Cell", nullptr, nullptr, MXML_DESCEND))
		{
			const char* row = mxmlElementGetAttr(cell, "row");
			const char* col = mxmlElementGetAttr(cell, "col");
			const char* rowSpan = mxmlElementGetAttr(cell, "rowSpan");
			const char* colSpan = mxmlElementGetAttr(cell, "colSpan");
			const char* position = mxmlElementGetAttr(cell, "position");
			if (row == nullptr || col == nullptr)
				continue;

			for (mxml_node_t* child = mxmlGetFirstChild(cell); child != nullptr; child = mxmlGetNextSibling(child))
			{
				if (mxmlGetElement(child) == nullptr)
					continue;
				Component* comp = BuildComponent(child);
				if (comp == nullptr)
					continue;
				grid->AddComponent(
					comp,
					static_cast<uint8_t>(std::atoi(row)),
					static_cast<uint8_t>(std::atoi(col)),
					rowSpan ? static_cast<uint8_t>(std::atoi(rowSpan)) : 1,
					colSpan ? static_cast<uint8_t>(std::atoi(colSpan)) : 1,
					ParsePosition(position));
			}
		}
	}
}

mgui::Components::Window* mgui::Builder::LoadFromXML(const std::string& xmlFile)
{
	FILE* fp = std::fopen(xmlFile.c_str(), "r");
	if (fp == nullptr)
		return nullptr;

	mxml_node_t* root = mxmlLoadFile(nullptr, fp, MXML_OPAQUE_CALLBACK);
	std::fclose(fp);
	if (root == nullptr)
		return nullptr;

	mxml_node_t* fonts = mxmlFindElement(root, root, "Fonts", nullptr, nullptr, MXML_DESCEND);
	LoadFonts(fonts);

	DesignStyle* style = new DesignStyle();

	mxml_node_t* windowNode = mxmlFindElement(root, root, "Window", nullptr, nullptr, MXML_DESCEND);
	if (windowNode == nullptr)
	{
		mxmlDelete(root);
		delete style;
		return nullptr;
	}

	const char* name = mxmlElementGetAttr(windowNode, "name");
	const char* widthAttr = mxmlElementGetAttr(windowNode, "width");
	const char* heightAttr = mxmlElementGetAttr(windowNode, "height");
	uint16_t width = widthAttr ? static_cast<uint16_t>(std::atoi(widthAttr)) : 800;
	uint16_t height = heightAttr ? static_cast<uint16_t>(std::atoi(heightAttr)) : 480;

	auto* window = new Window(name ? name : "Window", width, height, style);

	mxml_node_t* layoutNode = mxmlFindElement(windowNode, windowNode, "Layout", nullptr, nullptr, MXML_DESCEND);
	if (layoutNode != nullptr)
	{
		const char* type = mxmlElementGetAttr(layoutNode, "type");
		const char* rows = mxmlElementGetAttr(layoutNode, "rows");
		const char* cols = mxmlElementGetAttr(layoutNode, "cols");
		if (type != nullptr && std::strcmp(type, "GRID") == 0 && rows && cols)
		{
			auto* grid = new Grid(
				static_cast<uint8_t>(std::atoi(rows)),
				static_cast<uint8_t>(std::atoi(cols)));
			LoadGrid(grid, layoutNode);
			window->SetLayout(grid);
		}
	}

	mxmlDelete(root);
	return window;
}
