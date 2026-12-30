#version 460 core
#extension GL_ARB_gpu_shader_int64 : require
#extension GL_ARB_bindless_texture : require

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



layout(location = 0) out vec4 FragColor;

in vec3 color;

void main() {
	FragColor = vec4(color, 1.0);
}