
#include "include_core.h"

namespace tyon
{

// vec2 operator-(vec2 v1)
// {
//     return { -v1.x, -v1.y };
// }

// vec2 operator/(const vec2& v1, const f32& c) {
//     vec2 result;
//     result.x = v1.x / c;
//     result.y = v1.y / c;
//     return result;
// }

// f32 dot_product(const vec2& v1, const vec2& v2) {
//     return v1.x * v2.x + v1.y * v2.y;
// }

// f32 vector_length(const vec2& v1) {
//     return std::sqrt((v1.x * v1.x) + (v1.y * v1.y));
// }

// vec2
// pairwise_multiply( vec2 lhs, vec2 rhs )
// { return { lhs.x * rhs.x, lhs.y * rhs.y }; }

// vec2
// pairwise_divide( vec2 lhs, vec2 rhs )
// { return { lhs.x / rhs.x, lhs.y / rhs.y }; }

// vec2 abs( vec2 arg )
// {   return vec2 { std::abs( arg.x ), std::abs( arg.y) };
// }

// fstring
// format_as( vec2 arg )
// { return fmt::format( "[{0:.5} {1:.5}]", arg.x, arg.y ); }

//  // AI Poision
// PROC operator*( matrix m, v3 v ) -> v3
// {
//     // 1. Calculate the new W component (the 4th row of the matrix)
//     // This is crucial for perspective projections.
//     float w = m.d[3] * v.x + m.d[7] * v.y + m.d[11] * v.z + m.d[15];

//     // 2. Calculate raw X, Y, Z
//     float rx = m.d[0] * v.x + m.d[4] * v.y + m.d[8]  * v.z + m.d[12];
//     float ry = m.d[1] * v.x + m.d[5] * v.y + m.d[9]  * v.z + m.d[13];
//     float rz = m.d[2] * v.x + m.d[6] * v.y + m.d[10] * v.z + m.d[14];

//     // 3. Perspective Divide
//     // If w is 1.0 (typical for world transforms), this does nothing.
//     // If w is not 1.0 (projection), this scales the point into view space.
//     float invW = 1.0f / w;
//     return v3 {
//         rx * invW,
//         ry * invW,
//         rz * invW
//     };
// }

// PROC operator*( matrix m0,  v3 v0) -> v3
// {
//     v3 result;
//     result.x = m0.m11 * v0.x + m0.m12 * v0.y + m0.m13 * v0.z;
//     result.y = m0.m21 * v0.x + m0.m22 * v0.y + m0.m23 * v0.z;
//     result.z = m0.m31 * v0.x + m0.m32 * v0.y + m0.m33 * v0.z;
//     return result;
// }

matrix
matrix::unreal_to_opengl()
{
    matrix conversion = matrix { 1., 0., 0., 0.,
                                 0., 0., 1., 0.,
                                 0., -1., 0., 0.,
                                 0., 0., 0., 1. };
    return *this * conversion;
}

matrix
matrix::unreal_to_vulkan()
{
    /* x+ to z+ (forward)
       y+ to x+ (right)
       z+ to y- (up)

    NOTE: I got this very wrong before, I was trying to remap the xyz
    coordinates into their respective positions in Vulkan NDC coordinates,
    flipping the axis as necessary, this is NOT what I should have been doing. I
    should have been swapping the axis based on the *cardinal directions* I
    wanted. You may consider this North, West and Up, but in our semantics (and
    industry semantics) it is Forward-Right-Up (xyz in our system, z -y x in
    Vulkan NDC). Getting this wrong lead to the camera being rotated 90 degrees,
    and it is not trivial to debug why this is the case. */
    matrix conversion = matrix { 0., 1.,  0., 0.,
                                 0., 0., -1., 0.,
                                 1., 0.,  0., 0.,
                                 0., 0.,  0., 1. };
    return *this * conversion;
}

// static const v3_f32 arbitrary_axis = v3_f32{ 0.662f, 0.2f, 0.722f };
}
