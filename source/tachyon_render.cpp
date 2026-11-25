
#include "include_core.h"

namespace tyon
{

render_context* g_render = nullptr;

platform_subsystem* sdl = nullptr;

PROC render_thread( render_args* args ) -> void
{
    thread_options options = {
        .short_name = "render",
        .name = "name",
        .description = "GPU Orchestration, windowing and UI subsystems",
        .scheduler_priority = -10,
        .permanant_block_size = 400_MiB,
        .scratch_block_size = 400_MiB
    };

    thread_self_init( options );

    render_init( args );
    while (global->kill_program == false && thread_self_interupt() == false)
    {
        time_monotonic next_frame = time_now() + 16666us;
        render_tick();
        std::this_thread::sleep_until( next_frame );
    }
    render_destroy();
}

PROC render_init( render_args* args ) -> fresult
{
    PROFILE_SCOPE_FUNCTION();
    TYON_LOG( "Starting render initialization" );

    // TODO: Much of this logic should be moved into a seperate "engine" initialization

    /** NOTE: Set working directory to 1 above binary to allow access to directories like so
        data/ data/shaders runtime/
        This is a standardized file system I used and requires packaging to use correctly
     */
    tyon::file_set_working_directory( tyon::file_self_directory().string() + "/.." );

    g_render = memory_allocate<render_context>( 1 );
    sdl = memory_allocate<platform_subsystem>(1);
    *sdl = sdl_create_platform_subsystem();

    g_render->args = *args;

    bool invalid_window = (args->default_window.size.x == 0);
    if (invalid_window)
    {   TYON_ERROR( "Invalid window args passed to render_init, setting default window" );
        g_render->args = g_render->config.default_args;
    }

    /* If nsight or renderdoc is attached it will break with wayland, so we
       should try to disable pre-emptively that if possible. */
    if (REFLECTION_PLATFORM_LINUX)
    {   char* renderdoc_env = std::getenv( "ENABLE_VULKAN_RENDERDOC_CAPTURE" );
        cstring x11_env_cstring = std::getenv( "DISPLAY" );
        cstring wayland_env_cstring = std::getenv( "WAYLAND_DISPLAY" );
        fstring x11_env = (x11_env_cstring ? x11_env_cstring : "");
        fstring wayland_env = (wayland_env_cstring ? wayland_env_cstring : "");
        if (renderdoc_env && renderdoc_env[0] == '1')
        {   TYON_LOG( "Renderdoc is attached and doesn't support Wayland on Linux, falling back to X11" );
            g_render->renderdoc_attached = true;
        }
    }

    cmdline_argument window_arg = g_library->cmdline_arguments.linear_search(
        []( cmdline_argument& arg ) {
        return arg.name == "window_platform"; }).copy_default( {} );
    fstring window_platform = window_arg.value.get_string().copy_default("");
    if (window_platform.size())
    {   TYON_LOGF( "Selected window_platform arg '{}'", window_platform );
        if (window_platform == "x11")
        {   g_render->window_platform = e_window_platform::x11;
        }
        else if (window_platform == "wayland")
        {   g_render->window_platform = e_window_platform::wayland;
        }
        else if (window_platform == "windows")
        {   g_render->window_platform = e_window_platform::windows;
        }
        else
        {   TYON_ERROR( "window_platform specified on command line does not match known platform" );
        }
    }

    // TODO: Temporary location
    auto debugger_search = g_library->cmdline_arguments.linear_search(
        []( cmdline_argument& arg ) {
        return arg.name == "debugger_mode"; });
    if (debugger_search.match_found)
    {   global->debugger_mode = true; }

    // SDL needs to setup after the render context but before vulkan init
    sdl->init();

    sdl->window_open( &g_render->args.default_window );

    /* This "camera" is for UI usage... So the sensor size should be the window
     * size, and all the primitives exactly on the near clip or slightly
     * behind. */
    g_render->ui_camera = scene_camera {
        .transform {
            /* Move it back a bit to make -1 to 1 fit inside the view frustum.
               2 seems to be the right number for this. */
            .translation = { -2.0, 0.0, 0.0 },
            .rotation = { 0.0, 0.0, 0.0 * 6.28 }
        },
        // TODO: Good size for UI, needs to be updated on the fly though...
        // This has been done for Vulkan, but no other backend
        .sensor_size = g_render->args.default_window.size,
        .near_clip = 1.0f,
        // Fairly generous far clip for random 3D UI effects if we want that
        .far_clip = 2000.0f
    };

    bool vulkan_ok = false;
    bool opengl_ok = false;

    switch (global->render_backend)
    {
        case e_render_backend::vulkan:
            // x11_init();
            // x11_window_open();
            vulkan_ok = vulkan_init();
            break;
        case e_render_backend::opengl:
            // opengl_ok = opengl_init(); break;
            TYON_BREAK();
            break;
        default: break;

    }
    // Should be good to start the UI now
    ui_init();
    return true;
}

PROC render_destroy() -> void
{
    vulkan_destroy();
}

PROC render_tick_start() -> void
{
    PROFILE_SCOPE_FUNCTION();
    // SECTION: Reset data for new frame
    g_thread->scratch->blank_all();
    g_render->draw_queue_mesh.reset();
    g_render->draw_queue_image.reset();
    // Add the permanant draws back onto the draw list
    g_render->permanent_draw_queue_image.map_procedure( []( auto& arg) {
        g_render->draw_queue_image.push_tail( arg); });

}

PROC render_tick() -> void
{
    ui_tick();
    switch (global->render_backend)
    {
        case e_render_backend::vulkan:
            vulkan_tick();
            break;
        case e_render_backend::opengl:
            TYON_BREAK();
            break;
        default: break;
    }
}

PROC mesh_init( mesh* arg ) -> fresult
{
    PROFILE_SCOPE_FUNCTION();
    if (arg->id.valid())
    {   TYON_ERRORF( "Tried to initialize already initialize mesh '{}'", arg->name );
        return false;
    }
    if (arg->vertexes.size() <= 0)
    {   TYON_ERRORF( "Tried to initialize mesh '{}' with {} vertexes",
                       arg->name, arg->vertexes.size() * 3 );
        return false;
    }

    arg->id = uuid_generate();
    arg->faces_n = limit<i32>( arg->vertexes.size() / 3 );
    arg->vertexes_n = limit<i32>( arg->vertexes.size() );
    arg->vertex_indexes_n = limit<i32>( arg->vertex_indexes.size() );

    TYON_LOG( "Created mesh: ")
    TYON_LOGF( "    ID: {}", arg->id );
    TYON_LOGF( "    Name: {}", arg->name );
    TYON_LOGF( "    Faces: {}", arg->faces_n );
    TYON_LOGF( "    Vertexes: {}", arg->vertexes_n );
    TYON_LOGF( "    Vertex Indexes: {}", arg->vertex_indexes_n );
    return true;
}

PROC mesh_bounding_box_3d( mesh* arg ) -> box_3d
{
    return {};
}

PROC mesh_bounding_box_2d( mesh* arg ) -> box_2d
{
    box_2d result;
    f32 up = 0.0;
    f32 down = 0.0;
    f32 left = 0.0;
    f32 right = 0.0;
    // TODO: hardcoded for screen camera coordinates
    arg->vertexes.map_procedure( [&] (v3_f32 a1) {
        // Iterate over and find the furthest extents of the mesh
        right = (a1.y > right ? a1.y : right);
        left  = (a1.y < left  ? a1.y : left);
        up    = (a1.z < up    ? a1.z : up);
        down  = (a1.z > down  ? a1.z : down);
    } );
    f32 left_right_distance = (left - right);
    f32 up_down_distance = (up - down);
    // NOTE: Whatever you pick make sure you subtract from left argument of the distance calculation
    result.size.x = absolute(left_right_distance);
    result.size.y = absolute(up_down_distance);
    result.position.x = (left - left_right_distance);
    result.position.y = (up - up_down_distance);
    return result;
}

}
