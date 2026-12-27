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
layout(std430, binding = 2) readonly buffer c {	Vec3 in_normal[]; };


layout(location = 0) out vec4 FragColor;

in vec3 color;
in vec3 relPos;
in vec3 sl_relPos;
in flat vec3 normal;

void main() {
	float dist = length(relPos);
	vec3 forward = vec3(
	    transformation[0][3],
	    transformation[1][3],
	    transformation[2][3]
	);

	float attenuation = li_intensity / (li_constantFactor + li_linearFactor * dist + li_quadraticFactor * dist * dist) * max(dot(normal, relPos / dist), 0.0);

	vec3 sl_dir = normalize(sl_relPos);
	float sl_theta = dot(sl_dir, sl_normal);
	float sl_alpha = sl_intensity * smoothstep(sl_outer, sl_inner, sl_theta) * max(dot(normal, sl_dir), 0.0);

	FragColor = vec4((sl_alpha * sl_tint + attenuation) * color, 1.0);
}