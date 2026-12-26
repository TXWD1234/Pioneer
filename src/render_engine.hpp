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

struct Vertex {
	vec3 pos;
	vec3 normal;
	u32 color;
};

struct TriangleRendererParameters {
	std::string_view vertSource;
	std::string_view fragSource;

	u32 MaxVertexCount = 64;

	struct Camera {
		f32 near = 0.1f;
		f32 far = 64.0f;
		f32 fov = tx::HALF_PI;
		f32 aspect = 1.0f;
	} camera;
};

class TriangleRenderer {
public:
	TriangleRenderer(TriangleRendererParameters param)
	    : m_shader([&param] {
		      std::optional<re::ShaderProgram> program = re::buildShader(
		          param.vertSource, param.fragSource);
		      if (!program) throw std::runtime_error("Failed to build shaders");
		      return std::move(*program);
	      }()),
	      dcm(m_shader),
	      m_vertBuffer(re::SSBO<Vertex>::DefaultBufferCount, param.MaxVertexCount) {
		dcm.drawMode = gl::enums::TRIANGLES;
		dcm.begin = 0;
		dcm.count = 3;

		m_camUniform.binding = 0;

		// ---------------- Camera State Init ----------------

		m_state.camera.fovCoefy = clipFindFovCoef_impl(param.camera.fov);
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / param.camera.aspect;
		m_state.camera.zclipA = clipFindA_impl(param.camera.near, param.camera.far);
		m_state.camera.zclipB = clipFindB_impl(param.camera.near, param.camera.far);

		updateUniform_impl();
	}

