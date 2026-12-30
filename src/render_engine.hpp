// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "mesh_asset.hpp"
#include "tx/math.h"
#include "tx/graphics.h"
#include <span>
#include <string_view>
#include <stdexcept>
#include <cmath>

namespace pe {
using namespace tx::primitives;

struct MeshRendererConstructionParameters {
	std::string_view vertSource;
	std::string_view fragSource;
	MeshAsset meshAsset;
};
struct MeshRendererParameters {
	struct Camera {
		f32 near = 0.1f;
		f32 far = 64.0f;
		f32 fov = tx::HALF_PI;
		f32 aspect = 1.0f;

		vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
		vec2 rot = vec2{ 0.0f, 0.0f };
	} camera;

	// global lighting
	struct Lighting {
		f32 intensity = 16.0f;
		f32 constantFactor = 16.0f;
		f32 linearFactor = 4.0f;
		f32 quadraticFactor = 0.1f;
	} lighting;

	struct Spotlight {
		vec3 pos = vec3{ 0.3f, -0.8f, -0.75f }; // relative to cam pos
		tx::RGB tint = tx::MikuColorEnd;
		//tx::RGB tint = tx::White;
		f32 theta = tx::PI / 12.0f;
		f32 edge = tx::PI / 8.0f;
		f32 speed = 0.2f;
		f32 intensity = 0.6f;
	} spotlight;
};

// main 3D renderer
class MeshRenderer {
private:
	using Material = MeshAsset::Material;
	using Parameters = MeshRendererParameters;

public:
	MeshRenderer(MeshRendererConstructionParameters cparam,
	             MeshRendererParameters param)
	    : m_shader([&cparam] {
		      std::optional<re::ShaderProgram> program = re::buildShader(
		          cparam.vertSource, cparam.fragSource);
		      if (!program) throw std::runtime_error("Failed to build shaders.");
		      return std::move(*program);
	      }()),
	      dcm(m_shader),
	      m_mesh(std::move(cparam.meshAsset)),
	      m_staticBuffers([this] {
		      auto buffers = m_mesh.buffers();
		      return StaticBuffers_impl{
			      re::SBO<u32>(buffers.IndexBuffer.size(), buffers.IndexBuffer.data()),
			      // clang-format off
			      re::SSSBO<vec3>::    upload(PositionSSBOBinding     , buffers.PositionBuffer     ),
			      re::SSSBO<vec3>::    upload(NormalSSBOBinding       , buffers.NormalBuffer       ),
			      re::SSSBO<vec2>::    upload(UVSSBOBinding           , buffers.UVBuffer           ),
			      re::SSSBO<Material>::upload(MaterialSSBOBinding     , buffers.MaterialBuffer     ),
			      re::SSSBO<u32>::     upload(MeshNodeIndexSSBOBinding, buffers.MeshNodeIndexBuffer),
			      re::SSSBO<u32>::     upload(MeshNodeSSBOBinding     , buffers.MeshNodeBuffer     ),
			      re::SSSBO<mat4>::    upload(NodeMatrixSSBOBinding   , buffers.NodeMatrixBuffer   ),
			      re::SSSBO<u32>::     upload(MeshMaterialSSBOBinding , buffers.MeshMaterialBuffer )
			      // clang-format on
		      };
	      }()) {
		m_camUniform.binding = CameraUniformBinding;
		m_envUniform.binding = EnvironmentUniformBinding;

		// ---------------- State Init ----------------

		update(param);

		// ---------------- Buffer State Init ----------------

		dcm.setIndexBuffer(m_staticBuffers.IndexBuffer.id());
		m_mesh.releaseBuffers();
	}

public:
	// ================ Public Interface ================

	// ---------------- Draw ----------------

	struct ModelDrawRegister {
		friend class MeshRenderer;

	public:
		void instance(mat4 transformation) {
			instanceMatrix[instanceCount++] = transformation;
		}

	private:
		std::span<mat4> instanceMatrix;
		u32 instanceCount = 0;

		ModelDrawRegister(std::span<mat4> instanceMatrixBuffer)
		    : instanceMatrix(instanceMatrixBuffer) {}
	};

	struct DrawRegister {
		friend class MeshRenderer;

