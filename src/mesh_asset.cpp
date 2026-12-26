// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#include "mesh_asset.hpp"
#include "tx/math.h"
#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>
#include <filesystem>
#include <stdexcept>
#include <format>
#include <span>

using namespace tx::primitives;

// ================ TXMath Convertor ================

namespace fastgltf {

template <class T>
struct ElementTraits<tx::Vec<2, T>> : ElementTraitsBase<tx::Vec<2, T>, AccessorType::Vec2, T> {};
template <class T>
struct ElementTraits<tx::Vec<3, T>> : ElementTraitsBase<tx::Vec<3, T>, AccessorType::Vec3, T> {};
template <class T>
struct ElementTraits<tx::Vec<4, T>> : ElementTraitsBase<tx::Vec<4, T>, AccessorType::Vec4, T> {};

template <class T>
struct ElementTraits<tx::Mat<2, 2, T>> : ElementTraitsBase<tx::Mat<2, 2, T>, AccessorType::Mat2, T> {};
template <class T>
struct ElementTraits<tx::Mat<3, 3, T>> : ElementTraitsBase<tx::Mat<3, 3, T>, AccessorType::Mat3, T> {};
template <class T>
struct ElementTraits<tx::Mat<4, 4, T>> : ElementTraitsBase<tx::Mat<4, 4, T>, AccessorType::Mat4, T> {};

} // namespace fastgltf

namespace {
namespace ftf = fastgltf;

template <class T, size_t D>
constexpr tx::Vec<D, T> toTx(const fastgltf::math::vec<T, D>& v) {
	tx::Vec<D, T> ret{};
	for (size_t i = 0; i < D; ++i) ret[i] = v[i];
	return ret;
}

template <class T, size_t R, size_t C>
constexpr tx::Mat<R, C, T> toTx(const fastgltf::math::mat<T, R, C>& m) {
	tx::Mat<R, C, T> ret{};
	for (size_t c = 0; c < C; ++c) ret[c] = toTx(m.col(c));
	return ret;
}
} // namespace

// ################ Mesh Asset Implementation ################
namespace pe {
struct MeshAsset::Loader {
	pe::MeshAsset::Buffers m_data;
	pe::MeshAsset::Meta m_meta;

	void load(std::span<const std::filesystem::path> paths) { load_impl(paths); }

private:
	// ================ Utility ================

	// is not error
	template <class T, class E>
	static bool good(const ftf::Expected<T, E>& e) { return e.error() == ftf::Error::None; }

	template <class T, class E>
	static T check(ftf::Expected<T, E>&& e) {
		if (!good(e)) throw std::runtime_error(
			std::format("MeshAsset: Bad return value. Error: {}",
			            ftf::getErrorName(e.error())));
		return std::forward<T>(e.get());
	}

	/**
 	 * Since standard glTF format mandates +Y up coordinate system and in contrast
 	 * the coordinate system of TX ecosystem is +Z up, a conversion must be made.
 	 */
	// clang-format off
	static constexpr tx::mat4 MatToZUp = tx::mat4::fromRows(
		tx::vec4{ 1.0f,  0.0f,  0.0f, 0.0f },
		tx::vec4{ 0.0f,  0.0f, -1.0f, 0.0f },
		tx::vec4{ 0.0f,  1.0f,  0.0f, 0.0f },
		tx::vec4{ 0.0f,  0.0f,  0.0f, 1.0f }
	);
	// clang-format on

	ftf::Parser parser;
	ftf::Asset getAsset(const std::filesystem::path& path) {
		ftf::GltfDataBuffer dataBuffer = check(fastgltf::GltfDataBuffer::FromPath(path));
		return check(parser.loadGltfBinary(dataBuffer, path.parent_path()));
	}

	// ---------------- Accessors ----------------

	// per primitive
	void access(
	    const ftf::Primitive& primitive, std::string_view attr) {
		auto it = primitive.findAttribute(attr);
		if (it == primitive.attributes.end()) throw badFileError(
			std::format("Missing attribute: {}", attr));
		m_state.accessor = &m_state.asset.accessors[it->accessorIndex];
	}

