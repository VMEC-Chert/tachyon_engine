
#include "include_core.h"

/**
   TODO: A way to add elements, like a slider, button or spinner
   TODO: A global state for these variables.
   TODO: A way to define an "On action" function.
*/

namespace tyon
{
    ui_context* g_ui = nullptr;
    PROC ui_init() -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        if (g_ui != nullptr)
        {   TYON_ERROR( "ui_context is already initialized" );
            return false;
        }
        g_ui = memory_allocate<ui_context>(1);

        /** Statically size array to prevent reallocation invalidation bugs */
        g_ui->widgets.entities.change_allocation( 1000 );
        g_ui->drawables.entities.change_allocation( 1000 );
        g_ui->action_layers.entities.change_allocation( 1000 );

        // SECTION: Initialize keybinds and actions
        ui_action_layer* text_input = entity_allocate( &g_ui->action_layers );
        text_input->name = "text_input";
        g_ui->layer_text_input = text_input->id;

        ui_temp_action command_console_open;
        command_console_open.name = "command_console_open";
        command_console_open.keyscan = SDL_SCANCODE_GRAVE;
        command_console_open.action_layer = g_ui->layer_text_input;
        g_ui->command_console_open = ui_action_create( &command_console_open );

        ui_temp_action universal_exit;
        universal_exit.name = "universal_exit";
        universal_exit.keyscan = SDL_SCANCODE_ESCAPE;
        universal_exit.action_layer = g_ui->layer_text_input;
        g_ui->universal_exit = ui_action_create( &universal_exit );

        ui_temp_action custom_cursor;
        custom_cursor.name = "ui_custom_cursor_toggle";
        custom_cursor.keyscan = SDL_SCANCODE_F2;
        g_ui->custom_cursor = ui_action_create( &custom_cursor );

        ui_temp_action mesh_debug_cycle;
        mesh_debug_cycle.name = "ui_mesh_debug_cycle";
        mesh_debug_cycle.keyscan = SDL_SCANCODE_F3;
        g_ui->mesh_debug_cycle = ui_action_create( &mesh_debug_cycle );
        ui_temp_action print_names {
            .name = "entity_print_names",
            .keyscan = SDL_SCANCODE_F12
        };
        g_ui->entity_print_names = ui_action_create( &print_names );

        ui_temp_action widget_move {
            .name = "ui_widget_move",
            .keyscan = SDL_SCANCODE_SPACE,
            .toggle_state = true
        };
        g_ui->widget_move = ui_action_create( &widget_move );

        ui_temp_action cursor_select {
            .name = "ui_cursor_select",
            .keyscan = SDL_SCANCODE_RETURN,
            .sdl_mouse_button = i32(e_ui_mouse_button::left),
        };
        g_ui->cursor_select = ui_action_create( &cursor_select );

        ui_temp_action hide_widget {
            .name = "ui_hide_widget",
            .keyscan = SDL_SCANCODE_F4,
        };
        g_ui->hide_widget = ui_action_create( &hide_widget );

        ui_init_prototyping();

        // Initialize graphical command console stuff
        ui_console_init( &g_ui->console );

        TYON_LOG( "UI Initialized" );

