
#include "include_core.h"

using namespace tyon;

PROC prototype_start() -> void
{
    array<config_pair> strings = config_file_load_strings(
        fmt::format( "{}/config/vulkan_debug_ids.txt",  TYON_ENGINE_PROJECT_ROOT ) );
}

int main()
{
    tyon::library_context _library = {};

    /** TODO: No good working dir right now

        TODO: Use project root for simple development, but really this should be
        development only and be packaged instead */
    tyon::file_set_working_directory( TYON_ENGINE_PROJECT_ROOT );

    // tyon::file_set_working_directory( tyon::file_self_directory().string() + "/.." );
    // NOTE: Must make library context first because it holds global allocators
    // We can actually set up some defautl arguments here before calling init
    tyon::library_context_init( &_library );
    tyon::g_logger->console_output_enabled = true;

    // TODO(mallchad): Okay what the actual fuck is the load order for these
    // modules because they're highly interdependant I know at the very least
    // thread_self_init comes after logging subsystem
    thread_options options = {
        .short_name = "test_main",
        .name = "test_main",
        .description = "",
        .scheduler_priority = 0,
        .permanant_block_size = 400_MiB,
        .scratch_block_size = 400_MiB
    };
    thread_self_init( options );

    // WARNING: Don't forget to init this either!
    tyon::command_init();
    // tyon::library_process_cmdline_args( argc, argv );

    // SECTION: Start prototyping code
    prototype_start();
}
