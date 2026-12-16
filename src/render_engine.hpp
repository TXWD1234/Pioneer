// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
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
		f32 far = 1.0f;
		f32 fov = tx::HALF_PI;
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

		m_camUniform.fovCoef = clipFindFovCoef_impl(param.camera.fov);
		m_camUniform.zclipA = clipFindA_impl(param.camera.near, param.camera.far);
		m_camUniform.zclipB = clipFindB_impl(param.camera.near, param.camera.far);

		m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
	}

	void draw(std::span<Vertex> vertices) {
		m_vertBuffer.sync(vertices, 0, re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
		dcm.instanceCount = vertices.size() / 3;
		draw_impl();
	}

	// ================ Camera System ================

	void cameraSetPos(vec3 pos) {
		m_camUniform.pos = pos;
		m_state.camDiff = true;
	}

	// angle.x is horizontal rotation, range: [0, 2pi]
	// angle.y is vertical rotation, unit: [-pi/2, pi/2]
	void cameraSetRotation(vec2 angle) {
		rotate_impl(angle);
		m_state.camDiff = true;
	}

	void cameraSetFov(f32 fov) {
		m_camUniform.fovCoef = clipFindFovCoef_impl(fov);
		m_state.camDiff = true;
	}

private:
	// ================ Member Variables ================

	re::ShaderProgram m_shader;

	re::SDCM dcm;
	re::FM fm;

	struct alignas(16) CameraUniform {
		alignas(16) vec3 pos = vec3{ 0.0f, 0.5f, 0.5f };
		alignas(16) vec3 forward = vec3{ 1.0f, 0.0f, 0.0f }; // x axis
		alignas(16) vec3 left = vec3{ 0.0f, 1.0f, 0.0f }; // y axis
		alignas(16) vec3 up = vec3{ 0.0f, 0.0f, 1.0f }; // z axis
		f32 zclipA, zclipB;
		f32 fovCoef; // 1 / ztan(fov/2)
	};
	re::UniformObject<CameraUniform> m_camUniform;

	re::SSBO<Vertex> m_vertBuffer;

	struct State_impl {
		bool camDiff = false;
	} m_state;

private:
	// ================ Draw Call Implementation ================

	void draw_impl() {
		if (m_state.camDiff) {
			m_state.camDiff = false;
			m_camUniform.sync(re::FMSubmiter{ fm }, re::FMSubmiter{ fm });
		}
		dcm.draw();
		fm.update();
	}

private:
	// ================ Rotation ================
	/**
	 * All angles are radian. All rotation are counter-clockwise according to
	 * trigonometry.
	 * 
	 * *ALL HAIL MR. ING!!!*
	 */

	void rotate_impl(vec2 angle) {
		f32 sinh = std::sin(angle.x);
		f32 cosh = std::cos(angle.x);
		f32 sinv = std::sin(angle.y);
		f32 cosv = std::cos(angle.y);

		m_camUniform.left = vec3{ -sinh, cosh, 0.0f };
		m_camUniform.forward = vec3{ cosh * cosv, sinh * cosv, sinv };
		m_camUniform.up = vec3{ cosh * -sinv, sinh * -sinv, cosv };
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