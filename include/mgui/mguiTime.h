#pragma once

#include "common.h"

class mguiTime
{
private:
	static float GetElapsed();

public:
	static float Time();

	static std::string ToString(float timeStamp);
};