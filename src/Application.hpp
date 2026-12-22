// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "Project.hpp"
#include "tx/game.h"
#include "tx/impl/framework/framework.hpp"
#include "tx/impl/framework/parameters.hpp"
#include <stdexcept>

using namespace tx::primitives;

namespace pe {

class Application {
public:
	Application()
	    : framework(tx::gm::FrameworkParameters{
	          .Render{ .EnableVSync = false } }),
	      gm() {
		if (!init()) throw std::runtime_error(
			"Failed to initialize Application.");
	}

	void run() {
		framework.run([this]() { update(); },
		              [this]() { render(); });
	}

private:
	bool init() {
		stbi_set_flip_vertically_on_load(true);
		return true;
	}

	tx::gm::Framework framework;
	Game gm;

	void update() { gm.update(); }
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