        return true;
    }

    PROC ui_tick() -> void
    {
        PROFILE_SCOPE_FUNCTION();
        ui_tick_start();
        sdl->tick();

        // TYON_LOG( g_ui->input.mouse_scroll.y );

        // Update console commands
        auto console_s = entity_search_id( &g_ui->drawables, g_ui->console.input_drawable );
        if (console_s.match_found)
        {   console_s.match->text.text = g_ui->console.input; }

        ui_tick_prototyping();

        if (ui_action_triggered( g_ui->command_console_open ))
        {   ui_console_open( &g_ui->console, !g_ui->console.active ); }

        if (ui_action_triggered( g_ui->universal_exit ))
        {   // TODO: This needs to be generalized to any active layers/modes, not just text input
            g_ui->text_input_on = false;
            g_ui->console.active = false;
            ui_console_open( &g_ui->console, g_ui->console.active );
            auto& select = g_ui->frame.state.select;
            select.target_widget = {};
            select.selected_widget = {};
            select.unselected_interact = select.selected_interact;
            select.selected_interact = {};
            select.cursor_select_start_position = false;
            select.text_input = "";
        }

        if (ui_action_triggered( g_ui->mesh_debug_cycle ))
        {
            e_vulkan_shader_debug mesh_cycle[] = {
                e_vulkan_shader_debug::none, e_vulkan_shader_debug::vertex_weighted,
                e_vulkan_shader_debug::triangle_mosaic
            };
            g_vulkan->mesh_debug_mode_cycle = (++g_vulkan->mesh_debug_mode_cycle % 3);
            g_vulkan->mesh_debug_mode = mesh_cycle[ g_vulkan->mesh_debug_mode_cycle ];
        }

        if (ui_action_triggered( g_ui->entity_print_names ))
        {   for (const auto& x : g_entity->names)
            {   TYON_LOGF( "UUID {} : Name: '{}'", x.first, x.second ); }
        }

        /* Update virtual cursor */
        if (auto cursor = entity_search_name( &g_ui->widgets, "test_ui_cursor" ).match)
        {
            if (ui_action_triggered( g_ui->custom_cursor ))
            {   bool_flip(cursor->inactive);
                sdl_cursor_show( cursor->inactive == true );
            }
            // TODO: Doesn't handle 3D cursors
            auto c = g_ui->frame.input.cursor;
            cursor->transform.translation.y = c.x;
            cursor->transform.translation.z = c.y;
        }

        // Widgets first to update transforms, then drawables
        // NOTE:: Widgets have no data dependences on drawables at all
        entity_tick_all( &g_ui->widgets, ui_widget_tick );

        // Post-Tick Input Handlings
        ui_frame& frame = g_ui->frame;
        auto depth_importance_comparator = []( ui_widget_processed& lhs, ui_widget_processed& rhs ) {
            bool lhs_higher = (lhs.depth < rhs.depth);
            bool depth_same = (lhs.depth == rhs.depth);
            i64 lhs_box_area = (lhs.world_bounding_box.size.x *
                                lhs.world_bounding_box.size.y);
            i64 rhs_box_area = (rhs.world_bounding_box.size.x *
                                rhs.world_bounding_box.size.y);
            bool lhs_box_smaller = (lhs_box_area < rhs_box_area);
            /** If we have the same depth we need some deterministic
                sorting algorithm alternative to make it intuitive,
                area is the current candidate.  Smaller boxes are
                ordered before (return false) as we assume the most
                precise cursor placement is the intentional on (vs
                all encompassing widgets like the screen that are
                ALWAYS hit. */
            return (depth_same ? lhs_box_smaller : lhs_higher);;
        };
        std::sort( frame.widgets_processed.begin(), frame.widgets_processed.end(),
                   depth_importance_comparator );
        std::sort( frame.widget_cursor_collisions.begin(), frame.widget_cursor_collisions.end(),
                   depth_importance_comparator );

        i64 cursor_collisions_size = frame.widget_cursor_collisions.size();
        bool collisions_exist = (cursor_collisions_size > 0);
        ui_select_state& select = g_ui->frame.state.select;
        bool widget_move_triggered = false;
        widget_move_triggered = ui_action_triggered( g_ui->widget_move);
        // This causes an visual interaction change so we need to record that
        ui_interact_info widget_move_interact;
        widget_move_interact.visual_only_update = true;
        if (collisions_exist)
        {
            /** NOTE: This is not strictly correct, clampig to size() - 1 may
             * yield -1 on 0 size, this is not a huge issue as it will not be
             * valid and will trigger an assertion or UB on clamp, so this has
             * to be within the collisions_exist branch
             */
            select.target_widget_depth_stack_i =
                std::clamp<i64>( select.target_widget_depth_stack_i, 0, cursor_collisions_size - 1 );

            pointer<ui_widget_processed> collision_widget =
                &frame.widget_cursor_collisions[ select.target_widget_depth_stack_i ];
            bool first_down = select.selected_widget.valid() == false;
            if (widget_move_triggered && first_down)
            {
                select.selected_widget = collision_widget->id;
                pointer<ui_widget> real_widget =
                    entity_search_id( &g_ui->widgets, collision_widget->id ).match;
                // TYON_LOGF( "Mouse collision with widget {} {}",
                // real_widget->name, real_widget->id );
                select.cursor_select_start_position = frame.input.cursor;
                frame.state.cursor_target_original_transform = real_widget->transform;
                // TYON_LOGF( "Widget move action first_down start",
                // frame.state.cursor_target_original_transform.translation );
            }

            // SECTION: Focus Action handling
            pointer focus_widget = &frame.widget_cursor_collisions[ select.target_widget_depth_stack_i ];
            pointer<ui_widget> real_focus = entity_search_id(
                &g_ui->widgets, focus_widget->id ).match;
            bool hide_widget = (focus_widget && real_focus && ui_action_triggered( g_ui->hide_widget ));
            if (hide_widget)
            {
                bool_flip(real_focus->inactive);
            }
        }

        // TYON_LOGF( "widget_selected_mode {} uuid {} widget move action {} ",
        // widget_selected_mode, frame.cursor_target_down.valid(), widget_move_triggered );
        pointer<ui_widget> real_widget = entity_search_id(
            &g_ui->widgets, select.selected_widget.untyped() ).match;
        bool widget_selected_mode = (select.selected_widget.valid()) && real_widget;
        if (widget_move_triggered && widget_selected_mode)
        {
            widget_move_interact.focused = true;
            /** NOTE: Override the selected widgets draw state to reflect what
             * we're doing. Collisions use previous frame's transforms so the
             * cursor can be out of sync with the colliding widget's bounding
             * box and cause flickering as it transitions visuasl in and out of
             * focus */
            widget_move_interact.widget = select.selected_widget.untyped();
            g_ui->frame.interact_events.push_tail( widget_move_interact );

            // static auto break_timer = time_periodic{ 2s };
            // if (break_timer) { TYON_BREAK(); }
            pointer<ui_widget> real_widget =
                entity_search_id( &g_ui->widgets, select.selected_widget.untyped() ).match;
            // TODO: Will break with scaling / deep nestwork hierarhy due to
            // not reverse transforming the cursor back into local space

            // NOTE: Find the difference between action start and current cursor
            // and recombine it with the original transform
            // TODO: Needs to be changed with something more generic
            v2_f32 cursor_delta = frame.input.cursor - select.cursor_select_start_position;
            v2_f32 new_pos = frame.state.cursor_target_original_transform.translation.yz() + cursor_delta;
            real_widget->transform.translation = { 0.0, new_pos.x, new_pos.y };
            // TYON_LOGF(
                // "Widget moved to new target_down_pos {} down_pos_old {}"
                // "pos {} move_delta {} cursor_world {}",
                // frame.cursor_target_down_position, g_ui->frame_prev.cursor_target_down_position,
                // new_pos, cursor_delta, frame.cursor_world
            // );
        }
        else if (widget_selected_mode)
        {
            // Move triggered must have ended, reset state
            select.target_widget = uid{};
            select.selected_widget = uid{};
            select.target_widget = {};
            select.target_widget_depth_stack_i = 0;
            select.target_widget_layer = 0;
            select.target_widget_depth = 0;
            select.cursor_select_start_position = {};
            // TYON_LOG( "Cleared widget selection state" );
        }

        i64 i_limit_widgets = frame.widgets_processed.size();
        pointer<ui_widget_processed>  x_widget;
        for (i64 i=0; i < i_limit_widgets; ++i)
        {
            // TODO: Non-Input Handling
        }

        i64 i_limit_interact = g_ui->interactables.entities.size();
        pointer<ui_interactable> x_interact = nullptr;
        /** NOTE if cursor select is triggered then we must consume it on the
         * frame where it is relevant. Failing to consume it leads to delayed
         * triggers which is erroneous behaviour and will lead to the user
         * triggering things they didn't mean.
         *
         * NOTE: This is act-on-press */
        bool select_triggered = ui_action_triggered( g_ui->cursor_select );
        pointer<ui_widget_processed> collision_widget;
        uid collision_id;
        if (collisions_exist)
        {
            collision_widget = &frame.widget_cursor_collisions[ select.target_widget_depth_stack_i ];
            collision_id = collision_widget->id;
        }

        for (i64 i=0; i < i_limit_interact; ++i)
        {
            x_interact = &g_ui->interactables.entities[i];
            bool target_matches_interact = (x_interact->widget == collision_id);
            bool target_matches_selected = (select.selected_widget == collision_id);
            ui_interact_info interact_info;
            // Set basic interact info
            interact_info.interact = x_interact->id;
            interact_info.context = x_interact->tick_context;
            interact_info.widget = x_interact->widget;

            bool widget_focused = (target_matches_interact);
            if (widget_focused)
            {   fstring_view widget_name = entity_lookup_name( collision_id );
                TYON_LOGF( "Interacted with widget '{}'", widget_name );
                interact_info.focused = true;
                // interact will become the new selection
                if (select_triggered)
                {
                    // Save the selected ui_interact
                    select.selected_interact = x_interact->id;
                }
                interact_info.select_start = select_triggered;
            }
            // Signal selected state if stated
            bool interact_currently_selected = (x_interact->id == select.selected_interact);
            interact_info.select_on = interact_currently_selected;

            auto interact_event = g_ui->frame.interact_events.linear_search(
                [widget_id = x_interact->widget]( auto& foo ) {
                return foo.widget.untyped() == widget_id; }).match;
            // NOTE: Overrides must update last to not be overwritten
            bool interact_event_override = (interact_event != nullptr);
            if (interact_event_override)
            {
                // NOTE: We need to selectively override to prevent breaking things
                interact_info.focused = interact_event->focused;
                interact_info.select_start = interact_event->select_start;
                interact_info.select_on = interact_event->select_on;
                interact_info.visual_only_update = interact_event->visual_only_update;
            }
            // NOTE: Can make this save performance by making it event-driven
            x_interact->tick.invoke( x_interact->tick_context, interact_info );
        }

        if (g_ui->console.active)
        {
            pointer console_output =  entity_search_id(
                &g_ui->drawables, g_ui->console.output_drawable ).match;
            i64 log_size = g_logger->entries.size();
            if (absolute(g_ui->frame.input.cursor_scroll.y)  > 0.1f)
            {
                g_ui->console.log_line_follow_on = false;
                g_ui->console.log_line_current += g_ui->frame.input.cursor_scroll.y;
            }
            bool scrolled_past_end = (g_ui->console.log_line_current >= log_size );
            if (scrolled_past_end || g_ui->console.log_line_follow_on)
            {
                // Enable follow mode
                g_ui->console.log_line_follow_on = true;
                g_ui->console.log_line_current = log_size;
            }
            g_ui->console.log_line_current = std::clamp<i64>(
                g_ui->console.log_line_current, 0, log_size );

            // Fetch scroll-view range entries from the log
            // NOTE: Simple branchless invariant, both follow mode on and off is the same.
            i64 i_limit = g_ui->console.log_line_current;
            // TODO: This is hardcoded to an arbitrary nubmer but it really needs to
            // be calculated from text height measured metrics
            i64 console_line_limit = 25;
            i64 i_first = (i_limit - console_line_limit);
            i_limit = std::clamp<i64>( i_limit, 0, g_logger->entries.size() );
            i_first = std::clamp<i64>( i_first, 0, i_limit );
            bool valid_log_range = (i_limit - i_first > 0) && (i_limit > 0);
            if (valid_log_range)
            {   g_ui->console.output = g_logger->entries[i_first].message; }
            for (i64 i = i_first + 1; i < i_limit; ++i)
            {
                g_ui->console.output += "\n";
                g_ui->console.output += g_logger->entries[i].message;
            }
            console_output->text.text = g_ui->console.output;
        }
        // NOTE We're done with input handling, regenerate processed widgets to list to try
        // to achieve 0 frame input latency
        g_ui->frame.widgets_processed.reset();
        g_ui->frame.widget_cursor_collisions.reset();
        entity_tick_all( &g_ui->widgets, ui_widget_tick );
        entity_tick_all( &g_ui->drawables, ui_drawable_tick );
        ui_tick_end();
    }

    PROC ui_destroy() -> void
    {
        PROFILE_SCOPE_FUNCTION();
        TYON_LOG( "UI Destroyed" );
    }

    PROC ui_tick_start() -> void
    {
        PROFILE_SCOPE_FUNCTION();
        auto& frame = g_ui->frame;
        auto& frame_prev = g_ui->frame_prev;

        // Copy state to old frame
        frame_prev = frame;
        // Clear clear current frame
        frame = {};
        // Restore persistent state
        frame.state = frame_prev.state;

        frame.state.cursor_target_original_transform = frame_prev.state.cursor_target_original_transform;

        // Restore absolute position input state since we want persistence for
        // absolute input across frames and it's not updated meaningfully every
        // frame
        frame.input.cursor = frame_prev.input.cursor;
        frame.input.cursor_monitor = frame_prev.input.cursor_monitor;
        frame.input.cursor_world_3d = frame_prev.input.cursor_world_3d;

        // SECTION: Re-setup frame
        push_allocator _al1( g_thread->scratch );
        frame.widgets_processed.change_allocation( 1000 );
        frame.widget_cursor_collisions.change_allocation( 20 );
    }

    PROC ui_tick_end() -> void
    {
        PROFILE_SCOPE_FUNCTION();
    }

    PROC ui_drawable_init( ui_drawable* arg, fstring name ) -> fresult
    {
        if (arg->widget.valid() == false)
        {   TYON_ERROR( "Drawable has no associated widget, did you forget to set it?" );
            return false;
        }
        if (arg->type == e_ui_drawable::none)
        {   TYON_ERRORF( "Drawable '{}' given no type {}", arg->name, arg->id );
            return false;
        }
        mesh_init( &arg->geometry );
        // NOTE: Well, this render image needs a uid but it isn't attached to
        // any enttiy list I'm not sure if this is the right way to be doing
        // this interface but images have no associated resource so it's not
        // important right now?
        arg->image_.id = uuid_generate();
        entity_register_name( arg->id, name );
        entity_register_name( arg->image_.id, name );

        return true;
    }

    PROC ui_drawable_destroy( ui_drawable* arg ) -> void
    {
    }

    PROC ui_drawable_tick( ui_drawable* arg ) -> void
    {
        // SECTION: Regenerate appropriate variables
        ui_widget* widget = entity_search_id( &g_ui->widgets, arg->widget ).match;
        if (widget == nullptr)
        {   TYON_ERROR( "Failed to find base widget associated with drawable widget" );
            return;
        }
        pointer widget_processed =
            entity_search_id_array( &g_ui->frame.widgets_processed, arg->widget ).match;

        // If we inherit inactive then this drawable is inactive too so we skip the tick entirely.
        bool inactive_widget = (widget_processed == nullptr);
        if (inactive_widget) { return; }

        // NOTE: Should never fail

        switch (arg->type)
        {
            case e_ui_drawable::mesh:
            {
                widget->bounding_box = geometry_bounding_box_2d( arg->geometry.vertexes );
                arg->geometry.base_color = arg->color;
                arg->geometry.transform_ = (matrix_translation( {widget_processed->depth, 0.0, 0.0 })
                                            * widget_processed->world_transform);
                arg->geometry.depth = widget_processed->depth;

                // Queue the drawable for drawing
                g_render->draw_queue_mesh.push_tail( &arg->geometry );
                break;
            }
            case e_ui_drawable::text:
            {
                // Update bounding box if relevant
                // NOTE: Broken API currently
                // arg->text.bounding_box = widget->bounding_box.size;

                sdl_render_text( arg );
                // NOTE: We're kind of just borrowing usage of the image here, dual purpose
                arg->image_.depth = widget_processed->depth;
                arg->image_.transform = (
                    matrix_projection_orthographic( g_render->ui_camera ) *
                    matrix_view( g_render->ui_camera.transform ) *
                    widget_processed->world_transform
                    * matrix_scale( v2_fru_v3( arg->text.bounding_box ) )
                );

                g_render->draw_queue_image.push_tail( &arg->image_ );
                break;
            }
            case e_ui_drawable::image:
            {
                arg->image_.depth = widget_processed->depth;
                break;
            }
            default:
                TYON_BREAK();
                break;
        }
    }

    PROC ui_widget_tick( ui_widget* arg ) -> void
    {
        if (arg->inactive)
        {   return; }

        // SECTION: Pre-Flight Regenerate appropriate variables

        // SECTION: New state processing

        // TODO: Add origin anchor support
        ui_widget_processed processed;
        processed.id = arg->id;

        i64 i_limit = g_ui->config.widget_hierarchy_max;
        pointer<ui_widget> x_widget = arg;
        pointer<ui_widget> x_parent = nullptr;
        // Top down and bottom up matrix transform construction should give the sam result
        auto x_transform = matrix_transform( arg->transform );
        i64 x_depth = arg->depth;
        for (i64 i=0; i<i_limit; ++i)
        {
            if (! x_widget) { break; }
            if (! x_widget->inherit_transform) { break; }

            x_parent = entity_search_id( &g_ui->widgets, x_widget->parent ).match;
            if (x_parent == nullptr) { break; }
            // One of the parents is inactive, kill the whole tree by preventing
            // it from reaching the widgets_processed list
            bool disable_entire_tree = x_parent->inactive;
            if (disable_entire_tree) { return; }

            // Combine transform and depth
            x_transform = ui_anchor_transform_2d(
                x_widget->anchor, x_parent->bounding_box, x_parent->transform, x_transform );
            x_depth += x_parent->depth;
            x_widget = x_parent;
        }
        // bool no_parents = (arg->parent.valid() == false);
        // processed.world_transform = (no_parents ? matrix_transform( arg->transform ) : x_transform);
        processed.world_transform = x_transform;
        processed.depth = x_depth;

        box_2d box = ui_box_transform( arg->bounding_box, processed.world_transform );
        bool collision = ui_point_box_collision( g_ui->frame.input.cursor, box.position, box.size );
        processed.world_bounding_box = box;
        // TYON_LOGF(
        //     "Mouse collision test with widget {} {} AABB pos: {}  size: {}",
        //     arg->name, arg->id, box.position, box.size
        // );
        if (arg->collisions_enabled && collision)
        {
            // TYON_LOGF( "Mouse collision with widget {} {}", arg->name, arg->id );
            processed.cursor_collision = true;
            g_ui->frame.widget_cursor_collisions.push_tail( processed );
        }
        g_ui->frame.widgets_processed.push_tail( processed );
    }

    PROC window_destroy( window* arg ) -> void
    {
        auto sdl = sdl_create_platform_subsystem();
        sdl.window_close( arg );
        *arg = {};
    }

    PROC ui_point_box_collision( v2_f32 point, v2_f32 box_pos, v2_f32 box_size ) -> bool
    {
        // Clip means "inside of x extent"
        // ie "point is inside left extent"
        v2_f32 halfsize = box_size / 2.0f;
        bool left_clip  = (point.x >= box_pos.x - halfsize.x);
        bool right_clip = (point.x <= box_pos.x + halfsize.x);
        bool up_clip    = (point.y <= box_pos.y + halfsize.y);
        bool down_clip  = (point.y >= box_pos.y - halfsize.y);
        return (left_clip && right_clip && up_clip && down_clip);
    }

    PROC ui_widget_construct_tree() -> widget_tree
    {
        widget_tree tree;
        auto& widget_list = g_ui->widgets.entities;
        i_allocator* allocator = g_thread->scratch;

        // +1 for the root node
        tree.size = widget_list.size() + 1;
        tree.data = allocator->allocate<widget_tree::node>( widget_list.size() );

        widget_tree::node root;
        root.value = nullptr;
        root.children.change_allocation( allocator, 2 ); // 2 is an arbtrary number
        tree.data[ tree.size - 1 ] = root;

        widget_tree::node* x_node = nullptr;
        ui_widget* x_widget = nullptr;
        // SECTION: Start populating the tree
        for (int i=0; i < widget_list.size(); ++i)
        {
            // TODO: Finish me
        }

        return tree;
    }

    PROC ui_compute_screen_transform() -> transform_3d
    {
        return {};
    }

    PROC ui_action_command_trigger_callback( command* context, uid action_id ) -> void
    {
        auto action_s = entity_search_id_array( &g_ui->actions_bound, action_id );
        if (action_s.match_found)
        {
            ui_temp_action* x_action = action_s.match;
            // Toggle state if it's a toggle state
            if (x_action->toggle_state)
            {   x_action->triggered = !x_action->triggered;
            }
            else
            {   x_action->triggered = true; }
            TYON_LOGF( "Command triggered action {}", x_action->name );

        }
    }

    PROC ui_action_create( ui_temp_action* arg ) -> uid
    {
        // Synchronize first
        std::unique_lock _lock { g_ui->actions_lock, std::defer_lock };
        if (_lock.try_lock_for( 1ms ) == false) { TYON_ERROR( "Mutex timeout" ); return false; }

        arg->id = uuid_generate();
        g_ui->actions_bound.push_tail( *arg );

        // Make action invokable from command console
        command command_1 = {
            .type = e_command::execute,
            .name = arg->name,
            .description = "Not provided.",
            .aliases = {},
        };
        command_1.on_trigger = [id = arg->id](command* arg) {
            ui_action_command_trigger_callback( arg, id ); };
        command_add( &command_1 );

        return arg->id;
    }

    PROC ui_action_triggered( uid action ) -> fresult
    {
        // Synchronize first. We use polling mostly we don't care to wait if updates aren't ready.
        std::unique_lock _lock { g_ui->actions_lock, std::try_to_lock };
        if ( ! _lock) { return false; }

        bool result_triggered = false;
        g_ui->actions_bound.map_procedure( [action, &result_triggered](ui_temp_action& arg){
            if (action == arg.id && arg.triggered)
            {   result_triggered = true;
                // NOTE: Don't log toggle stage actions, on transitions, its juts noisy
                if (arg.toggle_state == false)
                {   arg.triggered = false;
                    fstring keycode_string = sdl_scancode_string( arg.keyscan );
                    TYON_LOGF( "Action triggered, keycode '{}', name {}", keycode_string, arg.name );
                }

            }
        });
        return result_triggered;
    }

    PROC ui_action_update_state( ui_action_update_args args ) -> fresult
    {
        fresult result = false;
        pointer<ui_temp_action> action = (
            args.target.valid() ?
            entity_search_id_array( &g_ui->actions_bound, args.target ).match :
            entity_search_name_array( &g_ui->actions_bound, args.target_name ).match);
        if (! action) { return false; }
        if (! args.trigger_state.error)
        {   action->triggered = args.trigger_state.value; result = true; }
        return result;
    }

    PROC ui_console_init( ui_console* arg ) -> fresult
    {
        ui_widget* console_widget = entity_allocate( &g_ui->widgets, "ui_widget.ui_console.base" );
        pointer input_widget = entity_allocate( &g_ui->widgets, "ui_widget.ui_console.input" );
        pointer input = entity_allocate( &g_ui->drawables, "ui_drawable.ui_console.input" );
        pointer output_widget = entity_allocate( &g_ui->widgets, "ui_widget.ui_console.output" );
        pointer output_drawable = entity_allocate( &g_ui->drawables, "ui_drawable.ui_console.output" );
        arg->input_drawable = input->id;
        arg->root_widget = console_widget->id;
        arg->output_widget = output_widget->id;
        arg->output_drawable = output_drawable->id;

        console_widget->name = "console_root";
        // Start console invisible/inactive
        console_widget->inactive = true;
        // Consoles should generally be above everything
        console_widget->depth = -10000;
        console_widget->bounding_box.size = { 960.0, 720.0 };
        // Bind drawable to widget
        input_widget->parent = console_widget->id;
        input_widget->depth = -100;
        input_widget->anchor = e_ui_anchor::bottom_center;
        input_widget->transform.translation.z = 30;
        input->widget = input_widget->id;
        f32 margin = 15;

        input->text.text = "";
        input->type = e_ui_drawable::text;
        input->name = input->image_.name = "console_input";
        // Beeeeeeg box
        // NOTE: wait why is the surface size determined by bounding box, isn't this dumb?
        input->text.bounding_box = { 960.0 - margin, 30.0 };
        input->image_.draw_box.position = { 0.0, 0.0 };

        output_widget->parent = arg->root_widget;
        output_widget->transform.translation.z = 30;
        output_widget->depth = -10;
        output_widget->bounding_box.size = { 960.0 - margin, 720.0 };
        output_widget->transform.translation.z = -output_widget->bounding_box.size.y / 2;
        output_widget->anchor = e_ui_anchor::top_center;
        output_drawable->widget = output_widget->id;
        output_drawable->type = e_ui_drawable::text;
        output_drawable->text.wrapped = true;
        output_drawable->text.text = g_logger->entries.tail().message;
        output_drawable->text.bounding_box = { 960.0 - margin, 720.0 };

        auto square = ui_drawable_create_lines(
            "ui_console_frame", arg->root_widget, { 0, 0 }, -20, 5.0,
            {{ 0.0, -480, -360 }, { 0.0, 480, -360 },
             { 0.0, 480, 360 }, { 0.0, -480, 360 },
             { 0.0, -480, -360 }}
        );
        square.drawable->color = rgba_color::tan;

        auto background = ui_drawable_create_box(
            "console_background", arg->root_widget, {960.0f, 720.0f }, 0, 10 );
        background.drawable->widget = arg->root_widget;
        background.drawable->color = g_ui->config.console_background_color;
        arg->background_drawable = background.drawable->id;
        ui_drawable_init( input, "ui_drawable_init.ui_console.input" );
        ui_drawable_init( background.drawable, "ui_drawable.ui_console.input" );
        ui_drawable_init( output_drawable, "ui_drawable.ui_console.input" );
        // ui_wdiget_init( console_widget );


        return false;
    }

    PROC ui_console_open( ui_console* context, bool open_else_close ) -> void
    {
        auto console_result = entity_search_id( &g_ui->widgets, g_ui->console.root_widget );
        tyon::g_ui->console.active = open_else_close;
        g_ui->text_input_on = open_else_close;
        if (console_result.match_found)
        {   console_result.match->inactive = (! open_else_close);  }
        TYON_LOGF( "console_input_on: {}", g_ui->console.active );
    }

    PROC ui_drawable_create_box(
        fstring name, uid parent, v2_f32 size, v2_f32 position, i32 depth ) -> ui_drawable_result
    {
        ui_drawable_result result;

        ui_drawable* box_drawable = entity_allocate<ui_drawable>( &g_ui->drawables );
        ui_widget* box_widget = entity_allocate<ui_widget>( &g_ui->widgets );

        box_drawable->name = name;
        box_widget->name = name;
        box_widget->parent = parent;
        box_drawable->geometry = {
            .name = name,
            .vertexes = geometry_rectangle( {size.x, size.y} )
        };
        box_drawable->type = e_ui_drawable::mesh;
        box_drawable->widget = box_widget->id;
        box_widget->transform.translation.y = position.x;
        box_widget->transform.translation.z = position.y;
        box_widget->depth = 0;

        result = { box_widget, box_drawable };
        entity_register_name( result.drawable->id, name );
        entity_register_name( result.widget->id, name );
        ui_drawable_init( result.drawable );
        return result;
    }

    PROC ui_drawable_create_cube(
        fstring name, uid parent, f32 width, v2_f32 position, i32 depth ) -> ui_drawable_result
    {
        ui_drawable_result result;

        ui_drawable* box_drawable = entity_allocate<ui_drawable>( &g_ui->drawables );
        ui_widget* box_widget = entity_allocate<ui_widget>( &g_ui->widgets );

        box_drawable->name = name;
        box_widget->name = name;
        box_widget->parent = parent;
        box_drawable->geometry = {
            .name = name,
            .vertexes = geometry_cube( width )
        };
        box_drawable->type = e_ui_drawable::mesh;
        box_drawable->widget = box_widget->id;
        box_widget->transform.translation.y = position.x;
        box_widget->transform.translation.z = position.y;
        box_widget->depth = 1000;

        result = { box_widget, box_drawable };
        entity_register_name( result.drawable->id, name );
        entity_register_name( result.widget->id, name );
        ui_drawable_init( result.drawable );
        return result;
    }

    PROC ui_drawable_create_lines(
        fstring name,
        uid parent,
        v2_f32 position,
        i32 depth,
        f32 thickness,
        const array<v3_f32>& points
    ) -> ui_drawable_result
    {
        ui_drawable_result result;

        ui_drawable* drawable = entity_allocate<ui_drawable>( &g_ui->drawables );
        ui_widget* widget = entity_allocate<ui_widget>( &g_ui->widgets );

        drawable->name = name;
        widget->name = name;
        widget->parent = parent;
        drawable->geometry = {
            .name = name,
            .vertexes = mesh_lines_zy( points, thickness ).vertex_list
        };
        drawable->type = e_ui_drawable::mesh;
        drawable->widget = widget->id;
        widget->transform.translation.y = position.x;
        widget->transform.translation.z = position.y;
        widget->depth = 1000;

        result = { widget, drawable };
        entity_register_name( result.drawable->id, name );
        entity_register_name( result.widget->id, name );
        ui_drawable_init( result.drawable );
        return result;
    }

    PROC ui_init_prototyping() -> void
    {
        auto cursor = ui_drawable_create_box( "test_ui_cursor", {}, 5.0f, 0, 0 );
        auto cursor_2 = ui_drawable_create_box( "test_ui_cursor_white", cursor.widget->id, 8.0f, 0, 0 );
        cursor.widget->collisions_enabled = false;
        cursor.widget->depth = -500000;
        cursor.drawable->color = rgba_color::black;
        cursor_2.drawable->color = rgba_color::white;
        cursor_2.widget->parent = cursor.widget->id;;
        cursor_2.widget->collisions_enabled = false;
        cursor_2.widget->depth = 10;

        auto test_box = ui_drawable_create_box(
            "test_square_box", uid(), {400.0f, 400.0f}, 0, 10 );
        test_box.widget->inactive = true;

        auto cube = ui_drawable_create_cube(
            "test_ui_cube", {}, 200.f, 0, 200 );
        cube.widget->transform.rotation.z = 1./8. * tau_;
        cube.widget->transform.rotation.x = 1./8. * tau_;
        cube.widget->inactive = true;

        auto lines = ui_drawable_create_lines(
            "test_ui_lines",
            {},
            {},
            0,
            20.0,
            {{ 0.0, -500, 0.0}, { 0.0, 0.0, 500},
             { 0.0, 500, 0.0}, { 0.0, 0, -500},
             { 0.0, -100, -400.0}, { 0.0, -200, -300.0}, { 0.0, -300, -200.0}, { 0.0, -400, -450.0},
             { 0.0, -500, 0.0 }}
        );
        lines.widget->inactive = true;

        // SECTION: Create some text test
        fstring quick_brown_fox = "The quick brown fox jumped over the lazy dog.";
        fstring quick_brown_fox_lower = "the quick brown fox jumped over the lazy dog";
        fstring quick_brown_fox_upper = "THE QUICK BROWN FOX JUMPED OVER THE LAZY DOG";
        ui_drawable* test_text = entity_allocate<ui_drawable>( &g_ui->drawables);
        auto text_widget = entity_allocate<ui_widget>( &g_ui->widgets );
        test_text->text.text = quick_brown_fox;
        test_text->widget = text_widget->id;
        test_text->type = e_ui_drawable::text;
        test_text->image_.name = "quick_brown_fox";
        test_text->text.bounding_box = { 1920.0, 50.0 };
        test_text->image_.draw_box.position = { 500.0, 0.0 };
        text_widget->inactive = true;

        ui_drawable_init( test_text );
        sdl_render_text( test_text );
        test_text->image_.id = uuid_generate();
        asset_image_save_bmp( &test_text->image_.image );

        // Create a test widget
        ui_drawable* test_status_bar = entity_allocate<ui_drawable>( &g_ui->drawables );
        ui_widget* test_status_widget = entity_allocate<ui_widget>( &g_ui->widgets );
        test_status_bar->geometry = {
            .name = "test_status_bar",
            .vertexes = geometry_rectangle( {1920.0, 24.0} )
        };
        test_status_bar->name = "test_status_bar";
        test_status_widget->inactive = false;
        test_status_bar->type = e_ui_drawable::mesh;
        test_status_bar->widget = test_status_widget->id;
        test_status_widget->transform.translation.z = 528 - 12;
        g_ui->tmp_bar = test_status_widget->id;

        ui_drawable_init( test_status_bar );
        // entity_init( test_status_widget );

        g_ui->test_image.image.data = memory_allocate<rgba>( 400 * 400 );
        g_ui->test_image.image.size = { 400, 400 };
        g_ui->test_image.id = uuid_generate();
        // TODO: Doesn't preserve aspect ratio
        g_ui->test_image.draw_region.size = v2_f32{ 200, 200 };
        memset( g_ui->test_image.image.data, 0xFF, g_ui->test_image.image.size_bytes() );
        g_ui->test_image.write_timestamp = time_now_ns();


        command command_2 = {
            .type = e_command::property,
            .name = "debug_test_text",
            .description = "",
            .aliases = { "help" },
            .on_trigger = [test_text](command* arg) {
                test_text->text.text = arg->property.value.get_string().value;
                TYON_LOG( "Set test test" );
            },
            .property { .value_type = e_primitive::string_ },
        };
        g_command->c_log_debug_break = command_add( &command_2 );

        // ui_drawable_init( test_text );
        // ui_widget_init( text_widget );

        auto square = ui_drawable_create_lines(
            "ui_test_square", {}, { -620, -370 }, 0, 20.0,
            {{ 0.0, -120, -120 }, { 0.0, 120, -120 },
             { 0.0, 120, 120 }, { 0.0, -120, 120 },
             { 0.0, -120, -120 }}
        );
        square.drawable->color = rgba_color::tomato;
        square.widget->inactive = true;

        auto hexagon = ui_drawable_create_lines(
            "ui_test_hexagon", {}, { 0, -370 }, 1, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, 60, 103.92 },
             { 0.0, -60, 103.92 }, { 0.0, -120, 0 },
             { 0.0, -60, -103.92 }, { 0.0, 60, -103.92 },
             { 0.0, 120, 0 }}
        );
        hexagon.drawable->color = rgba_color::lawngreen;
        hexagon.widget->inactive = true;

        auto ring = ui_drawable_create_lines(
            "ui_test_ring", {}, { 620, -370 }, 2, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, 110.87, 45.92 },
             { 0.0, 84.85, 84.85 }, { 0.0, 45.92, 110.87 },
             { 0.0, 0, 120 }, { 0.0, -45.92, 110.87 },
             { 0.0, -84.85, 84.85 }, { 0.0, -110.87, 45.92 },
             { 0.0, -120, 0 }, { 0.0, -110.87, -45.92 },
             { 0.0, -84.85, -84.85 }, { 0.0, -45.92, -110.87 },
             { 0.0, 0, -120 }, { 0.0, 45.92, -110.87 },
             { 0.0, 84.85, -84.85 }, { 0.0, 110.87, -45.92 },
             { 0.0, 120, 0 }}
        );
        ring.drawable->color = rgba_color::dodgerblue;
        ring.widget->inactive = true;

        auto triangle = ui_drawable_create_lines(
            "ui_test_triangle", {}, { -620, 0 }, 3, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, -60, 103.92 },
             { 0.0, -60, -103.92 }, { 0.0, 120, 0 }}
        );
        triangle.drawable->color = rgba_color::ivory;
        triangle.widget->inactive = true;

        auto diamond = ui_drawable_create_lines(
            "ui_test_diamond", {}, { 0, 0 }, 4, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, 0, 120 },
             { 0.0, -120, 0 }, { 0.0, 0, -120 },
             { 0.0, 120, 0 }}
        );
        diamond.drawable->color = rgba_color::hotpink;
        diamond.widget->inactive = true;

        auto octagon = ui_drawable_create_lines(
            "ui_test_octagon", {}, { 620, 0 }, 5, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, 84.85, 84.85 },
             { 0.0, 0, 120 }, { 0.0, -84.85, 84.85 },
             { 0.0, -120, 0 }, { 0.0, -84.85, -84.85 },
             { 0.0, 0, -120 }, { 0.0, 84.85, -84.85 },
             { 0.0, 120, 0 }}
        );
        octagon.drawable->color = rgba_color::turquoise;
        octagon.widget->inactive = true;

        auto star = ui_drawable_create_lines(
            "ui_test_star", {}, { -620, 370 }, 6, 20.0,
            {{ 0.0, 120, 0 }, { 0.0, 37.23, 27.04 },
             { 0.0, 37.08, 114.13 }, { 0.0, -14.20, 43.72 },
             { 0.0, -97.08, 70.53 }, { 0.0, -46, 0 },
             { 0.0, -97.08, -70.53 }, { 0.0, -14.20, -43.72 },
             { 0.0, 37.08, -114.13 }, { 0.0, 37.23, -27.04 },
             { 0.0, 120, 0 }}
        );
        star.drawable->color = rgba_color::gold;
        star.widget->inactive = true;
        
        auto cross = ui_drawable_create_lines(
            "ui_test_cross", star.widget->id, { 0, 370 }, 7, 20.0,
            {{ 0.0, -40, 120 }, { 0.0, 40, 120 },
             { 0.0, 40, 40 }, { 0.0, 120, 40 },
             { 0.0, 120, -40 }, { 0.0, 40, -40 },
             { 0.0, 40, -120 }, { 0.0, -40, -120 },
             { 0.0, -40, -40 }, { 0.0, -120, -40 },
             { 0.0, -120, 40 }, { 0.0, -40, 40 },
             { 0.0, -40, 120 }}
        );
        cross.drawable->color = rgba_color::magenta;
        cross.widget->inactive = true;
        
        auto chevron = ui_drawable_create_lines(
            "ui_test_chevron", star.widget->id, { 620, 370 }, 8, 20.0,
            {{ 0.0, 110, 0 }, { 0.0, -110, 110 },
             { 0.0, -110, -110 }}
        );
        chevron.drawable->color = rgba_color::orange;

        ui_button_create( {
                "test_exit_button", uid{}, [](uid args)
                {
                    ui_action_update_state( { .target_name = "exit", .trigger_state = {true, false} } );
                }
                } );

        ui_property_create( { "test_number_property", uid{}, uid{}} );
        ui_property_create( { "test_string_property", uid{}, uid{}} );
    }

    PROC ui_tick_prototyping() -> void
    {
        // Test code

    }

    PROC ui_anchor_transform_2d(
        e_ui_anchor anchor, box_2d parent_bounds, transform_3d target, matrix4_f32 parent )
        -> matrix4_f32
    {
        matrix4_f32 result = matrix4_f32_identity();
        // Shifted target transform
        transform_3d shifted = target;
        v2_f32 half_bounds = (parent_bounds.size / 2);
        switch (anchor)
        {
            case e_ui_anchor::center: /* Unmodified */ break;
            case e_ui_anchor::top_left:
                shifted.translation += { 0.0, -half_bounds.x, half_bounds.y }; break;
            case e_ui_anchor::top_center:
                shifted.translation += { 0.0, 0.0, half_bounds.y }; break;
            case e_ui_anchor::top_right:
                shifted.translation += { 0.0, half_bounds.x, half_bounds.y }; break;
            case e_ui_anchor::center_left:
                shifted.translation += { 0.0, -half_bounds.x, 0.0 }; break;
            case e_ui_anchor::center_right:
                shifted.translation += { 0.0, half_bounds.x, 0.0 }; break;
            case e_ui_anchor::bottom_left:
                shifted.translation += { 0.0, -half_bounds.x, -half_bounds.y }; break;
            case e_ui_anchor::bottom_center:
                shifted.translation += { 0.0, 0.0, -half_bounds.y }; break;
            case e_ui_anchor::bottom_right:
                shifted.translation += { 0.0, half_bounds.x, -half_bounds.y }; break;
            default: TYON_ERROR( "Gave invalid anchor value to transform_2d" );
        }
        result = matrix_transform( shifted ) * parent;
        return result;
    }

    PROC ui_box_transform( box_2d box, matrix4_f32 transform ) -> box_2d
    {
        box_2d result;
        auto half = box.size/2;
        auto pos = box.position;
        push_allocator _al1 = {g_thread->scratch};
        array <v3_f32> aabb {
            (transform * v4_f32 { 0.0, -half.x + pos.x, half.y + pos.y, 1.0 }).xyz(),
            (transform * v4_f32 { 0.0, half.x + pos.x, half.y + pos.y, 1.0 }).xyz(),
            (transform * v4_f32 { 0.0, -half.x + pos.x, -half.y + pos.y, 1.0 }).xyz(),
            (transform * v4_f32 { 0.0, half.x + pos.x, -half.y + pos.y, 1.0 }).xyz(),
        };
        result = geometry_bounding_box_2d( aabb );
        return result;
    }

    PROC ui_interactable_create( ui_interactable_args args )
        -> pointer<ui_interactable>
    {
        auto result = entity_allocate<ui_interactable>( &g_ui->interactables );
        entity_register_name( result->id, args.name );
        result->widget = args.target_widget;
        result->tick = args.tick_function;
        return result;
    }

    PROC ui_button_interact_event( uid button_, ui_interact_info interact_info ) -> void
    {
        pointer<ui_button> button = entity_search_id( &g_ui->buttons, button_ ).match;
        if (! button) { return; }

        pointer drawable = entity_search_id( &g_ui->drawables, button->drawable.untyped() ).match;
        if (interact_info.focused && interact_info.select_start)
        {
            drawable->color = g_ui->config.color_select;
            // TODO: Testing only
            ui_action_update_state( { .target_name = "exit", .trigger_state = {true, false} } );
        }
        else
        {
            if (interact_info.focused)
            {
                drawable->color = g_ui->config.color_focus;
            }
            else
            {
                drawable->color = g_ui->config.color_base;
            }
        }

    }

    PROC ui_button_create( ui_button_args args ) -> void
    {
        /**  NOTE:: This is a simple example of what it take sto create a UI
         *  element, it looks like a lot but all of it is really simple and its
         *  really hard to minimize this without introducing mechanical problems
         *  with lifetimes and user-searchable and debuggable entities */
        pointer<ui_button> result = entity_allocate( &g_ui->buttons );
        pointer<ui_widget> widget = entity_allocate( &g_ui->widgets );
        pointer drawable = entity_allocate( &g_ui->drawables );
        pointer action = entity_allocate( &g_ui->actions );
        pointer interact = entity_allocate( &g_ui->interactables );
        entity_register_name( result->id, args.name );
        entity_register_name( widget->id, "ui_widget.button.root."+ args.name );
        entity_register_name( drawable->id, "ui_drawable.button." + args.name );
        entity_register_name( interact->id, "ui_interactable.button." + args.name );
        // Make this the exact name so it gets registered verbatim what te user asked
        // The rest are auxillary entities that should get semi-unique names
        entity_register_name( action->id, args.name );

        // Bind uid to context of generic_procedure
        action->trigger_function = args.trigger_function;
        result->root_widget = widget->id;
        result->drawable = drawable->id;
        interact->tick = ui_button_interact_event;
        interact->tick_context = result->id;
        interact->widget = result->root_widget.untyped();

        drawable->geometry = {
            .name = args.name,
            .vertexes = geometry_rectangle( {50., 50.0} )
        };
        drawable->type = e_ui_drawable::mesh;
        drawable->widget = widget->id;
        // box_widget->transform.translation.y = position.x;
        // box_widget->transform.translation.z = position.y;
        // box_widget->depth = 1000;
    }

    PROC ui_property_interact_event( uid property_id, ui_interact_info interact_info ) -> void
    {
        pointer property = entity_search_id( &g_ui->properties, property_id ).match;
        if (! property) { return; }

        ui_drawable _stub;
        pointer drawable = entity_search_id(
            &g_ui->drawables, property->drawable_background.untyped() ).match;

        if (interact_info.visual_only_update == false)
        {
            if (interact_info.focused && interact_info.select_start)
            {
                g_ui->text_input_on = true;
                // We need to copy the current intput into the selection to avoid
                // clearing the pre-existing text
                g_ui->frame.state.select.selected_interact = interact_info.interact;
            }
        }

        // SECTION: Visual state only
        pointer drawable_value = entity_search_id(
            &g_ui->drawables, property->drawable_value.untyped() ).match;
        // NOTE: We mostly only do writes to the drawable at this stage. Just eat it and continue.
        // NOTE: If this assumption changes this NEEDS to be fixed to something proper
        entity_uid interact_id { interact_info.interact };
        if (drawable == nullptr)
        {   TYON_ERRORF( "No drawable found associated with ui_interact {}",
                         interact_id.untyped(), entity_lookup_name(interact_id.untyped()) );
            drawable = &_stub;
        }
        if (interact_info.focused && interact_info.select_start)
        {   drawable->color = g_ui->config.color_select;
            g_ui->frame.state.select.text_input = drawable_value->text.text;
        }
        else
        {   if (interact_info.select_on)
            {   // NOTE: If text input is off the selection input is no longer relevant
                // We are actively selected so we can update the input text
                drawable_value->text.text = g_ui->frame.state.select.text_input;
                drawable->color = g_ui->config.color_select_text_highlight;
            }
            else if (interact_info.focused)
            {   drawable->color = g_ui->config.color_focus;
            }
            else
            {   drawable->color = g_ui->config.color_base;
            }
        }

    }

    PROC ui_property_create( ui_property_args args ) -> void
    {
        pointer result = entity_allocate( &g_ui->properties );
        pointer widget = entity_allocate( &g_ui->widgets );
        pointer widget_value = entity_allocate( &g_ui->widgets );
        pointer widget_label = entity_allocate( &g_ui->widgets );
        pointer drawable_background = entity_allocate( &g_ui->drawables );
        pointer drawable_value = entity_allocate( &g_ui->drawables );
        pointer drawable_label = entity_allocate( &g_ui->drawables );
        pointer interact = entity_allocate( &g_ui->interactables );

        entity_register_name( result->id, args.name );
        entity_register_name( widget->id,   "ui_widget.ui_property.root."+ args.name );
        entity_register_name(
            drawable_background->id, "ui_drawable.ui_property.background." + args.name );
        entity_register_name( drawable_label->id, "ui_drawable.ui_property.label." + args.name );
        entity_register_name( drawable_value->id, "ui_drawable.ui_property.value." + args.name );
        entity_register_name( interact->id, "ui_interact.ui_property." + args.name );
        // TODO: Add action entity
        *result = {
            .id = result->id,
            .property = uid{},
            .widget_root = widget->id,
            .drawable_background = drawable_background->id,
            .drawable_value = drawable_value->id,
            .drawable_label = drawable_label->id
        };

        widget->depth = -100;
        drawable_background->widget = widget->id;
        drawable_background->type = e_ui_drawable::mesh;
        drawable_background->geometry = {
            .name = args.name,
            .vertexes = geometry_rectangle( {400., 30.0} )
        };
        widget_value->parent = widget->id;
        widget_value->depth = -200;
        widget_value->transform.translation.y = -200;
        widget_value->bounding_box.size = { 200, 40.0 };
        widget_value->collisions_enabled = false;
        drawable_value->widget = widget_value->id;
        drawable_value->type = e_ui_drawable::text;
        drawable_value->text.text = "0.0";
        drawable_value->text.bounding_box = widget_value->bounding_box.size;

        widget_label->parent = widget->id;
        widget_label->depth = widget_value->depth;
        widget_value->transform.translation.y = 200;
        widget_label->bounding_box.size = { 200, 40.0 };
        widget_label->collisions_enabled = false;
        drawable_label->widget = widget_label->id;
        drawable_label->type = e_ui_drawable::text;
        drawable_label->text.text = "TEST PROPERTY";
        drawable_label->text.bounding_box = widget_label->bounding_box.size;

        ui_drawable_init( drawable_background );
        ui_drawable_init( drawable_value );
        ui_drawable_init( drawable_label );

        interact->widget = widget->id;
        interact->tick = ui_property_interact_event;
        interact->tick_context = result->id;
    }
}
