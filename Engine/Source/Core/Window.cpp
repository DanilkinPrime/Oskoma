#include "pch.h"

#include "Window.h"
#include "Core/Log.h"

#include <cstdio>
#include <cstdlib>

namespace fr {
	static void Fail(const char* message) {
		std::fprintf(stderr, "%s\n", message);
#ifdef _WIN32
		MessageBoxA(nullptr, message, "Fractal Engine", MB_OK | MB_ICONERROR);
#endif
		std::exit(EXIT_FAILURE);
	}

	FRWindow::FRWindow(const FRchar* title) {
		INFO("Creating Window...");
		glfwInit();
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

		auto vMode = glfwGetVideoMode(glfwGetPrimaryMonitor());

		glfwWindowHint(GLFW_SAMPLES, 4);
		glfwWindowHint(GLFW_MAXIMIZED, GL_TRUE);
		glfwWindowHint(GLFW_RED_BITS, vMode->redBits);
		glfwWindowHint(GLFW_BLUE_BITS, vMode->blueBits);
		glfwWindowHint(GLFW_GREEN_BITS, vMode->greenBits);
		glfwWindowHint(GLFW_REFRESH_RATE, vMode->refreshRate);

		window = glfwCreateWindow(Size->x, Size->y, title, nullptr, nullptr);
		if (!window) {
			const char* error = nullptr;
			glfwGetError(&error);
			Fail(error ? error : "Failed to create window");
		}
		glfwMakeContextCurrent(window);

		// Must not be inside assert(): Release builds remove assert completely.
		if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
			Fail("Failed to load OpenGL functions");
		if (!GLAD_GL_VERSION_3_3)
			Fail(reinterpret_cast<const char*>(glGetString(GL_VERSION))); // shows the version you got

		GLCALL(glEnable(GL_STENCIL_TEST));
		GLCALL(glEnable(GL_DEPTH_TEST));
		GLCALL(glEnable(GL_MULTISAMPLE))

		shadowBuffer = new DepthBuffer(1024, 1024);
		outputBuffer = new SamplerBuffer(Size->x, Size->y);
		GLCALL(glViewport(0, 0, Size->x, Size->y));
	}
}
