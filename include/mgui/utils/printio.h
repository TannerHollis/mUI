#pragma once

// If target is windows or linux
#if defined(WIN32) || defined(__linux__)
#include <iostream> // Add print IO
#include <format>
#else
/*
*	Add custom file IO operations here
*/
#endif

#include "common.h"

#include <string>

template<typename... _args>
void print_io_f(const std::string& text_format, const _args&... args);

void print_io_str(const std::string& text);
