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

struct MeshRendererParameters {
	std::string_view vertSource;
	std::string_view fragSource;
	MeshAsset meshAsset;

	struct Camera {
		f32 near = 0.1f;
		f32 far = 64.0f;
		f32 fov = tx::HALF_PI;
		f32 aspect = 1.0f;
	} camera;

	// global lighting
	struct Lighting {
		f32 intensity = 16.0f;
		f32 constantFactor = 16.0f;
		f32 linearFactor = 4.0f;
		f32 quadraticFactor = 0.1f;
	};

	struct Spotlight {
		vec3 pos = vec3{ 0.3f, -0.8f, -0.75f }; // relative to cam pos
		f32 theta = tx::PI / 12.0f;
		f32 edge = tx::PI / 8.0f;
	} spotlight;
};

// main 3D renderer
class MeshRenderer {
private:
	using Material = MeshAsset::Material;

public:
	MeshRenderer(MeshRendererParameters param)
	    : m_shader([&param] {
		      std::optional<re::ShaderProgram> program = re::buildShader(
		          param.vertSource, param.fragSource);
		      if (!program) throw std::runtime_error("Failed to build shaders.");
		      return std::move(*program);
	      }()),
	      dcm(m_shader),
	      m_mesh(std::move(param.meshAsset)),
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

		m_state.camera.fovCoefy = clipFindFovCoef_impl(param.camera.fov);
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / param.camera.aspect;
		m_state.camera.zclipA = clipFindA_impl(param.camera.near, param.camera.far);
		m_state.camera.zclipB = clipFindB_impl(param.camera.near, param.camera.far);

		m_state.env.spotlight.pos = param.spotlight.pos;
		m_state.env.spotlight.edge = param.spotlight.edge;
		m_state.env.spotlight.theta = param.spotlight.theta;

		updateUniform_impl();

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

	void cameraSetPos(vec3 pos) { m_state.camera.pos = pos; }
	// angle.x is horizontal rotation, range: [0, 2pi]
	// angle.y is vertical rotation, unit: [-pi/2, pi/2]
	void cameraSetRotation(vec2 angle) { rotate_impl(angle); }
	void cameraSetFov(f32 fov) { m_state.camera.fovCoefy = clipFindFovCoef_impl(fov); }
	/// @param aspect ratio of width to height (w / h)
	void cameraSetAspect(f32 aspect) {
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / aspect;
	}

	/**
	 * Lighting Formula:
	 * intensity / (constantFactor + linearFactor * dist + quadraticFactor * dist * dist)
	 */
	void lightingSetIntensity(f32 intensity) { m_state.env.lighting.intensity = intensity; }
	void lightingSetConstantFactor(f32 constantFactor) { m_state.env.lighting.constantFactor = constantFactor; }
	void lightingSetLinearFactor(f32 linearFactor) { m_state.env.lighting.linearFactor = linearFactor; }
	void lightingSetQuadraticFactor(f32 quadraticFactor) { m_state.env.lighting.quadraticFactor = quadraticFactor; }

	// position of the light source, relative to cam pos
	void spotlightSetPos(vec3 pos) { m_state.env.spotlight.pos = pos; }
	// spotlight soft edge angle, include interior angle
	void spotlightSetEdge(f32 edge) { m_state.env.spotlight.edge = edge; }
	// spotlight interior angle, *how wide the beam is*
	void spotlightSetTheta(f32 theta) { m_state.env.spotlight.theta = theta; }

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
		} spotlight;
	};
	re::UniformObject<EnvUniform> m_envUniform;

	MeshAsset m_mesh;
	using Command = re::MDIDCM::Command;
	re::RBO<Command> m_commandBuffer;
	re::SSBO<mat4> m_instanceMatrixBuffer;

	struct {
		struct {
			vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
			vec2 rot = vec2{ 0.0f, 0.0f };
			vec3 forward = vec3{ 1.0f, 0.0f, 0.0f }; // x axis
			vec3 left = vec3{ 0.0f, 1.0f, 0.0f }; // y axis
			vec3 up = vec3{ 0.0f, 0.0f, 1.0f }; // z axis
			f32 zclipA, zclipB;
			f32 fovCoefx; // 1 / tan(fov/2) / aspect
			f32 fovCoefy; // 1 / tan(fov/2)
		} camera;
		struct {
			MeshRendererParameters::Lighting lighting;
			struct {
				//vec3 pos = vec3{ 0.0f, 0.0f, 2.0f }; // relative to cam pos
				vec3 pos = vec3{ 0.3f, -0.8f, -0.75f }; // relative to cam pos
				//vec3 pos = vec3{ 0.0f, 0.0f, 0.0f }; // relative to cam pos
				f32 theta = tx::PI / 12.0f;
				f32 edge = tx::PI / 8.0f;
			} spotlight;
		} env;
	} m_state; // more like user end config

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

		updateUniform_impl();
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

	void updateUniform_impl() {
		m_camUniform.transformation =
		    findPerspectiveMatrix_impl() * findViewMatrix_impl();
		m_camUniform.pos = m_state.camera.pos;
		m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });

		m_envUniform.lighting = m_state.env.lighting;

		m_envUniform.spotlight.pos = findCamRelPos_impl(
		    m_state.env.spotlight.pos);
		m_envUniform.spotlight.normal = tx::normalize(tx::lerp(
		    m_envUniform.spotlight.normal, m_state.camera.forward, 0.01f));
		m_envUniform.spotlight.inner =
		    std::cos(m_state.env.spotlight.theta * 0.5f);
		m_envUniform.spotlight.outer =
		    std::cos((m_state.env.spotlight.theta + m_state.env.spotlight.edge) * 0.5f);

		m_envUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
	}


private:
	// ================ Camera ================

	vec3 findCamRelPos_impl(vec3 delta) {
		auto& s = m_state.camera;
		return s.pos + s.forward * delta.x + s.left * delta.y + s.up * delta.z;
	}
	mat4 findViewMatrix_impl() {
		auto& s = m_state.camera;
		// clang-format off
		return mat4::fromRows(
			vec4{-s.left   .x, -s.left   .y, -s.left   .z,  tx::dot(s.left   , s.pos)},
		    vec4{ s.up     .x,  s.up     .y,  s.up     .z, -tx::dot(s.up     , s.pos)},
		    vec4{ s.forward.x,  s.forward.y,  s.forward.z, -tx::dot(s.forward, s.pos)},
		    vec4{           0,            0,            0,                          1});
		// clang-format on
	}
	mat4 findPerspectiveMatrix_impl() {
		auto& s = m_state.camera;
		// clang-format off
		return mat4::fromRows(
			vec4{ s.fovCoefx, 0         , 0       , 0        },
		    vec4{ 0         , s.fovCoefy, 0       , 0        },
		    vec4{ 0         , 0         , s.zclipA, s.zclipB },
		    vec4{ 0         , 0         , 1       , 0        });
		// clang-format on
	}

	void rotate_impl(vec2 angle) {
		m_state.camera.rot = angle;

		f32 sinh = std::sin(angle.x);
		f32 cosh = std::cos(angle.x);
		f32 sinv = std::sin(angle.y);
		f32 cosv = std::cos(angle.y);

		m_state.camera.left = vec3{ -sinh, cosh, 0.0f };
		m_state.camera.forward = vec3{ cosh * cosv, sinh * cosv, sinv };
		m_state.camera.up = vec3{ cosh * -sinv, sinh * -sinv, cosv };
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
} // namespace pe