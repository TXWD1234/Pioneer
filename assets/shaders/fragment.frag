#version 460 core
#extension GL_ARB_gpu_shader_int64 : require
#extension GL_ARB_bindless_texture : require

layout(location = 0) out vec4 FragColor;

in vec3 color;
in vec3 relPos;

void main() {
	float dist = length(relPos);
	float attenuation = 16.0 / (16.0 + 4.0 * dist + 0.1 * dist * dist);

	FragColor = vec4(attenuation * color, 1.0);
}