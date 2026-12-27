#version 460 core
//#extension GL_ARB_gpu_shader_int64 : require

struct Vec3 {
	float data[3];
};
vec3 toVec3(float[3] arr) {
	return vec3(arr[0], arr[1], arr[2]);
}
vec3 toVec3(Vec3 arr) {
	return toVec3(arr.data);
}
vec4 toVec4(float[3] arr) {
	return vec4(arr[0], arr[1], arr[2], 1.0);
}
vec4 toVec4(Vec3 arr) {
	return toVec4(arr.data);
}


// material
struct Matl {
	vec4 baseColorFactor;
	Vec3 emissiveFactor;
	float metallicFactor;

	float roughnessFactor;
	float alphaCutoff;
	uint alphaMode;
	uint doubleSided;

	int baseColorTex;
	int metallicRoughnessTex;
	int normalTex;
	int emissiveTex;
};

layout(std140, binding = 0) uniform Cam {
	mat4 transformation;
	vec3 campos;
};
layout(std140, binding = 1) uniform Env {
	float li_intensity;
	float li_constantFactor;
	float li_linearFactor;
	float li_quadraticFactor;

	vec3 sl_pos;
	float sl_inner;
	vec3 sl_normal;
	float sl_outer;
	vec3 sl_tint;
	float sl_intensity;
};

layout(std430, binding = 0) readonly buffer a {	mat4 in_instanceMatrix[]; };
layout(std430, binding = 1) readonly buffer b {	Vec3 in_position[]; };
layout(std430, binding = 2) readonly buffer c {	Vec3 in_normal[]; };
layout(std430, binding = 3) readonly buffer d {	vec2 in_uv[]; };
layout(std430, binding = 4) readonly buffer e {	Matl in_material[]; };
layout(std430, binding = 5) readonly buffer f {	uint in_meshNodeIndex[]; };
layout(std430, binding = 6) readonly buffer g {	uint in_meshNode[]; };
layout(std430, binding = 7) readonly buffer h {	mat4 in_nodeMatrix[]; };
layout(std430, binding = 8) readonly buffer i {	uint in_meshMaterial[]; };

out vec3 color;
out vec3 relPos;
out vec3 sl_relPos;
out flat vec3 normal;

void main() {
	uint meshIndex = uint(gl_DrawID);
	uint nodeBegin = in_meshNodeIndex[meshIndex];
	uint nodeCount = in_meshNodeIndex[meshIndex + 1] - nodeBegin;
	uint nodeIndex = in_meshNode[uint(gl_InstanceID) % nodeCount + nodeBegin];
	uint instanceIndex = uint(gl_InstanceID) / nodeCount + uint(gl_BaseInstance);

	vec4 worldPos = in_instanceMatrix[instanceIndex] * in_nodeMatrix[nodeIndex] * toVec4(in_position[gl_VertexID]);
	gl_Position = transformation * worldPos;

	Matl material = in_material[in_meshMaterial[meshIndex]];

	//color = unpackUnorm4x8(v.color);

	vec3 forward = vec3(
	    transformation[0][3],
	    transformation[1][3],
	    transformation[2][3]
	);

	color = material.baseColorFactor.xyz;
	relPos = worldPos.xyz - campos;
	sl_relPos = worldPos.xyz - sl_pos;
	normal = normalize(mat3(in_instanceMatrix[instanceIndex]) * mat3(in_nodeMatrix[nodeIndex]) * toVec3(in_normal[gl_VertexID]));

	//color.xyz *= mix(0.25, 1.0, abs(direction));
}