#pragma once

#include "common.h"

#include <map>
#include <memory>
#include <string>

namespace mgui
{
	class Imgs
	{
	private:
		static std::map<std::string, ImgRGBA*> _imgCollection;

		// Private instance of class for managing memory
		static Imgs _imgs;

		// Constructor/Destructor
		Imgs();
		~Imgs();

		// Remove all fonts
		static void RemoveAllImages();

		// Load image from file
		static ImgRGBA* LoadImg(std::string const& fileName);

	public:
		// Add Image with associated imageName
		static void AddImage(const std::string& fileName, std::string imageName);

		// Get image associated with imageName
		static ImgRGBA* GetImage(const std::string& imageName);

		// Check if image exists
		static bool Exists(std::string imageName);
	};
}
