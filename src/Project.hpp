// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "infrastructure.hpp"
#include "render_engine.hpp"
#include <vector>

namespace pe {
// =======================================
// **************** World ****************
// =======================================

struct WorldGraph {
	/**
	 * --- World Graph ---
	 * Each room is one node in the graph. The arena-like graph is composed of
	 * first level sub structures describing each node:
	 * [nodeIndex][neighborIndex]...[neighborIndex]
	 * - nodeIndex:     index in m_node
	 * - neighborIndex: index in m_graph, pointing to the nodeIndex of the
	 *                  respective neighbor
	 */

	// room
	struct Node {
		u32 neighborCount;
		u32 w, h;
	};

	std::vector<Node> m_node; // node data buffer
	std::vector<u32> m_graph;
};

struct WorldGeneratorParameters {
	// dimension = (2 ^ dimensionExponent, 2 ^ dimensionExponent)
	u32 DimensionExponent;

	struct Probabilities {
		f32 room = 0.5f;
		f32 branch = 0.5f;
		u32 lengthMin = 2;
		u32 lengthMax = 8;
	} Probability;
};

class WorldGenerator {
	/**
	 * The shape of the world is a square with pow2 sidelen. It contains
	 * connected rooms, forming a graph.
	 */
private:
	using Parameters = WorldGeneratorParameters;

public:
	static WorldGraph generate(Parameters param) {
		return WorldGenerator(param).generate_impl();
	}

private:
	WorldGenerator(Parameters param)
	    : m_source(0x1u << param.DimensionExponent, param.Probability) {
		init_impl();
	}

	WorldGraph generate_impl() {
	}

private:
	struct {
		u32 sidelen;
		Parameters::Probabilities prob;
	} m_source;

	struct Node {
		u32 pos; // position
		// double use:
		// - As end node: previous direction
		// - As start node: current direction
		tx::GridDirection direction;
	};

	struct {
		// buffers
		std::vector<u8> gs;
		std::array<std::vector<Node>, 2> endNode;
		u32 endNodeIndex = 0;

		// context
		std::mt19937 rng;
		std::bernoulli_distribution dist_room; // decide whether a node is a room
		std::bernoulli_distribution dist_branch; // decide whether a node will branch
		std::uniform_int_distribution<u32> dist_length; // decide path length
		tx::uniform_int_distribution_blacklist<u32> dist_dir{ 0, 7 }; // decide branch direction
	} m_state;

private:
	// ================ Helpers ================

	void stateEndNodeSwap_impl() { m_state.endNodeIndex = !m_state.endNodeIndex; }
	std::vector<Node>& stateEndNode_impl() { return m_state.endNode[m_state.endNodeIndex]; }
	std::vector<Node>& stateEndNodeOther_impl() { return m_state.endNode[!m_state.endNodeIndex]; }

	u32 countCellImmediateNeighbor_impl(u32 pos) {
		return bool(m_state.gs[tx::GridDirection::Right.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::Top.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::Left.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::Bottom.ZGridOffset(pos)]);
	}
	u32 countCellDiagonalNeighbor_impl(u32 pos) {
		return bool(m_state.gs[tx::GridDirection::TopRight.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::TopLeft.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::BottomLeft.ZGridOffset(pos)]) +
		       bool(m_state.gs[tx::GridDirection::BottomRight.ZGridOffset(pos)]);
	}
	u32 countCellNeighbor_impl(u32 pos) {
		return countCellDiagonalNeighbor_impl(pos) +
		       countCellImmediateNeighbor_impl(pos);
	}

private:
	void init_impl() {
		alloc_impl();

		tx::randDistAlter(m_state.dist_room, m_source.prob.room);
		tx::randDistAlter(m_state.dist_branch, m_source.prob.branch);
		tx::randDistAlter(m_state.dist_length, m_source.prob.lengthMin,
		                  m_source.prob.lengthMax);
	}
	void alloc_impl() {
		m_state.gs.resize(tx::sq(m_source.sidelen));
	}

private:
	// ================ Generator Simulation ================
	// Generate the world grid system using simulation.

	/**
	 * The simulation is executed in Breadth-First order (BFS).
	 */

	void simulate_impl() {
	}
	void simulateInit_impl() {
		// place initial endNode
		u32 initialPos = m_source.sidelen / 8u;
	}

	void simulateEndNode_impl(Node node) {
		auto& dist = m_state.dist_dir;
		dist.ban(node.direction.index(),
		         node.direction.rotated(1).index(),
		         node.direction.rotated(-1).index());

		u32 branch = 1 + m_state.dist_branch(m_state.rng);
		while (branch-- && dist.availableCount() > 0) simulateBranch_impl(
			Node{ node.pos, tx::GridDirection::fromIndex(
			                    dist.consume(m_state.rng)) });
		dist.unbanAll();
	}

