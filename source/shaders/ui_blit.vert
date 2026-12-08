#version 430 core

struct vulkan_ui_blit_uniform
{
    /** This doesn't make sense for the current API because we're working in simple XY coordinates */
    mat4 transform;
    /** May be scaled */
    vec2 draw_size;
    vec2 size;
    vec2 position;
    vec2 surface_size;
    vec4 tint;
    int depth;
};

layout(push_constant) uniform push_t
{
    int uniform_index;
} push;

layout(std140, binding = 0) buffer vulkan_ui_blit_push {
    vulkan_ui_blit_uniform data[];
} globals;

layout(location = 4) out smooth vec2 uv_coord;

// Full-screen double size triangle     //   1+------+-----/ 3
vec3 triangle[3] = {                    //    |      |  /--
    { -1.0, -1.0, 0.0 },                //    +------/--
    { -1.0, 3.0, 0.0 },                 //    |    /-
    { 3.0, -1.0, 0.0 },                 //    | /--
};                                      //   2+

vec2 triangle_uvs[3] = {
    vec2( 0.0, 0.0 ),
    vec2( 0.0, 2.0 ),
    vec2( 2.0, 0.0 ),
};

// Unit quad in FRU coordinates
vec3 unit_quad[6] = {
    { 0.0, -0.5, -0.5 },   // 0 bottom-left
    { 0.0,  0.5,  0.5 },   // 1 top-right
    { 0.0, -0.5,  0.5 },   // 2 top-left
    { 0.0,  0.5,  0.5 },   // 3 top-right (dup)
    { 0.0, -0.5, -0.5 },   // 4 bottom-left (dup)
    { 0.0,  0.5, -0.5 }    // 5 bottom-right
};

// NOTE: Flip Y axis to major Vulkan Y down sampling
vec2 unit_quad_uvs[6] = {
    vec2( 0.0, 1.0 ),   // 0 bottom-left
    vec2( 1.0, 0.0 ),   // 1 top-right
    vec2( 0.0, 0.0 ),   // 2 top-left
    vec2( 1.0, 0.0 ),   // 3 top-right (dup)
    vec2( 0.0, 1.0 ),   // 4 bottom-left (dup)
    vec2( 1.0, 1.0 )    // 5 bottom-right
};

// Already flipped Y in the image transfer, don't need to do it again

void main()
{
    vulkan_ui_blit_uniform global = globals.data[ push.uniform_index ];
    int vertex_id = gl_VertexIndex;
    vec4 vert = global.transform * vec4( unit_quad[ vertex_id ], 1.0 );

    // Rescale depth -1e6 to +1e6 into 0.0 to 1.0
    vert.z = (-global.depth / 2e6) + 0.5;

    // remap vertex into pixel-exact surface space then align the square to pixels
    vec2 pixel_unaligned_vertex = ((vert.xy + 1.0) * 0.5 * global.surface_size);
    vec2 pixel_aligned_vertex = round(pixel_unaligned_vertex);
    vert.xy = (pixel_aligned_vertex / global.surface_size * 2.0 - 1.0);
    gl_Position = vert;
    uv_coord = unit_quad_uvs[ vertex_id ];
}
