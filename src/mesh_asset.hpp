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
	// ================ Public Interface ================

	// ---------------- Buffer ----------------

	struct Material {};
	struct Buffers {
		std::vector<vec3> PositionBuffer; // vertex array
		std::vector<vec3> NormalBuffer; // vertex array
		std::vector<vec2> UVBuffer; // vertex array
		std::vector<u32> IndexBuffer; // index array
		std::vector<Material> MaterialBuffer;
		// per mesh node index buffer storing indices nodes (mesh -> node)
		std::vector<u32> MeshNodeBuffer;
		// model matrix per node (the node data buffer)
		std::vector<mat4> NodeMatrixBuffer;
	};

	const Buffers& buffers() const { return m_data.value(); }
	// call after uploaded buffers to GPU
	void releaseBuffers() { m_data.reset(); }

	// ---------------- Meta Access ----------------



private:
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

	struct ModelSize {
		u32 vertex, index;
	};

	struct Meta_impl {
		struct {
			std::vector<u32> meshIndex; // size = model; mapping mesh array
		} model;
		struct {
			// size = mesh; mapping vertex array
			std::vector<ModelSize> vertexIndex;
			// size = mesh; mapping material buffer; (the mesh data buffer)
			std::vector<u32> material;
			std::vector<u32> nodeIndex; // size = mesh; mapping node
		} mesh;
	} m_meta;

private:
	std::optional<Buffers> m_data;

private:
	void load_impl(std::span<const std::filesystem::path> paths);
};
} // namespace pe