	void draw(std::span<Vertex> vertices) {
		m_vertBuffer.sync(vertices, 0, re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
		dcm.instanceCount = vertices.size() / 3;
		draw_impl();
	}

	// ================ Camera System ================

	void cameraSetPos(vec3 pos) {
		m_state.camera.pos = pos;
		m_state.camDiff = true;
	}

	// angle.x is horizontal rotation, range: [0, 2pi]
	// angle.y is vertical rotation, unit: [-pi/2, pi/2]
	void cameraSetRotation(vec2 angle) {
		rotate_impl(angle);
		m_state.camDiff = true;
	}

	void cameraSetFov(f32 fov) {
		m_state.camera.fovCoefy = clipFindFovCoef_impl(fov);
		m_state.camDiff = true;
	}

	/// @param aspect ratio of width to height (w / h)
	void cameraSetAspect(f32 aspect) {
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / aspect;
		m_state.camDiff = true;
	}

private:
	// ================ Render Context ================

	re::ShaderProgram m_shader;

	re::SDCM dcm;
	re::FM fm;

	struct alignas(16) CameraUniform {
		mat4 transformation;
	};
	re::UniformObject<CameraUniform> m_camUniform;

	re::SSBO<Vertex> m_vertBuffer;

	// ================ State ================

	struct State_impl {
		bool camDiff = false;
		struct CamState {
			vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
			vec3 forward = vec3{ 1.0f, 0.0f, 0.0f }; // x axis
			vec3 left = vec3{ 0.0f, 1.0f, 0.0f }; // y axis
			vec3 up = vec3{ 0.0f, 0.0f, 1.0f }; // z axis
			f32 zclipA, zclipB;
			f32 fovCoefx; // 1 / tan(fov/2) / aspect
			f32 fovCoefy; // 1 / tan(fov/2)
		} camera;
	} m_state;

private:
	// ================ Draw Call Implementation ================

	void draw_impl() {
		if (m_state.camDiff) {
			m_state.camDiff = false;
			updateUniform_impl();
		}
		dcm.draw();
		fm.update();
	}

private:
	// ================ Matrixify ================

	void updateUniform_impl() {
		m_camUniform.transformation =
		    findPerspectiveMatrix_impl() * findViewMatrix_impl();
		m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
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

private:
	// ================ Rotation ================
	/**
	 * All angles are radian. All rotation are counter-clockwise according to
	 * trigonometry.
	 * 
	 * angle.x is horizontal rotation, range: [0, 2pi]
	 * angle.y is vertical   rotation, range: [-pi/2, pi/2]
	 * 
	 * *ALL HAIL MR. ING!!!*
	 */

	void rotate_impl(vec2 angle) {
		f32 sinh = std::sin(angle.x);
		f32 cosh = std::cos(angle.x);
		f32 sinv = std::sin(angle.y);
		f32 cosv = std::cos(angle.y);

		m_state.camera.left = vec3{ -sinh, cosh, 0.0f };
		m_state.camera.forward = vec3{ cosh * cosv, sinh * cosv, sinv };
		m_state.camera.up = vec3{ cosh * -sinv, sinh * -sinv, cosv };
	}

private:
	// ================ Clip ================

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

struct MeshRendererParameters {
	std::string_view vertSource;
	std::string_view fragSource;

	struct Camera {
		f32 near = 0.1f;
		f32 far = 64.0f;
		f32 fov = tx::HALF_PI;
		f32 aspect = 1.0f;
	} camera;

	MeshAsset meshAsset;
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

		// ---------------- Camera State Init ----------------

		m_state.camera.fovCoefy = clipFindFovCoef_impl(param.camera.fov);
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / param.camera.aspect;
		m_state.camera.zclipA = clipFindA_impl(param.camera.near, param.camera.far);
		m_state.camera.zclipB = clipFindB_impl(param.camera.near, param.camera.far);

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
		void addInstance(mat4 transformation) {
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
		void drawModel(u32 modelIndex, Func&& f) {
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
	template <std::invocable<DrawRegister> Func>
	void draw(u32 instanceCount, Func&& f) {
		if (instanceCount == 0) return;
		m_instanceMatrixBuffer.sync(
		    instanceCount, InstanceMatrixSSBOBinding,
		    re::FMSubmiter{ fm }, re::FMSubmiter{ fm },
		    [this, &f](std::span<mat4> buffer) {
			    f(DrawRegister{ this, buffer });
		    });
		draw_impl();
		m_modelInstruction.clear();
	}

	// ---------------- Transformation ----------------

	mat4 findInstanceTransformation(vec3 pos, vec3 rot, vec3 scale) {
		return tx::matrix::translate(pos) *
		       tx::matrix::rotateZ(rot.z) *
		       tx::matrix::rotateY(rot.y) *
		       tx::matrix::rotateX(rot.x) *
		       tx::matrix::scale(scale);
	}

	// ---------------- Camera ----------------

	void cameraSetPos(vec3 pos) {
		m_state.camera.pos = pos;
		m_state.camera.diff = true;
	}

	// angle.x is horizontal rotation, range: [0, 2pi]
	// angle.y is vertical rotation, unit: [-pi/2, pi/2]
	void cameraSetRotation(vec2 angle) {
		rotate_impl(angle);
		m_state.camera.diff = true;
	}

	void cameraSetFov(f32 fov) {
		m_state.camera.fovCoefy = clipFindFovCoef_impl(fov);
		m_state.camera.diff = true;
	}

	/// @param aspect ratio of width to height (w / h)
	void cameraSetAspect(f32 aspect) {
		m_state.camera.fovCoefx = m_state.camera.fovCoefy / aspect;
		m_state.camera.diff = true;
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

	re::MDIDCM dcm;
	re::FM fm;

	struct alignas(16) CameraUniform {
		mat4 transformation;
	};
	re::UniformObject<CameraUniform> m_camUniform;

	MeshAsset m_mesh;
	using Command = re::MDIDCM::Command;
	re::RBO<Command> m_commandBuffer;
	re::SSBO<mat4> m_instanceMatrixBuffer;

	struct {
		struct {
			bool diff = false;
			vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
			vec3 forward = vec3{ 1.0f, 0.0f, 0.0f }; // x axis
			vec3 left = vec3{ 0.0f, 1.0f, 0.0f }; // y axis
			vec3 up = vec3{ 0.0f, 0.0f, 1.0f }; // z axis
			f32 zclipA, zclipB;
			f32 fovCoefx; // 1 / tan(fov/2) / aspect
			f32 fovCoefy; // 1 / tan(fov/2)
		} camera;
	} m_state;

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

		if (m_state.camera.diff) {
			m_state.camera.diff = false;
			updateUniform_impl();
		}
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
	// ================ Camera ================

	void updateUniform_impl() {
		m_camUniform.transformation =
		    findPerspectiveMatrix_impl() * findViewMatrix_impl();
		m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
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