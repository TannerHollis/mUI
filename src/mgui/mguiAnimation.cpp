#include "mguiAnimation.h"

#include "mguiImgs.h"


#include <cmath>

using namespace std;



mgui::Animation::Animation()
	: _keyFrames()
	, _loop(false)
	, _runLength(0)
{
}

void mgui::Animation::SetLoop(bool loop)
{
	_loop = loop;
}

bool mgui::Animation::IsLoop() const
{
	return _loop;
}

float mgui::Animation::GetRunLength() const
{
	return _runLength;
}

bool mgui::Animation::Empty() const
{
	return _keyFrames.empty();
}

mgui::ImgRGBA* mgui::Animation::GetFrame(float time)
{
	if (_keyFrames.empty())
		return nullptr;

	float t = time;
	if (_loop && _runLength > 0.0f)
		t = std::fmod(time, _runLength);
	else if (t > _runLength)
		t = _runLength;

	auto it = _keyFrames.lower_bound(t);
	if (it == _keyFrames.begin())
		return it->second;
	if (it == _keyFrames.end())
		return std::prev(it)->second;

	// Prefer the keyframe at or just before t
	if (it->first > t)
		--it;
	return it->second;
}

mgui::ImgRGBA* mgui::Animation::AddFrame(float time, const std::string& imageName)
{
	ImgRGBA* img = Imgs::GetImage(imageName);
	_keyFrames.insert(std::pair<float, ImgRGBA*>(time, img));
	_runLength = time > _runLength ? time : _runLength;
	return img;
}

mgui::ImgRGBA* mgui::Animation::AddFrame(float time, const std::string& fileName, const std::string& imageName)
{
	if (!Imgs::Exists(imageName))
		Imgs::AddImage(fileName, imageName);
	return AddFrame(time, imageName);
}
