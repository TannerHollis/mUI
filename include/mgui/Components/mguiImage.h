#pragma once

#include "mguiComponent.h"

#include <string>

namespace mgui
{
	namespace Components
	{
		// Static bitmap from Imgs registry (or load path into Imgs on construct).
		class Image : public Component
		{
		private:
			std::string _imageName;
			bool _stretch;

		public:
			explicit Image(const std::string& imageName, bool stretch = true);
			Image(const std::string& filePath, const std::string& imageName, bool stretch = true);

			void SetImage(const std::string& imageName);
			std::string GetImageName() const;

			void SetStretch(bool stretch);
			bool IsStretch() const;

			void Render(ImgRGB* layer, float timeStamp) override;
		};
	}
}
