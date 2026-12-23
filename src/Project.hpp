// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/txlib.h"
#include "render_engine.hpp"
#include <bits/stdc++.h>
#include <iostream>

namespace pe {
class CameraController {
private:
	using Key = gm::InputKey;

public:
	void update(gm::Input input) {
		vec2 nuv = vec2(std::cos(m_state.rot.x),
		                std::sin(m_state.rot.x));

		if (input.keyDown(Key::W)) {
			m_state.pos += vec3(nuv * 0.02f, 0.0f);
		}
		if (input.keyDown(Key::A)) {
			m_state.pos += vec3(tx::leftPerp(nuv) * 0.02f, 0.0f);
		}
		if (input.keyDown(Key::S)) {
			m_state.pos += vec3(nuv * -0.02f, 0.0f);
		}
		if (input.keyDown(Key::D)) {
			m_state.pos += vec3(tx::rightPerp(nuv) * 0.02f, 0.0f);
		}

		dvec2 mousePos = input.mousePos();
		if (m_state.first) {
			m_state.first = false;
			m_state.prevMousePos = mousePos;
			return;
		}

		dvec2 delta = mousePos - m_state.prevMousePos;
		delta.x = delta.x * -tx::PI * 0.001f;
		delta.y = delta.y * -tx::PI * 0.001f;

		m_state.rot += vec2(delta);

		m_state.prevMousePos = mousePos;
	}

public:
	// ================ Public Interface ================

	vec3 getPos() const { return m_state.pos; }
	vec2 getRotation() const { return m_state.rot; }

private:
	struct State_impl {
		bool first = true;
		dvec2 prevMousePos;

		vec3 pos = { 0.0f, 0.5f, 0.5f }; // position
		vec2 rot; // rotation
	} m_state;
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

	// ================ Main Loop ================

	void update(gm::Input input) {
		// ================ Triangle Spin ================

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

		// ================ Camera Control ================
		cc.update(input);
		rr.cameraSetPos(cc.getPos());
		rr.cameraSetRotation(cc.getRotation());
	}

	void render() {
		rr.draw(vertices);
	}

	// ================ Control ================

	void resize(uvec2 dimension) {
		rr.cameraSetAspect(static_cast<f32>(dimension.x) / dimension.y);
	}

private:
	Renderer rr;
	CameraController cc;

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