	public:
		/**
	 	 * For performances reasons, model draws are in batch.
	 	 * All instances of one model must be drawn at once, and within a same
	 	 * frame a model cannot be drawn twice.
	 	 */
		template <std::invocable<ModelDrawRegister&> Func>
		void model(u32 modelIndex, Func&& f) {
			ModelDrawRegister reg{ instanceMatrix.subspan(instanceHead) };
			f(reg);
			instanceHead += reg.instanceCount;
			rr->m_modelInstruction.push_back(ModelInstruction{
			    modelIndex, reg.instanceCount });
		}

	private:
		MeshRenderer* rr;
		std::span<mat4> instanceMatrix;
		u32 instanceHead = 0;

		DrawRegister(MeshRenderer* parent, std::span<mat4> instanceMatrixBuffer)
		    : rr(parent), instanceMatrix(instanceMatrixBuffer) {}
	};

	/**
	 * @param instanceCount is the aggregate amount of all entities to be drawn
	 *                      in this frame
	 */
	template <std::invocable<DrawRegister&> Func>
	void draw(u32 instanceCount, Func&& f) {
		if (instanceCount == 0) return;
		m_instanceMatrixBuffer.sync(
		    instanceCount, InstanceMatrixSSBOBinding,
		    re::FMSubmiter{ fm }, re::FMSubmiter{ fm },
		    [this, &f](std::span<mat4> buffer) {
			    DrawRegister reg{ this, buffer };
			    f(reg);
		    });
		draw_impl();
		m_modelInstruction.clear();
	}

	// ---------------- Transformation ----------------

	static mat4 findInstanceTransformation(vec3 pos, vec3 rot = {}, vec3 scale = { 1.0f, 1.0f, 1.0f }) {
		return tx::matrix::translate(pos) *
		       tx::matrix::rotateZ(rot.z) *
		       tx::matrix::rotateY(rot.y) *
		       tx::matrix::rotateX(rot.x) *
		       tx::matrix::scale(scale);
	}

	// ---------------- State ----------------

	void update(const Parameters& param) { update_impl(param); }

private:
	// ================ Render Instructions ================

	struct ModelInstruction {
		u32 modelIndex;
		u32 instanceCount;
	};
	std::vector<ModelInstruction> m_modelInstruction;

private:
	// ================ Render Context ================

	re::ShaderProgram m_shader;

	re::MDIDCM dcm;
	re::FM fm;

	struct alignas(16) CameraUniform {
		mat4 transformation;
		vec3 pos;
	};
	re::UniformObject<CameraUniform> m_camUniform;
	struct alignas(16) EnvUniform {
		MeshRendererParameters::Lighting lighting;
		struct {
			vec3 pos;
			f32 inner;
			vec3 normal;
			f32 outer;
			tx::RGB tint;
			f32 intensity;
		} spotlight;
	};
	re::UniformObject<EnvUniform> m_envUniform;

	MeshAsset m_mesh;
	using Command = re::MDIDCM::Command;
	re::RBO<Command> m_commandBuffer;
	re::SSBO<mat4> m_instanceMatrixBuffer;

	struct StaticBuffers_impl {
		// clang-format off
		re::SBO<u32>        IndexBuffer;
		re::SSSBO<vec3>     PositionBuffer;
		re::SSSBO<vec3>     NormalBuffer;
		re::SSSBO<vec2>     UVBuffer;
		re::SSSBO<Material> MaterialBuffer;
		re::SSSBO<u32>      MeshNodeIndexBuffer;
		re::SSSBO<u32>      MeshNodeBuffer;
		re::SSSBO<mat4>     NodeMatrixBuffer;
		re::SSSBO<u32>      MeshMaterialBuffer;
		// clang-format on
	} m_staticBuffers;

private:
	// ================ Bindings ================

	// clang-format off
	static constexpr u32 CameraUniformBinding      = 0;
	static constexpr u32 EnvironmentUniformBinding = 1;
	
	static constexpr u32 InstanceMatrixSSBOBinding = 0;
	static constexpr u32 PositionSSBOBinding       = 1;
	static constexpr u32 NormalSSBOBinding         = 2;
	static constexpr u32 UVSSBOBinding             = 3;
	static constexpr u32 MaterialSSBOBinding       = 4;
	static constexpr u32 MeshNodeIndexSSBOBinding  = 5;
	static constexpr u32 MeshNodeSSBOBinding       = 6;
	static constexpr u32 NodeMatrixSSBOBinding     = 7;
	static constexpr u32 MeshMaterialSSBOBinding   = 8;
	// clang-format on

private:
	// ================ Draw Call Implementation ================