	u32 accessorSize() { return m_state.accessor->count; }
	template <class T>
	void accessorCopy(T* dest) {
		ftf::copyFromAccessor<T>(m_state.asset, *m_state.accessor, dest);
	}

	// ---------------- Buffer ----------------

	template <class T>
	void resizeExpand_impl(std::vector<T>& vec, u32 expansion) {
		vec.resize(vec.size() + expansion);
	}
	void resizeExpandVertexBuffers_impl(u32 expansion) {
		resizeExpand_impl(m_data.PositionBuffer, expansion);
		resizeExpand_impl(m_data.NormalBuffer, expansion);
		resizeExpand_impl(m_data.UVBuffer, expansion);
	}

	// ================ Load Implementation ================
	/**
	 * std::vector's dynamic resize is used here instead of the standard 2-pass
	 * counting pipeline because RAM peak usage limit and file I/O limit.
	 */

	struct {
		// I am just going to make this a giant state machine.
		// Why? First because this is OpenGL, second because I WANT TO.
		ftf::Asset asset;
		std::string filePath;
		const ftf::Accessor* accessor;
		u32 materialRoot = 0; // model material root
		u32 nodeIndexRoot = 0;
		u32 nodeMatrixRoot = 0; // node index
		// counting sort; inclusive psa; mesh amount per ftf::Mesh
		// (primitive amount)
		std::vector<u32> parentMeshPSA;
	} m_state;

	void load_impl(std::span<const std::filesystem::path> paths) {
		loadInit_impl();
		for (const std::filesystem::path& i : paths)
			loadModel_impl(i);
	}
	void loadInit_impl() {
		// init psa
		m_meta.model.meshIndex.push_back(0);
		m_meta.mesh.vertexIndex.push_back(0);
		m_meta.mesh.indexIndex.push_back(0);
		m_meta.mesh.nodeIndex.push_back(0);
	}

	void loadModel_impl(const std::filesystem::path& path) {
		// state init
		m_state.filePath = path.string();
		m_state.asset = getAsset(path);
		m_state.materialRoot = m_data.MaterialBuffer.size();

		// load material
		loadModelMaterials_impl();

		// load meshes
		m_state.parentMeshPSA.resize(m_state.asset.meshes.size() + 1);
		u32 acc = 0, index = 0;
		for (const ftf::Mesh& parent : m_state.asset.meshes) {
			for (const ftf::Primitive& mesh : parent.primitives) // per mesh
				loadModelMesh_impl(mesh);
			m_state.parentMeshPSA[index++] = acc;
			acc += parent.primitives.size();
		}
		m_state.parentMeshPSA.back() = acc;
		m_meta.model.meshIndex.push_back(m_data.MeshMaterialBuffer.size());

		// load nodes
		if (m_state.asset.scenes.empty()) throw badFileError(
			"Missing scene.");
		// model mesh count
		u32 meshCount = *(m_meta.model.meshIndex.end() - 1) -
		                *(m_meta.model.meshIndex.end() - 2);
		u32 nodeCount = 0;

		// Counting Pass
		m_state.nodeIndexRoot = m_meta.mesh.nodeIndex.size();
		resizeExpand_impl(m_meta.mesh.nodeIndex, meshCount);
		ftf::iterateSceneNodes(
		    m_state.asset, m_state.asset.defaultScene.value_or(0), ftf::math::nmat4x4{ 1.0f },
		    [this, &nodeCount](const ftf::Node& node, const ftf::math::nmat4x4& modelMat) {
			    if (!node.meshIndex) return; // skip nodes without a mesh
			    u32 meshIndexBegin = m_state.parentMeshPSA[node.meshIndex.value()];
			    u32 meshIndexEnd = m_state.parentMeshPSA[node.meshIndex.value() + 1];
			    for (u32 i = meshIndexBegin; i < meshIndexEnd; i++)
				    m_meta.mesh.nodeIndex[m_state.nodeIndexRoot + i]++;
			    nodeCount++;
		    });
		// construct psa
		{ // exclusive begin
			u32 acc = m_data.MeshNodeBuffer.size();
			for (u32 i = m_state.nodeIndexRoot;
			     i < m_meta.mesh.nodeIndex.size(); i++) {
				u32 old = acc;
				acc += m_meta.mesh.nodeIndex[i];
				m_meta.mesh.nodeIndex[i] = old;
			}
			m_data.MeshNodeBuffer.resize(acc);
		}

		// Sorting Pass
		m_state.nodeMatrixRoot = // algorithmically unnecessary
		    m_data.NodeMatrixBuffer.size(); // but who cares I want it here
		resizeExpand_impl(m_data.NodeMatrixBuffer, nodeCount);
		ftf::iterateSceneNodes(
		    m_state.asset, m_state.asset.defaultScene.value_or(0), ftf::math::nmat4x4{ 1.0f },
		    [this](const ftf::Node& node, const ftf::math::nmat4x4& modelMat) {
			    if (!node.meshIndex) return; // skip nodes without a mesh

			    m_data.NodeMatrixBuffer[m_state.nodeMatrixRoot] =
			        MatToZUp * toTx(modelMat); // embed +Z up transformation

			    u32 meshIndexBegin = m_state.parentMeshPSA[node.meshIndex.value()];
			    u32 meshIndexEnd = m_state.parentMeshPSA[node.meshIndex.value() + 1];
			    for (u32 i = meshIndexBegin; i < meshIndexEnd; i++) {
				    m_data.MeshNodeBuffer
				        [m_meta.mesh.nodeIndex[m_state.nodeIndexRoot + i]++] =
				        m_state.nodeMatrixRoot;
			    }
			    m_state.nodeMatrixRoot++;
		    });
	}

