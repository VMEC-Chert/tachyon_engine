
#include "include_core.h"

using namespace tyon;

struct config_option
{
    fstring name = "";
    fstring value = ""
};

struct config_pair
{
    fstring name;
    fstring value;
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
    fstring config_filename = fmt::format( "{}/config/vulkan_debug_ids.txt",  TYON_ENGINE_PROJECT_ROOT );
    file config_file = file_load_binary( config_filename );

    // Search through newlines
    array<config_pair> config_options;
    config_.reserve( 100 );
    config_keys.reserve( 100 );
    array<i32> i_newlines;
    raw_pointer data = config_file.memory.data;

    char x_char = 0;
    fstring x_string;
    config_pair x_option;
    // assignment operator detected, a key will be provided
    bool assignment_flag = false;
    i64 i_limit = config_file.memory.size;
    for (i64 i = 0; i < i_limit; ++i)
    {
        x_char = data[i];
        if (x_char == '\n')
        {
            TYON_LOG( "Found config string: ", x_string );
            x_option.value = x_string;
            config_options.push_tail( x_option );
            x_string = "";
            assignment_flag = false;
            i_newlines.push_tail( i );
        }
        bool ignored_char = (x_char == ' ');
        bool assignment_operator = (x_char == '=');
        if (ignored_char)
        {   continue; }
        if (assignment_operator)
        {
            assignment_flag = true;
            x_option.x_value = x_string;
            x_string = "";
            continue;
        }
        x_string.push_back( x_char );
    }
}
