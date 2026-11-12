
// SECTION: Catch2 Includes
// NOTE: Unity build not supported for tachyon tests

// #include "../../external/catch2/src/catch2/catch_all.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <catch2/catch_test_case_info.hpp>

// SECTION: Tachyon Library Includes
#include "include_tachyon_lib_core.h"
// #include "../build_control/tachyon_lib_unity_core.cpp"

/* SECTION: Test Definitions */

#include <cstdlib>
#include <cstdio>
#include "include_core.h"


using namespace tyon;
static tyon::library_context _library = {};

void test_init()
{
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
    TYON_LOG( "Finished initializing for catch2 test" );

}

class catch2_main_hook : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;

    void testRunStarting(Catch::TestRunInfo const&) override {
        // Your global setup code here (e.g., Init Engine)
        test_init();
    }

    void testRunEnded(Catch::TestRunStats const&) override {
        // Your global teardown code here
    }
};
CATCH_REGISTER_LISTENER( catch2_main_hook );

TEST_CASE()
{
    tyon::render_args render_args;

    tyon::globals _tyon_global = {}; tyon::global = &_tyon_global;
    tyon::globals::primary_database = &_tyon_global;

    bool render_success = render_init( &render_args );
    REQUIRE( render_init );
    bool init_result = vulkan_init();
    REQUIRE( init_result );
    printf( "Test ended!\n" );
    i32 i_limit = 3;
    for (i32 i=0; i < i_limit; ++i)
    {
        render_tick();
    }

    render_destroy();
}
