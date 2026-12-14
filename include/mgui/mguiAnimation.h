#pragma once

#include "common.h"

#include <map>
#include <string>

namespace mgui
{
	class Animation
	{
	private:
		std::map<float, ImgRGBA*> _keyFrames;
		bool _loop;
		float _runLength;

	public:
		Animation();

		void SetLoop(bool loop);
		bool IsLoop() const;
		float GetRunLength() const;
		bool Empty() const;

		ImgRGBA* AddFrame(float time, const std::string& imageName);
		ImgRGBA* AddFrame(float time, const std::string& fileName, const std::string& imageName);
		ImgRGBA* GetFrame(float time);
	};
}
