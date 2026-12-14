#include "mguiImgs.h"
#include "mguiImg.h"

#include "utils/fileio.h"

#include "lodepng.h"

using namespace std;



// Initialize image maps
map<string, mgui::ImgRGBA*> mgui::Imgs::_imgCollection = map<string, ImgRGBA*>();
mgui::Imgs mgui::Imgs::_imgs = Imgs();

mgui::Imgs::Imgs() {}

mgui::Imgs::~Imgs()
{
    // Remove all images
    RemoveAllImages();
}

void mgui::Imgs::RemoveAllImages()
{
    for (pair<string, ImgRGBA*> element : _imgCollection)
    {
        delete element.second;
    }
}

void mgui::Imgs::AddImage(const string& fileName, string imageName)
{
    // Check if image already exists
    if (Exists(imageName))
        return;

	// Insert new image
    _imgCollection.insert(pair<string, ImgRGBA*>(imageName, LoadImg(fileName)));
}

mgui::ImgRGBA* mgui::Imgs::GetImage(const string& imageName)
{
	return _imgCollection[imageName];
}

bool mgui::Imgs::Exists(string imageName)
{
	return _imgCollection.count(imageName) > 0;
}

mgui::ImgRGBA* mgui::Imgs::LoadImg(string const& fileName)
{
    // Load file contents
    uint8_t* file_buffer;
    uint32_t file_size;
    file_io_load(fileName, &file_buffer, &file_size);

    // Decode the PNG file
    uint8_t* image;
    uint32_t width, height;
    unsigned error = lodepng_decode32(&image, &width, &height, file_buffer, file_size);

    // Check if there was an error
    if (error)
        return nullptr;

    // Initialize mguiImgRGBA data
    ImgRGBA* img = new ImgRGBA(width, height);

    for (uint32_t i = 0; i < width * height; i++)
    {
        img->data[i].r = image[i * 4];
        img->data[i].g = image[i * 4 + 1];
        img->data[i].b = image[i * 4 + 2];
        img->data[i].a = image[i * 4 + 3];
    }

    // Delete file buffer
    file_io_free(file_buffer);

    // Free image buffer
    free(image);

    return img;
}
