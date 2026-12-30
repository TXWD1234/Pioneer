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

struct Vertex {
	vec2 pos;
	uint boolean;
};

layout(std430, binding = 0) readonly buffer a {	Vertex in_data[]; };

out vec3 color;

void main() {
	gl_Position = vec4(in_data[gl_VertexID].pos, 0.0, 1.0);
	if (bool(in_data[gl_VertexID].boolean))
		color = vec3(1.0, 1.0, 1.0);
	else
		color = vec3(0.0, 0.0, 0.0);
}