	/// @param node start node
	void simulateBranch_impl(Node node) {
		// march the path
		u32 length = m_state.dist_length(m_state.rng);
		u32 pos = node.pos;
		bool newNode = true;
		for (u32 i = 0; i < length; i++) {
			u32 immediateNeighbor =
			    countCellImmediateNeighbor_impl(
			        pos = node.direction.ZGridOffset(pos));
			// hit something, check
			if (immediateNeighbor != 0) {
				if (immediateNeighbor >= 3) [[unlikely]]
					return; // impossible case; discard the whole branch
				// immediateNeighbor == 1
				// collision, merge with the other branch
				// immediateNeighbor == 2
				// dead end, keep current position but retry
				newNode = immediateNeighbor == 1;
				length = i + 1;
				break;
			}
		}
		// write the branch onto the grid system
		for (u32 i = 0; i < length; i++)
			m_state.gs[node.pos = node.direction.ZGridOffset(node.pos)] = 0xFFu;

		if (newNode) {
		}
	}

private:
	// ================ Simulation Parsing ================
	// Parse the generated world grid system into graph.
};

class World {
public:
private:
};


// ========================================
// **************** Player ****************
// ========================================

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

	Game(gm::Framework& framework)
	    : rr({ tx::readWholeFileText("assets/shaders/vertex.vert"),
		       tx::readWholeFileText("assets/shaders/fragment.frag"),
		       MeshAsset("assets/models/cube.glb") },
		     {}) {
		pe::checkHardwareSupport();

		framework.input().mouseLock();
		framework.input().onKey(
		    [this](gm::InputKey key, gm::InputAction action, gm::InputMod mod) {
			    static bool flash = false;
			    static bool flasha = false;
			    static constexpr f32 factor = 4.0f;
			    if (action == gm::InputAction::Release) return;
			    using enum gm::InputKey;
			    switch (key) {
			    case Left:
				    if (tx::enumIncludeAny(mod, gm::InputMod::Alt))
					    rrState.lighting.constantFactor *= 1.1f;
				    else
					    rrState.lighting.intensity /= 1.1f;
				    break;
			    case Right:
				    if (tx::enumIncludeAny(mod, gm::InputMod::Alt))
					    rrState.lighting.constantFactor /= 1.1f;
				    else
					    rrState.lighting.intensity *= 1.1f;
				    break;
			    case Up:
				    if (tx::enumIncludeAny(mod, gm::InputMod::Alt))
					    rrState.lighting.quadraticFactor /= 1.1f;
				    else
					    rrState.lighting.linearFactor /= 1.1f;
				    break;
			    case Down:
				    if (tx::enumIncludeAny(mod, gm::InputMod::Alt))
					    rrState.lighting.quadraticFactor *= 1.1f;
				    else
					    rrState.lighting.linearFactor *= 1.1f;
				    break;
			    case Enter:
				    rrState.lighting = {};
				    break;
			    case Space:
				    if (!tx::enumIncludeAny(mod, gm::InputMod::Alt)) {
					    if (flasha) {
						    rrState.lighting.intensity /= factor;
						    rrState.lighting.constantFactor *= factor;
					    } else {
						    rrState.lighting.intensity *= factor;
						    rrState.lighting.constantFactor /= factor;
					    }
					    flasha = !flasha;
				    } else {
					    if (flash) {
						    rrState.lighting.linearFactor *= factor;
						    rrState.lighting.quadraticFactor *= factor;
					    } else {
						    rrState.lighting.linearFactor /= factor;
						    rrState.lighting.quadraticFactor /= factor;
					    }
					    flash = !flash;
				    }
				    break;
			    default: break;
			    }
		    });
		framework.window().onResize([this](uvec2 dimension) {
			rrState.camera.aspect =
			    static_cast<f32>(dimension.x) / dimension.y;
		});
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
		rrState.camera.pos = player.getPos();
		rrState.camera.rot = player.getRot();
		rr.update(rrState);
	}

	void render() {
		rr.draw(1, [](MeshRenderer::DrawRegister& draw) {
			draw.model(0, [](MeshRenderer::ModelDrawRegister& draw) {
				draw.instance(MeshRenderer::findInstanceTransformation(
				    { 0.0f, 0.0f, 0.0f }, {}, { 4.0f, 4.0f, 100.0f }));
			});
		});
	}

private:
	MeshRenderer rr;
	Player player;

	MeshRendererParameters rrState;
};
} // namespace pe