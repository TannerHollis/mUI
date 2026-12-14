// Public API for the optional mgui XML builder.
#pragma once

#include <mgui/mgui.h>
#include <string>

namespace mgui
{
	class Builder
	{
	public:
		// Heap-allocated window + owned child tree. Caller deletes the Window*
		// (children owned by layouts/components follow existing destructor paths).
		static Components::Window* LoadFromXML(const std::string& xmlFile);
	};
}
