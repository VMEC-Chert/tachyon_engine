
#include "include_core.h"


#include <SDL3/SDL.h>
namespace sdl
{
    #include <SDL3_ttf/SDL_ttf.h>
}
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_vulkan.h>

namespace tyon
{
    /** This is primarily for event processing*/
    PROC ui_sdl_mouse_button_update_down( SDL_MouseButtonEvent arg ) -> void;
    PROC ui_sdl_mouse_button_update_up( SDL_MouseButtonEvent arg ) -> void;

    struct sdl_window
    {
        uid id;
        fstring name;
        SDL_Window* handle = nullptr;
    };

    struct sdl_context
    {
        window* main_window = nullptr;
        sdl_window* main_window_sdl = nullptr;
        /** This is a text rendering subsystem that does font atlas
         * caching. This is required for performant text rendering. */
        sdl::TTF_TextEngine* text_engine;
        array<sdl_window> windows;
        sdl::TTF_Font* default_font = nullptr;
        f32 default_font_size = 16;
    };

    sdl_context* g_sdl = nullptr;

    // Platform Hooks
    PROC sdl_init() -> fresult
    {   PROFILE_SCOPE_FUNCTION();
        TYON_LOG( "Initialization Start for Platform SDL" );
        g_sdl = memory_allocate<sdl_context>( 1 );

        // NOTE: SDL must not ever move threads
        SDL_SetLogPriorities( SDL_LOG_PRIORITY_TRACE );

        if (g_render->window_platform == e_window_platform::x11)
        {   SDL_SetHint( SDL_HINT_VIDEO_DRIVER, "x11" );
        }
        if (g_render->window_platform == e_window_platform::wayland)
        {   SDL_SetHint( SDL_HINT_VIDEO_DRIVER, "wayland" );
        }
        if (g_render->window_platform == e_window_platform::windows)
        {   SDL_SetHint( SDL_HINT_VIDEO_DRIVER, "windows" );
        }

        if (REFLECTION_PLATFORM_LINUX)
        {
            if (g_render->renderdoc_attached || g_render->nsight_attached)
            {   SDL_SetHint( SDL_HINT_VIDEO_DRIVER, "x11" );
                g_render->window_platform = e_window_platform::x11;
            }
        }

        // TODO: Init more stuff here as you use more things
        SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS );
         // SDL_INIT_GAMEPAD

        // SECTION: TTF Font system setup
        // Setup default font
        sdl::TTF_Init();

        // TODO: Load font as asset
        ui_font& font = g_ui->default_font;
        file* noto_sans_file = entity_allocate( &g_library->files );
        *noto_sans_file = file_load_binary( "data/fonts/noto_sans/NotoSans-Regular.ttf" );
        SDL_IOStream* noto_sans_io = SDL_IOFromMem(
            noto_sans_file->memory.data, noto_sans_file->memory.size );
        sdl::TTF_Font* noto_sans = sdl::TTF_OpenFontIO( noto_sans_io, true, 18 );
        // TODO: Very bad assumption that the subpixel layout is LCD vertical grid
        // sdl::TTF_SetFontHinting( noto_sans, sdl::TTF_HINTING_LIGHT_SUBPIXEL );
        sdl::TTF_SetFontHinting( noto_sans, sdl:: TTF_HINTING_LIGHT );

        g_sdl->default_font = noto_sans;
        if (g_sdl->default_font)
        {   TYON_LOG( "Created default font" );
        }
        log_error_result( "Creating SDL TTF Default font", g_sdl->default_font == nullptr );

        g_sdl->text_engine = sdl::TTF_CreateSurfaceTextEngine();
        log_error_result( "Creating SDL TTF_TextEngine", g_sdl->text_engine == nullptr );

        // Enumerate video drivers
        array<fstring> video_drivers;
        TYON_LOG( "Enumerating SDL Video Drivers: " );
        for (i32 i=0; i<100; ++i)
        {
            cstring x_driver = SDL_GetVideoDriver( i );
            if (x_driver == nullptr) { break; }
            TYON_LOGF( "    {}", video_drivers.push_tail( x_driver ) );
        }

        const char* video_driver_sdl = SDL_GetCurrentVideoDriver();
        fstring video_driver = (video_driver_sdl ? video_driver_sdl : "");
        if (video_driver == "x11")
        {   g_render->window_platform = e_window_platform::x11;
        }
        else if (video_driver == "wayland")
        {   g_render->window_platform = e_window_platform::wayland;
        }
        else if (video_driver == "windows")
        {   g_render->window_platform = e_window_platform::windows;
        }

