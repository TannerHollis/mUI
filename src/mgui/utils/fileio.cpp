#include "utils/fileio.h"

using namespace std;



#if defined(WIN32) || defined(__linux__)

// Load function for windows/linux
void file_io_load(const string& file_name, uint8_t** file_buffer, uint32_t* file_size)
{
	// Try to load file
	ifstream file(file_name, ifstream::binary | ifstream::ate);
	if (!file)
		return;

	// Get size of file
	*file_size = file.tellg();
	file.seekg(0, ifstream::beg);

	// Allocate memory for file contents
	*file_buffer = new uint8_t[*file_size];

	// Read file contents
	file.read((char*)*file_buffer, *file_size);

	// Close file
	file.close();
}
#else

// Load function for alternative targets
void load_file(const string& file_name, uint8_t** file_buffer, uint32_t* file_size)
{
	/*
	*	Add custom file IO functions here
	*/
}
#endif

void file_io_free(uint8_t* file_buffer)
{
	delete[] file_buffer;
}
