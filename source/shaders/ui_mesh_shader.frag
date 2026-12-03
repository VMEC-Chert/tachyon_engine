#version 430 core

// NOTE: We changed the push constant layout from the old simple mesh shader days to support more
layout(push_constant) uniform mesh {
    // TODO: Needs to be simplified to mainly just a uniform index
    mat4 local_space;
    vec4 base_color;
    int debug_mode;
    int uniform_index;
} push;

layout (location = 2) in vec4 v_color;

layout (location = 0) out vec4 frag_color;

#define v2_f32 vec2
#define v3_f32 vec3
#define v4_f32 vec4
#define matrix4_f32 mat4

void main()
{
    matrix4_f32 foo = mat4(1);
    // Convert from sRGB to linear RGB because Vulkan does it automaticallyb
    vec3 c = v_color.rgb;
    vec3 lo = c / 12.92;
    vec3 hi = pow((c + 0.055) / 1.055, vec3(2.4));
    frag_color = vec4(mix(lo, hi, step(0.04045, c)), v_color.a);
    // Debug colours
    // frag_color = vec4( 1.0, 1.0, 1.0, 1.0 );
}
