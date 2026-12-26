// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/math.h"
#include <string_view>
#include <filesystem>
#include <vector>
#include <span>
#include <array>
#include <optional>
#include <concepts>

namespace pe {
using namespace tx::primitives;

struct MeshAssetRegister {
	u32 add(std::filesystem::path path) {
		paths.emplace_back(std::move(path));
		return static_cast<u32>(paths.size() - 1);
	}
	std::vector<std::filesystem::path> paths;
};

class MeshAsset {
private:
	struct Loader;

public:
	explicit MeshAsset(std::span<const std::filesystem::path> paths) { load_impl(paths); }

	explicit MeshAsset(std::convertible_to<std::filesystem::path> auto... paths)
	    requires(sizeof...(paths) > 0)
	    : MeshAsset(std::array<std::filesystem::path, sizeof...(paths)>{
	          static_cast<std::filesystem::path>(paths)... }) {}

	MeshAsset(MeshAssetRegister reg) : MeshAsset(reg.paths) {}
	template <std::invocable<MeshAssetRegister&> Func>
	explicit MeshAsset(Func&& f)
	    : MeshAsset([&] {
		      MeshAssetRegister reg;
		      f(reg);
		      return reg;
	      }()) {}

public:
	/**
	 * All index arrays (with suffix "Index") are inclusive psa.
	 * Imagine an "Array" suffix for all second level members in m_meta
	 * 
	 * Each model has an array of meshes, each mesh is a collection of vertices
	 * with unique material.
	 * Each model also has an array of nodes, each node is a collection of
	 * meshes, and each node has a unique model matrix.
	 * (in fastgltf context, each mesh is a primitive)
	 * Draw primitive (per MDI command): mesh
	 */

	struct Meta {
		struct {
			std::vector<u32> meshIndex; // size = model; mapping mesh array
		} model;
		struct {
			// size = mesh; mapping vertex array
			std::vector<u32> vertexIndex;
			std::vector<u32> indexIndex;
			std::vector<u32> nodeIndex; // size = mesh; mapping node
		} mesh;
	};

public:
	// ================ Public Interface ================

	// ---------------- Buffer ----------------

	struct alignas(16) Material {
		vec4 baseColorFactor = { 0.0f, 1.0f, 1.0f, 1.0f };
		vec3 emissiveFactor = { 0.0f, 0.0f, 0.0f };
		f32 metallicFactor = 1.0f;

		f32 roughnessFactor = 1.0f;
		f32 alphaCutoff = 0.5f;
		u32 alphaMode = 0; // 0 = Opaque, 1 = Mask, 2 = Blend
		u32 doubleSided = 0;

		// Texture indices into your texture array / bindless table (-1 = no texture)
		i32 baseColorTex = -1;
		i32 metallicRoughnessTex = -1;
		i32 normalTex = -1;
		i32 emissiveTex = -1;
	};
	// mesh data
	struct BufferView {
		// clang-format off
		std::span<const u32>      IndexBuffer; // SBO
		std::span<const vec3>     PositionBuffer;
		std::span<const vec3>     NormalBuffer;
		std::span<const vec2>     UVBuffer;
		std::span<const Material> MaterialBuffer;
		std::span<const u32>      MeshNodeIndexBuffer;
		std::span<const u32>      MeshNodeBuffer; // points to m_meta.mesh.nodeIndex
		std::span<const mat4>     NodeMatrixBuffer;
		std::span<const u32>      MeshMaterialBuffer;
		// clang-format on
	};

	// call after uploaded buffers to GPU
	void releaseBuffers() { m_data.reset(); }

	// all buffers are uploaded to GPU
	BufferView buffers() const {
		const Buffers& d = m_data.value();
		return BufferView{
			d.IndexBuffer, d.PositionBuffer, d.NormalBuffer, d.UVBuffer,
			d.MaterialBuffer, m_meta.mesh.nodeIndex, d.MeshNodeBuffer,
			d.NodeMatrixBuffer, d.MeshMaterialBuffer
		};
	}
	// since Meta is already a perfectly composed, read only index array
	// collection, and this class is so low level already, there's no point
	// encapsulating it, therefore it is expose directly.
	const Meta& meta() const { return m_meta; }

private:
	struct Buffers {
		// clang-format off
		std::vector<vec3>     PositionBuffer; // vertex array
		std::vector<vec3>     NormalBuffer; // vertex array
		std::vector<vec2>     UVBuffer; // vertex array
		std::vector<u32>      IndexBuffer; // index array
		std::vector<Material> MaterialBuffer;
		// per mesh node index buffer storing indices nodes (mesh -> node)
		std::vector<u32>      MeshNodeBuffer;
		// model matrix per node (the node data buffer)
		std::vector<mat4>     NodeMatrixBuffer;
		std::vector<u32>      MeshMaterialBuffer; // size = mesh
		// clang-format on
	};
	std::optional<Buffers> m_data;
	Meta m_meta;

private:
	void load_impl(std::span<const std::filesystem::path> paths);
};
} // namespace pe