	/**
	 * All meshes emit a draw command regardless their model are instructed to
	 * be drawn or not.
	 * The reason for that is to preserve the meshIndex parameter from glDrawID.
	 */

	void draw_impl() {
		// compose command buffer
		tx::IndexRange range = m_commandBuffer.push(
		    m_mesh.meta().model.meshIndex.back(), re::FMSubmiter{ fm }, re::FMSubmiter{ fm },
		    [this](std::span<Command> buffer) { commandBufferCompose_impl(buffer); });

		m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
		m_envUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
		dcm.draw(m_commandBuffer.id(), range.offset, range.size);
		fm.update();
	}

	void commandBufferCompose_impl(std::span<Command> buffer) {
		std::fill(buffer.begin(), buffer.end(), Command{});

		u32 instanceHead = 0;
		for (ModelInstruction instruction : m_modelInstruction) {
			tx::IndexRange meshRange = tx::psaRange(
			    m_mesh.meta().model.meshIndex, instruction.modelIndex);
			for (u32 meshIndex = meshRange.begin();
			     meshIndex < meshRange.end(); meshIndex++) {
				buffer[meshIndex] = commandBufferComposeMesh_impl(
				    meshIndex, instanceHead, instruction.instanceCount);
			}
			instanceHead += instruction.instanceCount;
		}
	}
	Command commandBufferComposeMesh_impl(u32 meshIndex, u32 instanceHead, u32 instanceCount) {
		tx::IndexRange vRange = tx::psaRange(m_mesh.meta().mesh.vertexIndex, meshIndex);
		tx::IndexRange iRange = tx::psaRange(m_mesh.meta().mesh.indexIndex, meshIndex);
		tx::IndexRange nRange = tx::psaRange(m_mesh.meta().mesh.nodeIndex, meshIndex);
		return Command{
			.count = iRange.size,
			.instanceCount = nRange.size * instanceCount,
			.indexBegin = iRange.offset,
			.vertexBegin = static_cast<i32>(vRange.offset),
			.parameter = instanceHead
		};
	}

private:
	// ================ Update ================
	// uniform update

	struct CameraState {
		vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
		vec3 forward = vec3{ 1.0f, 0.0f, 0.0f }; // x axis
		vec3 left = vec3{ 0.0f, 1.0f, 0.0f }; // y axis
		vec3 up = vec3{ 0.0f, 0.0f, 1.0f }; // z axis
		f32 zclipA, zclipB;
		f32 fovCoefx; // 1 / tan(fov/2) / aspect
		f32 fovCoefy; // 1 / tan(fov/2)
	};

	void update_impl(const Parameters& param) {
		CameraState camera = updateCameraState_impl(param.camera);

		m_camUniform.transformation =
		    findPerspectiveMatrix_impl(camera) * findViewMatrix_impl(camera);
		m_camUniform.pos = param.camera.pos;

		m_envUniform.lighting = param.lighting;

		m_envUniform.spotlight.pos = findCamRelPos_impl(
		    camera, param.spotlight.pos);
		m_envUniform.spotlight.normal = tx::normalize(tx::lerp(
		    m_envUniform.spotlight.normal, camera.forward, param.spotlight.speed));
		m_envUniform.spotlight.inner =
		    std::cos(param.spotlight.theta * 0.5f);
		m_envUniform.spotlight.outer =
		    std::cos((param.spotlight.theta + param.spotlight.edge) * 0.5f);
		m_envUniform.spotlight.tint = param.spotlight.tint;
		m_envUniform.spotlight.intensity = param.spotlight.intensity;
	}

	static CameraState updateCameraState_impl(const Parameters::Camera& param) {
		CameraState s{
			.pos = param.pos,
			.zclipA = clipFindA_impl(param.near, param.far),
			.zclipB = clipFindB_impl(param.near, param.far),
			.fovCoefx = clipFindFovCoef_impl(param.fov) / param.aspect,
			.fovCoefy = clipFindFovCoef_impl(param.fov)
		};
		rotate_impl(s, param.rot);
		return s;
	}

