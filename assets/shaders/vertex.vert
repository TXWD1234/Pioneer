#version 460 core
//#extension GL_ARB_gpu_shader_int64 : require

layout(std140, binding = 0) uniform Cam {
    vec3 camPos;
    vec3 forward;
    vec3 left;
    vec3 up;
	float zclipA;
	float zclipB;
	float fovCoef;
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

	//color = unpackUnorm4x8(v.color);
	
	vec3 vpos = toVec3(v.pos); // vertex position
    
	vec3 rpos = vpos - camPos; // relative position

	float xclip = -dot(rpos, left) * fovCoef;
	float yclip = dot(rpos, up) * fovCoef;
	float zc = dot(rpos, forward); // z camera (depth)
	
	float zclip = zclipA * zc + zclipB;

	
	vec3 normal = toVec3(v.normal);
	float direction = dot(normal, forward);

	if (direction > 0) {
		color = vec4(0.0, 1.0, 0.9, 1.0);
	} else {
		color = vec4(0.0, 0.9, 1.0, 1.0);
	}

	color *= 2.0 / (1.0 + zc * 4.0);

	gl_Position = vec4(xclip, yclip, zclip, zc);
}