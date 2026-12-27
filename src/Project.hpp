// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/impl/geom_utils.hpp"
#include "tx/txlib.h"
#include "render_engine.hpp"
#include <bits/stdc++.h>

namespace pe {
class CameraController {
private:
	using enum gm::InputKey;

public:
	void update(gm::Input input) {
		// ---------------- Movement ----------------

		vec2 nuv = vec2(std::cos(State.rot.x),
		                std::sin(State.rot.x));
		State.mov = {};

		if (input.keyDown(W)) {
			State.mov += vec2(nuv);
		}
		if (input.keyDown(A)) {
			State.mov += vec2(tx::leftPerp(nuv));
		}
		if (input.keyDown(S)) {
			State.mov += vec2(-nuv);
		}
		if (input.keyDown(D)) {
			State.mov += vec2(tx::rightPerp(nuv));
		}

		f32 dist = tx::length(State.mov);
		if (dist != 0.0f) State.mov = tx::normalize(State.mov);

		// ---------------- Rotation ----------------

		dvec2 delta = input.mouseDelta();
		delta.x = delta.x * -tx::PI * 0.001f;
		delta.y = delta.y * -tx::PI * 0.001f;
		State.rot += vec2(delta);
		State.rot.y = std::clamp(State.rot.y, -0.5f * tx::PI, 0.5f * tx::PI);
	}

public:
	struct State_t {
		vec2 mov = { 0.0f, 0.0f }; // movement direction
		vec2 rot; // rotation
	} State;
};

class Player {
public:
	// ================ Contract Interface ================

	void update(gm::Input input) {
		cc.update(input);
		m_state.pos += cc.State.mov * m_state.speed;
	}

public:
	// ================ Public Interface ================

	vec3 getPos() const { return vec3(m_state.pos, State_impl::Height); }
	vec2 getRot() const { return cc.State.rot; }

private:
	// ================ Members ================

	struct State_impl {
		static constexpr f32 Height = 0.5f;
		f32 speed = 0.02f;
		vec2 pos = { 0.0f, 0.5f };
	} m_state;

private:
	// ================ Components ================

	CameraController cc;
};


// core engine
class Game {
public:
	// ################ Lifetime ################

	Game()
	    : rr(MeshRendererParameters{
	          tx::readWholeFileText("assets/shaders/vertex.vert"),
	          tx::readWholeFileText("assets/shaders/fragment.frag"),
	          {},
	          MeshAsset("assets/models/cube.glb") }) {
	}

	Game(const Game& other) = delete;
	Game& operator=(const Game& other) = delete;
	Game(Game&& other) = delete;
	Game& operator=(Game&& other) = delete;

public:
	// ################ Contract Interface ################

	// ================ Main Loop ================

	void update(gm::Input input) {
		// ================ Player ================

		player.update(input);
		rr.cameraSetPos(player.getPos());
		rr.cameraSetRotation(player.getRot());
	}

	void render() {
		rr.draw(1, [](MeshRenderer::DrawRegister& draw) {
			draw.model(0, [](MeshRenderer::ModelDrawRegister& draw) {
				draw.instance(MeshRenderer::findInstanceTransformation(
				    { 0.0f, 0.0f, 0.0f }, {}, { 4.0f, 4.0f, 100.0f }));
			});
		});
	}

	// ================ Control ================

	void resize(uvec2 dimension) {
		rr.cameraSetAspect(static_cast<f32>(dimension.x) / dimension.y);
	}

private:
	MeshRenderer rr;
	Player player;
};
} // namespace pe