	static vec3 findCamRelPos_impl(const CameraState& s, vec3 delta) {
		return s.pos + s.forward * delta.x + s.left * delta.y + s.up * delta.z;
	}
	static mat4 findViewMatrix_impl(const CameraState& s) {
		// clang-format off
		return mat4::fromRows(
			vec4{-s.left   .x, -s.left   .y, -s.left   .z,  tx::dot(s.left   , s.pos)},
		    vec4{ s.up     .x,  s.up     .y,  s.up     .z, -tx::dot(s.up     , s.pos)},
		    vec4{ s.forward.x,  s.forward.y,  s.forward.z, -tx::dot(s.forward, s.pos)},
		    vec4{           0,            0,            0,                          1});
		// clang-format on
	}
	static mat4 findPerspectiveMatrix_impl(const CameraState& s) {
		// clang-format off
		return mat4::fromRows(
			vec4{ s.fovCoefx, 0         , 0       , 0        },
		    vec4{ 0         , s.fovCoefy, 0       , 0        },
		    vec4{ 0         , 0         , s.zclipA, s.zclipB },
		    vec4{ 0         , 0         , 1       , 0        });
		// clang-format on
	}

	static void rotate_impl(CameraState& s, vec2 angle) {
		f32 sinh = std::sin(angle.x);
		f32 cosh = std::cos(angle.x);
		f32 sinv = std::sin(angle.y);
		f32 cosv = std::cos(angle.y);

		s.left = vec3{ -sinh, cosh, 0.0f };
		s.forward = vec3{ cosh * cosv, sinh * cosv, sinv };
		s.up = vec3{ cosh * -sinv, sinh * -sinv, cosv };
	}

	static f32 clipFindA_impl(f32 n, f32 f) {
		return (f + n) / (f - n);
	}
	static f32 clipFindB_impl(f32 n, f32 f) {
		return -2 * f * n / (f - n);
	}

	static f32 clipFindFovCoef_impl(f32 fov) {
		return 1.0f / std::tan(fov * 0.5f);
	}
};

struct GSRendererConstructionParameters {
	std::string_view vertSource;
	std::string_view fragSource;
};
#include "tx/zgrid.hpp"

// temporary grid system renderer
class GSRenderer {
public:
	GSRenderer(GSRendererConstructionParameters cparam)
	    : m_shader([&cparam] {
		      std::optional<re::ShaderProgram> program = re::buildShader(
		          cparam.vertSource, cparam.fragSource);
		      if (!program) throw std::runtime_error("Failed to build shaders.");
		      return std::move(*program);
	      }()),
	      dcm(m_shader) {}

public:
	// ================ Public Interface ================

	void draw(std::span<u8> gs) {
		draw_impl(gs);
	}

private:
	// ================ Render Instructions ================

	struct ModelInstruction {
		u32 modelIndex;
		u32 instanceCount;
	};
	std::vector<ModelInstruction> m_modelInstruction;

private:
	// ================ Render Context ================

	re::ShaderProgram m_shader;

	re::SDCM dcm;
	re::FM fm;

	struct Vertex {
		vec2 pos;
		u32 boolean;
	};

	re::SSBO<Vertex> vertexBuffer;

private:
	// ================ Draw Call Implementation ================

	void draw_impl(std::span<u8> gs) {
		vertexBuffer.sync(
		    gs.size() * 6, 0,
		    re::FMSubmiter{ fm }, re::FMSubmiter{ fm },
		    [gs, this](std::span<Vertex> buffer) {
			    u32 sidelen = std::sqrt(gs.size());
			    f32 cellSidelen = 2.0f / sidelen;

			    u32 head = 0;
			    for (u32 i = 0; i < gs.size(); i++) {
				    drawGrid_impl(buffer, head, tx::ZGridToPos(i), cellSidelen, gs[i]);
			    }
		    });

		dcm.draw();
		fm.update();
	}

	void drawGrid_impl(std::span<Vertex> buffer, u32& head, uvec2 pos, f32 cellSidelen, bool boolean) {
		buffer[head++] = { vec2(pos.x, pos.y) * cellSidelen - vec2(1.0f, 1.0f), boolean };
		buffer[head++] = { vec2(pos.x + 1, pos.y) * cellSidelen - vec2(1.0f, 1.0f), boolean };
		buffer[head++] = { vec2(pos.x, pos.y + 1) * cellSidelen - vec2(1.0f, 1.0f), boolean };
		buffer[head++] = { vec2(pos.x + 1, pos.y) * cellSidelen - vec2(1.0f, 1.0f), boolean };
		buffer[head++] = { vec2(pos.x, pos.y + 1) * cellSidelen - vec2(1.0f, 1.0f), boolean };
		buffer[head++] = { vec2(pos.x + 1, pos.y + 1) * cellSidelen - vec2(1.0f, 1.0f), boolean };
	}
};
} // namespace pe