        TYON_LOGF( "Current SDL selected Video Driver/Window platform: {}", video_driver );
        TYON_LOG( "Initialization Complete for Platform SDL" );
        return true;
    }

    PROC sdl_tick() -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        sdl_event_process();
        return true;
    }

    PROC sdl_destroy() -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        SDL_DestroyWindow( g_sdl->windows[0].handle );
        sdl::TTF_CloseFont( g_sdl->default_font );
        sdl::TTF_Quit();
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD );
        SDL_Quit();

        g_sdl->~sdl_context();
        return true;
    }


    PROC sdl_window_open( window* arg ) -> fresult
    {   PROFILE_SCOPE_FUNCTION();
        TYON_LOG( "Opening Window using SDL platform" );

        sdl_window& platform_window = g_sdl->windows.push_tail({});
        arg->id = uuid_generate();
        entity_register_name( arg->id, arg->name );

        platform_window.id = arg->id;

        // TODO: Temporarily hardcoded to Vulkan window type
        platform_window.handle = SDL_CreateWindow(
            arg->title.c_str(),
            i32(arg->size.x),
            i32(arg->size.y),
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE );

        if ( platform_window.handle == nullptr)
        {   TYON_ERROR( "Failed to open SDL window" );
            return false;
        }
        // TODO: Hardcoded main window
        g_ui->main_window = arg;
        (void)&g_sdl->windows.push_tail( platform_window );

        // NOTE: Do this before showing the window so you don't see the ugly default platform icon
        // NOTE: It still shows the default icon, I don't know how to fix without an even uglier hack
        // stbi uses RGBA order reguardless of endianness so use the non-endian SDL_PIXELFORMAT_RGBA32
        // TODO: Fix this to use native format later, not important because only we use the engine
        SDL_Surface* icon = SDL_CreateSurfaceFrom(
            limit<i32>(arg->icon.size.x), limit<i32>(arg->icon.size.y), SDL_PIXELFORMAT_RGBA32,
            arg->icon.data, limit<i32>( arg->icon.stride_bytes() ));
        SDL_SetWindowIcon( platform_window.handle, icon );

        TYON_LOG( "Showing SDL Window" );
        SDL_ShowWindow( platform_window.handle );
        if (arg->maximized)
        {   SDL_MaximizeWindow( platform_window.handle );
            TYON_LOG( "Maximizing SDL window" );
        }

        i32 window_width = 0;
        i32 window_height = 0;
        SDL_GetWindowSize( platform_window.handle, &window_width, &window_height );
        TYON_LOGF( "Created window size, width: {} : height {}" , window_height, window_height );

        // TODO: Temporary
        SDL_StartTextInput( platform_window.handle );
        // SDL_SetWindowRelativeMouseMode( platform_window.handle, true );

        // if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0)
        // {
            // Display *xdisplay = (Display *)SDL_GetPointerProperty(
            //     SDL_GetWindowProperties(window), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
            // Window xwindow = (Window)SDL_GetNumberProperty(
            //     SDL_GetWindowProperties(window), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
            // if (xdisplay && xwindow)
            // {
            // }
        // } else if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0)
        // {
        //     auto window = platform_window.handle;
        //     auto window_props = SDL_GetWindowProperties( window );
        //     struct wl_display *display = (struct wl_display *)SDL_GetPointerProperty(
        //         window_props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, NULL);
        //     struct wl_surface *surface = (struct wl_surface *)SDL_GetPointerProperty(
        //         window_props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
        //     if (display && surface) {
        //         static WaylandRawInput input { display, surface };
        //     }
        // }

        return true;
    }

    PROC sdl_window_close( window* arg ) -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        sdl_window* platform_window = entity_search_id_array( &g_sdl->windows, arg->id ).match;
        SDL_DestroyWindow( platform_window->handle );
        TYON_LOGF( "Closed platform window '{}'", arg->name );
        return false;
    }

    // Internal
    PROC sdl_event_process() -> void
    {
        PROFILE_SCOPE_FUNCTION();
        SDL_PumpEvents();

        SDL_Event x_event;
        // Actually move step, not move speed
        f32 move_speed = 50.0f;
        while (SDL_PollEvent( &x_event ))
        {
            switch (x_event.type)
            {
                case SDL_EVENT_QUIT:
                {
                    global->kill_program = true;

                    /** NOTE: Hide all windows to make closing the application
                     * feel more responsive, even though platform-specific
                     * features and data integrity means it takes a lot longer
                     * to close the application than we'd prefer */
                    SDL_Window* x_window = g_sdl->windows[0].handle;
                    i32 i_limit = g_sdl->windows.size();
                    for (i32 i=0; i < i_limit; ++i)
                    {
                        SDL_Window* x_window = g_sdl->windows[i].handle;
                        SDL_HideWindow( x_window );
                    }
                    break;
                }
                case SDL_EVENT_WINDOW_RESIZED:
                    // NOTE: UI Camera sensor must always match the viewport,
                    // you can clip it however you like after
                    g_render->ui_camera.sensor_size.x = f32(x_event.window.data1);
                    g_render->ui_camera.sensor_size.y = f32(x_event.window.data2);
                    TYON_LOGF( "SDL Window resize event, new size: {}",
                               g_render->ui_camera.sensor_size );
                    sdl_window_size_refresh();
                    break;
                case SDL_EVENT_WINDOW_MOVED:
                    break;
                case SDL_EVENT_KEY_DOWN:
                {
                    SDL_KeyboardEvent e = x_event.key;
                    /** NOTE: Normal inputs should be disabled when in text input mode
                        to prevent silly double triggers */
                    // NOTE: A failed lock is a missed events, we absolutely cannot miss events.
                    std::unique_lock _lock { g_ui->actions_lock };
                    g_ui->actions_bound.map_procedure( [key_event_ = x_event.key](ui_temp_action& arg){
                        bool scancode_match = (arg.keyscan == key_event_.scancode);
                        auto layer_result = entity_search_id( &g_ui->action_layers, arg.action_layer );

                        // NOTE: Hardcoded text layer special casing
                        bool active_custom_layer = (layer_result.match_found &&
                                                    layer_result.match->inactive == false &&
                                                    g_ui->text_input_on == false);
                        // Is layer is unset its presumed its in the default global layer set
                        bool active_global_layer = (arg.action_layer.valid() == false &&
                                                    g_ui->text_input_on == false);
                        bool active_text_layer (g_ui->text_input_on &&
                                                arg.action_layer == g_ui->layer_text_input);
                        bool active_layer = (
                            active_custom_layer || active_global_layer || active_text_layer);

                        if (scancode_match && active_layer)
                        {   arg.triggered = true; }
                    });

                    // TODO HACK: Hadcoded text input backspace logic
                    if (g_ui->text_input_on)
                    {
                        bool key_backspace = (e.scancode == SDL_SCANCODE_BACKSPACE);
                        bool key_return = (e.scancode == SDL_SCANCODE_RETURN);
                        bool key_ctrl_modifier = (e.mod & SDL_KMOD_CTRL);
                        bool backward_delete_word = (key_backspace && key_ctrl_modifier);

                        fstring& input = g_ui->frame.state.select.text_input;
                        i64 size = input.size();
                        constexpr i64 command_size_limit = 500;
                        bool size_valid = (size > 0 && size < command_size_limit);
                        if (backward_delete_word && size_valid)
                        {
                            TYON_LOG( "console backward delete word" );
                            i64 i_reverse = 0;
                            char x_char = 0;
                            // Return true if it's a non-word character,
                            // otherwise a word-splitting character
                            auto word_splitting_char = [](char c) -> bool
                            {
                                return ( c == ' '   ||   // space
                                         c == '\t'  ||   // horizontal tab
                                         c == '\n'  ||   // line feed
                                         c == '\r'  ||   // carriage return
                                         c == '\v'  ||   // vertical tab
                                         c == '\f'  ||   // form feed

                                         // SECTION: punctuation / symbols
                                         c == '_'   ||
                                         c == '-'   ||
                                         c == '/'   ||
                                         c == '\\'  ||
                                         c == '\''  ||
                                         c == '"'   ||
                                         c == ':'   ||
                                         c == ';'   ||
                                         c == ','   ||
                                         c == '.'   ||
                                         c == '?'   ||

                                         // SETION: additional common separators
                                         c == '@'   ||
                                         c == '#'   ||
                                         c == '$'   ||
                                         c == '%'   ||
                                         c == '^'   ||
                                         c == '&'   ||
                                         c == '*'   ||
                                         c == '+'   ||
                                         c == '='   ||
                                         c == '~'   ||
                                         c == '`'   ||

                                         // SECTION: brackets
                                         c == '('   ||
                                         c == ')'   ||
                                         c == '{'   ||
                                         c == '}'   ||
                                         c == '['   ||
                                         c == ']'   ||
                                         c == '<'   ||
                                         c == '>' );
                            };
                            i64 new_size = size;
                            bool last_char_word_splitting = word_splitting_char( input[ size - 1 ] );
                            bool delete_splitting_not_word = last_char_word_splitting;
                            // TODO: Not unicode safe
                            for (i64 i=0; i < size; ++i)
                            {
                                i_reverse = (size -1 -i);
                                x_char = input[ i_reverse ];
                                TYON_LOG( "back delete walk char {} index {}", x_char, i_reverse );
                                bool space_char = std::isspace(x_char);
                                bool splitting_char = word_splitting_char( x_char );
                                   // NOTE: If we're find a non-splitter char we must keep it
                                if (delete_splitting_not_word && splitting_char == false)
                                {   new_size = (i_reverse + 1); break; }
                                else if (delete_splitting_not_word == false && splitting_char)
                                {   new_size = (i_reverse); break; }
                            }
                            bool reached_beginning = (i_reverse <= 0 && new_size > 0);
                            // Special casing, if the last char is itself an
                            // word splitting char we'll delte a single one
                            if (reached_beginning) { input.clear(); new_size = 0; }
                            TYON_LOG( "new input size {}", new_size );
                            input.resize( new_size );
                        }
                        else if (key_backspace && size_valid)
                        {
                            TYON_LOG("Backspace");
                            // Backspace input handling
                            /** Find the start of the last codepoint and subtract
                                that to know how much string length should be left

                                NOTE: Doesn't handle strange characters like invisible
                                ones, needs to handle that */
                            cstring last_char = (input.data() + size);
                            cstring back_one_utf8 = last_char;
                            u32 read_char = SDL_StepBackUTF8( input.data(), &last_char );
                            i64 final_size = last_char - input.data();
                            input.resize( final_size );
                        }
                        else if (key_return)
                        {
                            /* If command console is open then submit the
                             * command, if not then exit the text interface. In
                             * both cases clear the selection input */
                            bool console_open = g_ui->console.active;
                            if (console_open)
                            {
                                g_command->command_string_queue.push_tail( input );
                            }
                            else
                            {
                                ui_action_update_state(
                                    { .target_name = "universal_exit",
                                      .trigger_state = {true, false} } );
                            }
                        }
                    }
                    break;
                }
                case SDL_EVENT_KEY_UP:
                {
                    // NOTE: A failed lock is a missed events, we absolutely cannot miss events.
                    std::unique_lock _lock { g_ui->actions_lock };
                    g_ui->actions_bound.map_procedure( [key_event_ = x_event.key](ui_temp_action& arg){
                        if (arg.keyscan == key_event_.scancode && arg.toggle_state)
                        {   arg.triggered = false;
                            TYON_LOGF( "Action released: '{}'", arg.name );
                        }
                    });
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                {
                    SDL_MouseButtonEvent e = x_event.button;
                    // Set any actions to triggered
                    ui_sdl_mouse_button_update_down( e );
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_UP:
                {
                    SDL_MouseButtonEvent e = x_event.button;
                    // NOTE: A failed lock is a missed events, we absolutely cannot miss events.
                    ui_sdl_mouse_button_update_up( e );
                    break;
                }
                case SDL_EVENT_MOUSE_WHEEL:
                {
                    SDL_MouseWheelEvent e = x_event.wheel;
                    // Accumulate all scroll events across the entire frame
                    g_ui->frame.input.cursor_scroll += v2_f32 { e.x, e.y };
                    // TYON_LOGF( "SDL 2-Axis Mouse Scroll: {} {}", e.x, e.y );
                    // TYON_LOGF( "Mouse scroll change {}", g_ui->frame.input.cursor_scroll );
                    break;
                }
                case SDL_EVENT_MOUSE_MOTION:
                {
                    SDL_MouseMotionEvent e = x_event.motion;
                    g_ui->frame.input.cursor_update_time = e.timestamp;
                    // Automatically update the cursor into center origin world space
                    auto cursor_sdl = v2_f32{ e.x, e.y };
                    g_ui->frame.input.cursor = sdl_cursor_window_to_world( cursor_sdl ).yz();
                    g_ui->frame.input.cursor_delta = v2_f32{ e.xrel, e.yrel };
                    /* timestamp, windowID, SDL_MouseID which (unique mouse id),
                          SDL_MouseButtonFlags state, x, y, xrel, yrel */
                    // TYON_LOGF( "Mouse motion: [{} {}] Relative Motion: [{} {}]",
                               // e.x, e.y, e.xrel, e.yrel );
                    break;
                }
                case SDL_EVENT_TEXT_EDITING:
                {
                    // NOTE: Aparently this is for character construction like CJK languages?
                    break;
                }
                case SDL_EVENT_TEXT_INPUT:
                {
                    SDL_TextInputEvent e = x_event.text;
                    if (g_ui->text_input_on)
                    {   g_ui->frame.state.select.text_input += e.text; }
                    break;
                }
                default:
                {
                    // break;
                }
            }
        }
    }

    PROC sdl_vulkan_surface_create(
        window* window,
        VkInstance vk_instance,
        const struct VkAllocationCallbacks* vk_allocator,
        VkSurfaceKHR* surface
    ) -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        if (window == nullptr)
        {   TYON_ERROR( "Window is nullptr" );
            return false;
        }
        auto search = g_sdl->windows.linear_search( [=]( sdl_window& x ) {
            return x.id == window->id; } );
        if (search.match_found == false)
        {   return false;
        }

        auto platform_window = search.match;
        bool create_ok = SDL_Vulkan_CreateSurface(
            platform_window->handle, vk_instance, vk_allocator, surface );
        if (create_ok == false)
        {   TYON_ERROR( "Failed to create Vulkan surface using SDL Platform" );
            return false;
        }
        TYON_LOG( "Created Vulkan surface using SDL Platform" );
        return true;
    }

    PROC sdl_create_platform_subsystem() -> platform_subsystem
    {
        PROFILE_SCOPE_FUNCTION();
        platform_subsystem result = {
            .name = "tyon::sdl",
            .id = uuid_generate(),
            .active = true,

            .subsystem_dependencies = { "tyon::library", "tyon::render" },
            .init = sdl_init,
            .tick = sdl_tick,
            .destroy = sdl_destroy,
            .window_open = sdl_window_open,
            .window_close = sdl_window_close,
            .vulkan_surface_create = sdl_vulkan_surface_create
        };
        entity_register_name( result.id, result.name );
        return result;
    }

    PROC sdl_render_text( ui_drawable* arg ) -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        text_drawable& props = arg->text;
        SDL_Color sdl_white = { 255, 255, 255, 255 };
        bool text_ok = false;
        bool text_changed = (props.text != props.previous_text);
        i32 width {};
        i32 height {};

        bool skip_rendering = (text_changed == false);
        if (skip_rendering)
        {   return false; }

        sdl::TTF_Text* sdl_text = raw_pointer(props.sdl_text);
        if (props.sdl_text == nullptr)
        {   sdl_text = sdl::TTF_CreateText(
                g_sdl->text_engine, g_sdl->default_font, props.text.data(), props.text.size() );
            props.sdl_text = sdl_text;
        }
        text_ok = bool(props.sdl_text);
        // TYON_LOG( "Rendering text" );
        ERROR_GUARD( props.sdl_text, "Major issue if false" );

        v3_f32 draw_position;
        if (props.wrapped && text_ok)
        {
            i32 wrap_pixels = i32(props.bounding_box.x);
            // NOTE: zero means wrap on newline
            bool wrap_ok = sdl::TTF_SetTextWrapWidth( (sdl::TTF_Text*)(props.sdl_text), wrap_pixels );
        }
        else
        {
            // NOTE: If we're not wrapping we're going to try to center the text
            i32 ascent = sdl::TTF_GetFontAscent( g_sdl->default_font );
            i32 descent = sdl::TTF_GetFontDescent( g_sdl->default_font );
            i32 line_skip = sdl::TTF_GetFontLineSkip( g_sdl->default_font );
            draw_position.y = (props.bounding_box.y - line_skip) / 2.0;
        }

        // Have to do this after changing settings like wrap length
        bool size_ok = sdl::TTF_GetTextSize( sdl_text, &width, &height );
        // Use BGRA format to save round trip convertion in Vulkan
        /** NOTE: We're going to be confining the text to within a predefined
            bounding box generally limited to the size of the widget, if it goes
            over the bounds, oh well, it gets clipped, but its generally a bug
            if this does happen. */
        SDL_Surface* sdl_surface = SDL_CreateSurface(
            i32(props.bounding_box.x), i32(props.bounding_box.y), SDL_PIXELFORMAT_BGRA8888 );
        props.sdl_surface = sdl_surface;

        if (sdl_surface && text_ok)
        {
            props.rendered_size = { f32(width), f32(height) };
            TTF_SetTextString( sdl_text, props.text.data(), props.text.size() );
            text_ok = sdl::TTF_DrawSurfaceText(sdl_text, draw_position.x, draw_position.y, sdl_surface );
            // Update text state
            props.previous_text = props.text;
        }

        if (sdl_surface)
        {
            ERROR_GUARD( sdl_surface->format == SDL_PIXELFORMAT_BGRA8888,
                         "Our internal API must have changed." );
            image<rgba> surface_view;
            surface_view.data = raw_pointer(sdl_surface->pixels);
            surface_view.size = { sdl_surface->w, sdl_surface->h };
            surface_view.stride_bytes_ = sdl_surface->pitch;
            surface_view.format = color_format::bgra8;

            // Deallocate old image
            g_allocator->deallocate( arg->image_.image.data );
            arg->image_.image = image_packed_from_simd( surface_view );
            arg->image_.write_timestamp = time_now_ns();
            // NOTE: We're going to move the image into the correct format
            // straight up to save on formatting performance
            arg->image_.image.format = e_color_format::bgra8;
            /* NOTE: We destroyed the sdl_surface here previously but it's
             * convenient to keep it around for now */
        }
        // NOTE: Not caching many results, destroy everything
        // NOTE: Safe to pass nullptr to SDL destroy functions
        SDL_DestroySurface( (SDL_Surface*)(props.sdl_surface ));
        // Defer it to another time
        // sdl::TTF_DestroyText( sdl_text );
        return true;
    }

    PROC sdl_is_window_visible( sdl_window* arg ) -> fresult
    {
        // TODO: FIXME
        if (arg == nullptr)
        {   arg = &g_sdl->windows[0];
        }

        u32 window_flags = SDL_GetWindowFlags( arg->handle );
        bool result = ((window_flags & SDL_WINDOW_MINIMIZED) &&
                       (window_flags & SDL_WINDOW_HIDDEN));
        return result;
    }

    PROC sdl_window_size_refresh() -> fresult
    {
        window* main_window = g_ui->main_window;
        sdl_window* sdl_main_window  = &g_sdl->windows[0];
        i32 window_width = 0;
        i32 window_height = 0;
        SDL_GetWindowSize( sdl_main_window->handle, &window_width, &window_height );
        main_window->size = { f32(window_width), f32(window_height) };
        return false;
    }

    PROC sdl_cursor_window_to_world( v2_f32 cursor ) -> v3_f32
    {
        v3_f32 result = {
            0.0,
            (cursor.x - g_ui->main_window->size.x / 2),
            -(cursor.y - g_ui->main_window->size.y / 2),
        };
        // TYON_LOG( "transformed cursor {}", result );
        return result;
    }

    PROC ui_sdl_mouse_button_update_down( SDL_MouseButtonEvent arg ) -> void
    {
        // NOTE: A failed lock is a missed events, we absolutely cannot miss events.
        std::unique_lock _lock { g_ui->actions_lock };
        g_ui->actions_bound.map_procedure( [button_event = arg](ui_temp_action& arg) {
            if (arg.sdl_mouse_button == button_event.button)
            {
                arg.triggered = true;
            }
        });
    }

    PROC ui_sdl_mouse_button_update_up( SDL_MouseButtonEvent arg ) -> void
    {
        std::unique_lock _lock { g_ui->actions_lock };
        g_ui->actions_bound.map_procedure( [e = arg](ui_temp_action& arg){
            if (arg.sdl_mouse_button == e.button && arg.toggle_state)
            {   arg.triggered = false;
                TYON_LOGF( "Action released: '{}'", arg.name );
            }
        });
    }

    PROC sdl_cursor_show( bool shown ) -> void
    {   if (shown) { SDL_ShowCursor(); }  else { SDL_HideCursor(); } }

    PROC sdl_keycode_string( SDL_Keycode arg ) -> fstring
    {
        cstring name = SDL_GetKeyName( arg );
        return (name ? name : "");
    }

    PROC sdl_scancode_string( SDL_Scancode arg ) -> fstring
    {
        cstring name = SDL_GetScancodeName( ::SDL_Scancode(i32(arg)) );
        return (name ? name : "");
    }


}
