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

struct RendererParameters {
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

class Renderer {
public:
	Renderer(RendererParameters param)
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
} // namespace pe