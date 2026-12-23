// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "Project.hpp"

using namespace tx::primitives;

namespace pe {

class Application {
public:
	Application()
	    : framework(gm::FrameworkParameters{
	          .Window{},
	          .MainLoop{},
	          .Render{ .EnableVSync = false } }),
	      gm() {
		if (!init()) throw std::runtime_error(
			"Failed to initialize Application.");
	}

	void run() {
		framework.run([this]() { update(); },
		              [this]() { render(); },
		              gm::StatManager::ReportFunc);
	}

private:
	bool init() {
		framework.input().mouseLock();
		framework.window().onResize(
		    [this](uvec2 dimension) { gm.resize(dimension); });

		return true;
	}

	gm::Framework framework;
	Game gm;

	void update() { gm.update(framework.input()); }
	void render() { gm.render(); }
};

} // namespace pe

inline int application() {
	try {
		std::cout << "Initializing Application...\n";
		pe::Application app;

		std::cout << "[Status]: Main Loop Starts.\n";
		app.run();
	} catch (const std::exception& e) {
		std::cerr << "[FatalError]: " << e.what() << '\n';
		return 1;
	}

	std::cout << "[Status]: Terminating...\n";
	return 0;
}