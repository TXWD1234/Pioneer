#version 460 core
//#extension GL_ARB_gpu_shader_int64 : require

layout(std140, binding = 0) uniform Cam {
	mat4 transformation;
};

struct Vertex {
	float pos[3];
	float normal[3];
	uint color;
};

layout(std430, binding = 0) readonly buffer posBuffer {
	Vertex vertices[];
};

out vec4 color;

vec3 toVec3(float[3] arr) {
	return vec3(arr[0], arr[1], arr[2]);
}

void main() {
	Vertex v = vertices[gl_InstanceID * 3 + gl_VertexID];

	vec3 forward = vec3(
	    transformation[0][3],
	    transformation[1][3],
	    transformation[2][3]
	);

	vec4 position = transformation * vec4(toVec3(v.pos), 1.0);

	//color = unpackUnorm4x8(v.color);

	vec3 normal = toVec3(v.normal);
	float direction = dot(normal, forward);

	if (direction > 0) {
		color = vec4(0.0, 1.0, 0.9, 1.0);
	} else {
		color = vec4(0.0, 0.9, 1.0, 1.0);
	}

	color.xyz *= 2.0 / (1.0 + position.w * 4.0);
	//color.xyz *= mix(0.25, 1.0, abs(direction));
	gl_Position = position;
}