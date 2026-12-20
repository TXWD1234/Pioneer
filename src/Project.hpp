// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/txlib.h"
#include "render_engine.hpp"
#include <bits/stdc++.h>

namespace pe {

class CameraController {
public:
private:
};


// core engine
class Game {
public:
	// ################ Lifetime ################

	Game()
	    : rr(RendererParameters{
	          tx::readWholeFileText("assets/shaders/vertex.vert"),
	          tx::readWholeFileText("assets/shaders/fragment.frag"),
	          64,
	          {} }) {
	}

	Game(const Game& other) = delete;
	Game& operator=(const Game& other) = delete;
	Game(Game&& other) = delete;
	Game& operator=(Game&& other) = delete;

public:
	// ################ Contract Interface ################

	void update() {
		constexpr f32 radius = 0.2f;
		f32 rsin = std::sin(degree);
		f32 rcos = std::cos(degree);

		vertices[1].pos.x = 0.5f + rcos * radius;
		vertices[1].pos.y = 0.5f + rsin * radius;
		vertices[0].pos.x = 0.5f + -rcos * radius;
		vertices[0].pos.y = 0.5f + -rsin * radius;

		vertices[0].normal.x = -rsin;
		vertices[0].normal.y = rcos;
		vertices[1].normal.x = -rsin;
		vertices[1].normal.y = rcos;
		vertices[2].normal.x = -rsin;
		vertices[2].normal.y = rcos;

		degree += degreeIncrement;
	}

	void render() {
		rr.draw(vertices);
	}

private:
	Renderer rr;

private:
	// clang-format off
	std::array<Vertex, 3> vertices = {
		Vertex{vec3(0.5f, 1.0f, 0.75f), vec3{0.0f, 1.0f, 0.0f}, tx::MikuColorBegin.compress()},
		Vertex{vec3(0.5f, 0.0f, 0.75f), vec3{0.0f, 1.0f, 0.0f}, tx::MikuColorBegin.compress()},
		Vertex{vec3(0.5f, 0.5f, 0.25f), vec3{0.0f, 1.0f, 0.0f}, tx::MikuColorBegin.compress()}
	};
	// clang-format on

private:
	f32 degree = 0;
	f32 degreeIncrement = tx::PI / 72;
};
} // namespace pe