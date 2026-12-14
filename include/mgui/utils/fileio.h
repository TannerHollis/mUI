#pragma once

// If target is windows or linux
#if defined(WIN32) || defined(__linux__)
#include <fstream> // Add file IO
#else
/*
*	Add custom file IO operations here
*/
#endif

#include <string>
#include "stdint.h"

void file_io_load(const std::string& file_name, uint8_t** file_buffer, uint32_t* file_size);
void file_io_free(uint8_t* file_buffer);