	void loadModelMesh_impl(const ftf::Primitive& mesh) {
		if (mesh.type != ftf::PrimitiveType::Triangles) [[unlikely]]
			throw badFileError("Unsupported primitive type.");

		// material
		if (!mesh.materialIndex) throw badFileError(
			"Missing primitive field: material.");
		m_data.MeshMaterialBuffer.push_back(
		    m_state.materialRoot + mesh.materialIndex.value());

		// indices
		if (!mesh.indicesAccessor) throw badFileError(
			"Missing primitive field: indices.");
		m_state.accessor =
		    &m_state.asset.accessors[mesh.indicesAccessor.value()];
		u32 indicesCount = accessorSize();
		u32 indexPrevSize = m_data.IndexBuffer.size();
		resizeExpand_impl(m_data.IndexBuffer, indicesCount);
		accessorCopy(m_data.IndexBuffer.data() + indexPrevSize);

		// vertices
		u32 verticesCount;
		u32 vertexPrevSize = m_data.PositionBuffer.size();

		// position
		access(mesh, "POSITION");
		verticesCount = accessorSize();
		resizeExpandVertexBuffers_impl(verticesCount);
		accessorCopy(m_data.PositionBuffer.data() + vertexPrevSize);
		// normal
		access(mesh, "NORMAL");
		accessorCopy(m_data.NormalBuffer.data() + vertexPrevSize);
		// uv
		access(mesh, "TEXCOORD_0");
		accessorCopy(m_data.UVBuffer.data() + vertexPrevSize);

		m_meta.mesh.vertexIndex.push_back(static_cast<u32>(m_data.PositionBuffer.size()));
		m_meta.mesh.indexIndex.push_back(static_cast<u32>(m_data.IndexBuffer.size()));
	}

	void loadModelMaterials_impl() {
		for (const ftf::Material& i : m_state.asset.materials)
			m_data.MaterialBuffer.push_back(
			    loadMaterialConvert_impl(i));
	}
	MeshAsset::Material loadMaterialConvert_impl(const ftf::Material&) {
		// DevNote: left stalled for now
		return Material{};
	}

	std::runtime_error badFileError(std::string_view str) {
		return std::runtime_error(
		    std::format("MeshAsset: Bad file [{}]. {}",
			            m_state.filePath, str));
	}
};

void MeshAsset::load_impl(std::span<const std::filesystem::path> paths) {
	Loader loader;
	loader.load(paths);
	m_meta = std::move(loader.m_meta);
	m_data.emplace(std::move(loader.m_data));
}
} // namespace pe