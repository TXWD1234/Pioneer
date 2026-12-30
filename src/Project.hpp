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

	std::vector<u8> whatever;
};

struct WorldGeneratorParameters {
	// dimension = (2 ^ dimensionExponent, 2 ^ dimensionExponent)
	u32 DimensionExponent;

	struct Probabilities {
		f32 room = 0.5f;
		f32 branch = 0.5f;
		f32 secondBranch = 0.5f;
		u32 lengthMin = 6;
		u32 lengthMax = 8;
		f32 scaleFactor1 = 10; // describe the change of probabilities over time
		f32 scaleFactor2 = 5; // describe the change of probabilities over time
		/**
		 * a_actual = scaleFactor1 * a_set / (iterationCount + scaleFactor2)
		 */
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
		simulate_impl();
		return WorldGraph{ .whatever = std::move(m_state.gs) };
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

		// state
		u32 iterationCount = 0;

		// dist
		std::mt19937 rng{ std::random_device{}() };
		std::bernoulli_distribution dist_room; // decide whether a node is a room
		std::bernoulli_distribution dist_branch; // decide whether a node will branch
		std::bernoulli_distribution dist_secondBranch; // decide whether a node will branch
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

	template <class T>
	T scaleProb_impl(T set) {
		return m_source.prob.scaleFactor1 * static_cast<f32>(set) /
		       (m_state.iterationCount + m_source.prob.scaleFactor2);
	}

private:
	void init_impl() {
		alloc_impl();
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
		// dist init
		simulateUpdateDist_impl();

		// gs init
		u32 initialPos = tx::ZGridToIndex(uvec2{
		    m_source.sidelen / 2u, m_source.sidelen / 8u });
		m_state.gs[initialPos] = 0xFFu;
		simulateBranch_impl(Node{ initialPos, tx::GridDirection::Top });
		stateEndNodeSwap_impl();

		// simulation
		while (!stateEndNode_impl().empty())
			simulateIteration_impl();
		drawGS_impl();
	}
	void simulateUpdateDist_impl() {
		tx::randDistAlter(m_state.dist_branch, scaleProb_impl(m_source.prob.branch));
		tx::randDistAlter(m_state.dist_secondBranch, scaleProb_impl(m_source.prob.secondBranch));
		tx::randDistAlter(m_state.dist_length, scaleProb_impl(m_source.prob.lengthMin),
		                  scaleProb_impl(m_source.prob.lengthMax));
	}

	void simulateIteration_impl() {
		for (Node i : stateEndNode_impl()) {
			//drawGS_impl();
			simulateEndNode_impl(i);
		}
		stateEndNode_impl().clear();
		stateEndNodeSwap_impl();
		m_state.iterationCount++;
		simulateUpdateDist_impl();
	}

	// debug
	void drawGS_impl() {
		u32 yComponent = 0;

		for (u32 i = 0; i < m_source.sidelen; i++) {
			u32 xComponent = 0;
			for (u32 j = 0; j < m_source.sidelen; j++) {
				std::cout << (m_state.gs[xComponent | yComponent] ? 'X' : '.') << ' ';
				xComponent = tx::ZGridIndexComponentAddX(xComponent, 1);
			}
			std::cout << '\n';
			yComponent = tx::ZGridIndexComponentAddY(yComponent, 1);
		}
		printParameters();
		std::cin.get();
	}
	// debug
	void printParameters() {
		std::cout
		    << scaleProb_impl(m_source.prob.branch) << ' '
		    << scaleProb_impl(m_source.prob.secondBranch) << ' '
		    << scaleProb_impl(m_source.prob.lengthMin) << ' '
		    << scaleProb_impl(m_source.prob.lengthMax) << '\n';
	}

	void simulateEndNode_impl(Node node) {
		/**
		 * excluding:
		 * node.direction             // self
		 * node.direction.rotated(4)  // opposite
		 * node.direction.rotated(1)  // adjacent
		 * node.direction.rotated(-1) // adjacent
		 */
		std::array<tx::GridDirection, 4> candidates{
			node.direction.rotated(1),
			node.direction.rotated(2),
			node.direction.rotated(-1),
			node.direction.rotated(-2)
		};
		tx::RandDistConsume dist(std::span(
		    candidates.begin(), candidates.end()));

		u32 branch = 1 + m_state.dist_branch(m_state.rng) +
		             m_state.dist_secondBranch(m_state.rng);
		while (branch-- && dist.availableCount() > 0)
			simulateBranch_impl(Node{ node.pos, dist(m_state.rng) });
	}

	/// @param node start node
	void simulateBranch_impl(Node node) {
		m_state.gs[node.pos] = 0;
		// march the path
		u32 length = m_state.dist_length(m_state.rng);
		u32 pos = node.pos;
		bool newNode = true;
		for (u32 i = 0; i < length; i++) {
			pos = node.direction.ZGridOffset(pos);

			// bound check & overlap check
			// check the next step
			// < 0 will wrap around to 0xFFFF
			u32 nextPos = node.direction.ZGridOffset(pos);
			uvec2 nextVec = tx::ZGridToPos(nextPos);
			if (nextVec.x >= m_source.sidelen || nextVec.y >= m_source.sidelen ||
			    m_state.gs[nextPos]) {
				// out of bound, stop
				newNode = false;
				length = i + 1;
				break;
			}

			// neighbor check
			u32 immediateNeighbor =
			    countCellImmediateNeighbor_impl(pos);
			// hit something, check
			if (immediateNeighbor != 0) {
				if (immediateNeighbor >= 3) [[unlikely]] {
					// impossible case; discard the whole branch
					m_state.gs[node.pos] = 0xFF;
					return;
				}
				// immediateNeighbor == 1
				// collision, merge with the other branch
				// immediateNeighbor == 2
				// dead end, keep current position but retry
				newNode = immediateNeighbor != 1;
				length = i + 1;
				break;
			}
		}

		// write the branch onto the grid system
		m_state.gs[node.pos] = 0xFF;
		for (u32 i = 0; i < length; i++)
			m_state.gs[node.pos = node.direction.ZGridOffset(node.pos)] = 0xFFu;
		// start new node
		if (newNode) stateEndNodeOther_impl().push_back(node);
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