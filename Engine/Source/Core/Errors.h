#pragma once

#include "pch.h"

// __debugbreak() is an MSVC-only intrinsic; this project is also built with
// G++ on Linux (see README's "Requirements"), where the portable equivalent
// is a SIGTRAP.
#if defined(_MSC_VER)
	#define FR_DEBUGBREAK() __debugbreak()
#else
	#include <csignal>
	#define FR_DEBUGBREAK() raise(SIGTRAP)
#endif

#define ASSERT(boolean) if (!(boolean)) FR_DEBUGBREAK();
#define GLCALL(func) GLClearError(); func; ASSERT(fr::GLLogCall(#func, __FILE__, __LINE__))

namespace fr {
	extern void GLClearError();
	extern bool GLLogCall(const char* function, const char* file, int line);
}

