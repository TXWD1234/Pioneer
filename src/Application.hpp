// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "Project.hpp"
#include "render_engine.hpp"
#include "tx/impl/io_file.hpp"
#include "tx/impl/utility/rgb.hpp"
#include "utility_dump.hpp"
#include <array>

using namespace tx::primitives;

namespace pe {

class Application {
private:
	struct TerminateGLFW {
		~TerminateGLFW() {
			glfwTerminate();
		}
	} m_glfwTerminator;

private:
	struct UpdateFunc {
		Application* ptr;
		inline void operator()() {
			ptr->update();
		}
	};
	struct RenderFunc {
		Application* ptr;
		inline void operator()() {
			ptr->render();
		}
	};
	std::optional<tx::RE::Framework<
	    re::Mode::FixTickRate | re::Mode::PrintFrameRate,
	    UpdateFunc, RenderFunc>>
	    framework;

	bool initGLFW() {
		std::cout << "Initializing GLFW...\n";
		if (!glfwInit()) {
			std::cerr << "[FatalError]: Failed to init GLFW\n";
			return false;
		}
		return true;
	}
	bool initGLAD() {
		std::cout << "Initializing GLAD...\n";
		if (!gl::init((void*)glfwGetProcAddress)) {
			std::cerr << "[FatalError]: Failed to init GLAD\n";
			return false;
		}
		return true;
	}

	bool m_valid = 0;

public:
	Application() {
		if (!initGLFW()) return;
		framework.emplace(UpdateFunc{ this }, RenderFunc{ this });
		if (!framework) return;
		if (!initGLAD()) return;
		if (!init()) return;
		m_valid = 1;
	}

	void run() { framework->run(); }
	bool valid() const { return m_valid; }

private:
	void onKeyEvent(GLFWwindow* window, int key, int scancode, int action, int mods) {
		if (action == GLFW_PRESS || action == GLFW_REPEAT) {
			switch (key) {
			}
		}
	}

private:
	bool init() {
		tx::glfwSetKeyCallback<Application, &Application::onKeyEvent>(
		    framework->getWindow(), this);
		tx::glBasicSettings();
		stbi_set_flip_vertically_on_load(true);
		glfwSwapInterval(0); // turn off vsync

		gm.emplace();

		return true;
	}

	std::optional<Game> gm;

	void update() { gm->update(); }
	void render() { gm->render(); }
};

} // namespace pe

inline int application() {
	std::cout << "Initializing Application...\n";
	pe::Application app;
	if (!app.valid()) {
		std::cerr << "[FatalError]: Failed to init Application\n";
		return 1;
	}

	std::cout << "[Status]: Main Loop Starts\n";
	app.run();

	std::cout << "[Status]: Terminating...\n";
	return 0;
}