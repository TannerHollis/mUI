#include "utils/printio.h"

using namespace std;



// Template printf function
template<typename... _args>
void print_io_f(const string& text_format, const _args&... args)
{
#if DEBUG_PRINT
	// Format string
	string outString = std::format(text_format, args);
	print_io_str(outString);
#endif
}

// If target is windows or linux
#if defined(WIN32) || defined(__linux__)

// Standard print operation
void print_io_str(const string& text)
{
	cout << text;
}

#else

// Alternative target implementation here
void print_io_str(const string& text)
{
	/*
	*	Add custom print IO operations here
	*/
}
#endif

