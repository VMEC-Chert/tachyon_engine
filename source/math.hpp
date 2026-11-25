
#pragma once

namespace tyon
{

// Gurantee vectors are packed tightly because of OpenGL functions
#pragma pack(push, 1)

struct stl_facet
{
    v3_f32 normal;
    v3_f32 v1;
    v3_f32 v2;
    v3_f32 v3;
    u16 attribute_width = 0; // Never use, not common STL format
};

struct stl_triangle
{
    f32 normal_x;
    f32 normal_y;
    f32 normal_z;

    f32 v1_x;
    f32 v1_y;
    f32 v1_z;

    f32 v2_x;
    f32 v2_y;
    f32 v2_z;

    f32 v3_x;
    f32 v3_y;
    f32 v3_z;

    u16 attribute_width;
};
#pragma pack(pop)


using ftransform = transform_3d;

// // PROC operator*( matrix m0,  v3 v0) -> v3;

// // PROC matrix_projection_create() -> matrix;

// PROC matrix_create_translation( v3 a ) -> matrix;

// // Create a Euler Rotation Matrix with w component being around an arbitrary axis
// PROC matrix_create_rotation( v3 euler, f32 arbitrary = 0 ) -> matrix;

// // Create a Euler Rotation Matrix with w component being around an arbitrary axis
// PROC matrix_create_scale( v3 a ) -> matrix;

// PROC matrix_create_transform( ftransform arg ) -> matrix;

// /** Specialized form of the transform matrix which applies to the whole world rather than an object.

//     This means the rotation is inversed and the translation negated such that
//     world transforms such that the subject of the camera (where it's pointing)
//     arrives forward of the origin of clip space. Because we're moving the world
//     in front of the camera, instead of the camera towards the world- it is
//     inversed. */
// PROC matrix_camera_view( ftransform arg ) -> matrix;

// /** Create a 3D coordinate using Forward Right Up (FRU) cardinal directions.

//     NOTE: This is valid for UI oriented cameras too. */
// PROC v3_fru( f32 forward, f32 right, f32 up ) -> v3;

// /** Create a 3D coordinate using Left Up Right (LUF) cardinal directions */
// PROC v3_luf( f32 left, f32 up, f32 forward ) -> v3;

// /** Generate a 'back' facing 2 triangle rectangle with counter clockwise winding order */
// PROC geometry_rectangle( v2 size /* TODO: front face direction */ ) -> array<v3>;


}
