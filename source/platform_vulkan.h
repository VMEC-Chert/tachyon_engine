
#pragma once

namespace tyon
{

#define VULKAN_LOG( ... ) TYON_BASE_LOG( "Vulkan", __VA_ARGS__ );
#define VULKAN_LOGF( FORMAT_, ... ) TYON_BASE_LOGF( "Vulkan", FORMAT_, __VA_ARGS__ );
#define VULKAN_ERROR( ... ) TYON_BASE_ERROR( "Vulkan Error", __VA_ARGS__ );
#define VULKAN_ERRORF( FORMAT_, ... ) TYON_BASE_ERRORF( "Vulkan Error", FORMAT_, __VA_ARGS__ );

FORWARD struct vulkan_memory;
FORWARD struct vulkan_frame;
FORWARD struct vulkan_draw_command;
FORWARD struct vulkan_image;

enum class e_vulkan_shader_debug : i32
{
    none = 0,
    any = 1,
    vertex_weighted = 2,
    triangle_mosaic = 3
};

enum class e_vulkan_memory_object : i32
{
    none,
    any,
    buffer,
    image
};


/** Uniforms must be 16 byte aligned when std140 (OpenGL and Vulkan < 1.2) */
struct alignas(16) vulkan_ui_mesh_uniform
{
    matrix4_f32 transform = matrix4_f32_identity();
    v2_f32 surface_size;
    // Uniform Base color, if applicable
    v4_f32 uniform_color;
    i32 debug_mode = 0;
};

/** Uniforms must be 16 byte aligned when std140 (OpenGL and Vulkan < 1.2) */
struct alignas(16) vulkan_ui_blit_uniform
{
    matrix4_f32 transform = matrix4_f32_identity();
    /* Image size in arbitrary coordinates. Will use screenspace if transform is normal */
    v2_f32 draw_size;
    v2_f32 size;
    v2_f32 position;
    v2_f32 surface_size;
    // 16 +8+8 +8+8 is 16 byte aligned
    v4_f32 tint;
    i32 depth = 0;
};

struct alignas(16) vulkan_ui_blit_push
{
    i32 uniform_index = 0;
};

struct alignas(16) vulkan_mesh_shader_push
{
    // TODO: Needs to be simplified
    matrix4_f32 local_space = matrix4_f32_identity();
    v4_f32 base_color = v4_f32 { 0.4, 0.4, 0.4, 1.0 };
    e_vulkan_shader_debug debug_mode = e_vulkan_shader_debug::triangle_mosaic;
    i32 uniform_index = 0;
    i32 aspect_ratio;
};

struct vulkan_shader
{
    uid id;
    fstring name = "unnamed";
    fstring entry_point = "main";
    file code;
    bool code_binary = false;
    VkShaderModule platform_module = VK_NULL_HANDLE;
    VkShaderStageFlagBits stage_flag {};
};

struct vulkan_swapchain
{
    uid id;
    fstring name = "unnamed";
    VkSwapchainKHR platform_swapchain;
    /** Vulkan dependant size of presentable surface, often close to window size.
    ultra pedantic about timing and exact size on most platforms. */
    VkExtent2D present_size;
    // Internal size actually being used,vs in the intended size
    VkExtent2D vk_present_size;
    i32 n_images = 0;
    bool initialized = false;
    resource_arena resources;

    array<vulkan_image*> depth_images;
    array<VkImageView> depth_image_views;
    array<VkSemaphore> image_acquire_semaphores {};
    array<VkFence> end_fences {};

    array<VkImage> images;
    /** Views describe how to interpret VkImage's, VkImages are related to
        textures and framebuffers */
    array<VkImageView> image_views;
    array<VkFramebuffer> framebuffers;
};

struct vulkan_pipeline
{
    uid id;
    fstring name = "unnamed";
    array<vulkan_shader> shaders;
    vulkan_swapchain* swapchain = nullptr;
    /** How large the array of dynamic uniforms to allocate */
    i32 uniform_count = 4000;

    VkPipeline platform_pipeline {};
    VkPipelineLayout platform_layout {};
    VkDescriptorSetLayout platform_descriptor_layout {};
    VkRenderPass platform_render_pass {};
    VkSampler base_sampler {};

    /** Dynamic pipeline specific function  */
    generic_procedure<void( vulkan_frame*, vulkan_pipeline*, vulkan_draw_command* )> command_update_data;
};

struct vulkan_heap
{
    /** Arbitrary index provided by vulkan */
    i32 index;
    VkMemoryHeapFlags heap_flags;
};

struct vulkan_memory_entry
{
    /** What type of object we are storing in this memory entry

     No object tpye means a free entry with no associated datae. */
    e_vulkan_memory_object type = e_vulkan_memory_object::none;
    i64 block {};
    /* Where in the list the entry belongs to
       NOTE: This is a performance optimization index */
    i64 index {};
    /** Identifying position in the block this belongs to, or more generally,
     * starting memory offset */
    i64 position {};
    /** Position before alignment */
    i64 reserved_position = 0;
    /** Bytes allocated to an actual object, 0 when free */
    i64 size {};
    /** Size including extra implimentation bytes like alignment and redzones */
    i64 reserved_size {};
    i64 alignment = 1;
};

using vulkan_memory_node = node_link<vulkan_memory_entry>;
using vulkan_memory_free_node = node_link<vulkan_memory_entry*> ;

struct vulkan_memory_block_args
{
    i64 size = 0;
    i32 memory_type_index = -1;
    VkMemoryPropertyFlags memory_flags = 0;
};

struct vulkan_memory_block
{
    i64 index = 0;
    VkDeviceMemory memory;
    i64 size = 0;
    i32 memory_type_index = 0;
    i32 heap_index = 0;
    /** What type  of memory access we  need.

        NOTE: This is actually EXTREMELY important because each "device heap" in
        exposed by Vulkan has different access flags, and that by extension
        limits how much memory you can allocate, and also whether you can map
        the memory directly, or need to use staging buffers. The staging memory
        is generally quite small */
    VkMemoryPropertyFlags memory_flags = 0;
    bool host_mappable = false;

    linked_list< vulkan_memory_entry > entries;
    /** NOTE: Originally I had free-entries as a property of the block but it
     * massively complicated managing the free store so I thought it was best to
     * keep it together as an entity list like sytem */
    // array< i64  > free_entries;
    i64 largest_entry = 0;
};

/** Metadata about a Vulkan object type like it's memory type, alignment, preferred heap, etc*/
struct vulkan_object_memory_info
{
    e_vulkan_memory_object type;
    std::bitset<32> memory_type_bits;
    i64 alignment = 0;
};

struct vulkan_memory_info
{
    bool pcie_bar_memory_limitation = true;
    i64 pcie_bar_heap_size = true;
};

/* Devie memory allocator */
struct vulkan_memory
{
    uid id;
    // Arguments
    // Name of the device memory region
    fstring name = "unnamed";
    i64 size {};
    /** How many bytes to add after each entry as a early corruption check/debugging tool */
    i64 redzone_bytes = 64;
    i64 device_block_size = 256_MiB;
    /** The fast staging heap is often really small ~256 MiB so the block size must be smaller.
     NOTE: Really should be a bit smaller than the staging block size for robustness */
    i64 staging_block_size = 64_MiB;
    /** Host accessible memory, behaves similar to unified memory. We usually have a lot of this. */
    i64 unified_block_size = 256_MiB;

    array< vulkan_object_memory_info > object_infos;
    array< vulkan_memory_block > blocks;
    linked_list< vulkan_memory_entry* > free_entries;
};

struct vulkan_transfer
{
    /** Which memory entry/buffer out of the transfer context list we're bound to */
    i64 buffer_index = -1;
    /** The offset to where in the transfer buffer we are */
    i64 position = 0;
    /** Size in bytes of the amount we want to transfer */
    i64 size = 0;
    /** The position in the buffer to start at using an offset from the start if
     * we are doing a partial transfer, this fine to leave 0 */
    i64 buffer_offset = 0;
    /** What object the transfer will be copied into */
    e_vulkan_memory_object destination = e_vulkan_memory_object::none;
    VkBuffer destination_buffer = VK_NULL_HANDLE;
    uid destination_image_;

};

struct vulkan_transfer_buffer
{
    uid buffer;
    /** How large is the backing buffer (convenience variable) */
    i64 size = 0;
    /** How much of the buffer has been used for pending transfers so far */
    i64 head_size = 0;
    raw_pointer mapped_data;
    bool mapped = false;
};

struct vulkan_transfer_context
{
    time_duration new_buffer_fail_reset_time = 10s;
    /** How much memory to allocate for each buffer as a chunk, should be less than 256 MiB usually */
    i64 staging_buffer_size = 63_MiB;
    i64 redzone_bytes = 64;

    /** Flag specifies the last attempt to create a new buffer failed so we can
     * avoid spamming failures */
    bool new_buffer_fail_flag = 0;
    time_periodic new_buffer_fail_reset_timer {new_buffer_fail_reset_time};
    array< vulkan_transfer > transfer_queue;
    array< vulkan_transfer_buffer > buffers;
};

struct vulkan_allocate_args
{
    i64 size = 0;
    // NOTE: Vulkan uses 64-bit alignment so we'll use that too
    i64 alignment = 0;
    i32 memory_type_index = -1;
    VkMemoryPropertyFlags memory_flags;
    /** Optional arg */
    i32 force_heap_index = -1;
    /** Optional, used for CPU transfers, prefers to be on the fast PCIe BAR memory */
    bool transfer_buffer = false;
};

struct vulkan_buffer
{
    uid id;
    // Arguments
    fstring name;
    i64 size = 0;
    VkBufferUsageFlags type = VK_BUFFER_USAGE_FLAG_BITS_MAX_ENUM;
    VkSharingMode sharing_mode = VK_SHARING_MODE_EXCLUSIVE;

    // State
    VkBuffer buffer {};
    // Associated memory allocated from device
    vulkan_memory_entry memory;
    /** Optional */
    VkMemoryPropertyFlags memory_flags;
    /** Optional, used for CPU transfers, prefers to be on the fast PCIe BAR memory */
    bool transfer_buffer = false;
};

struct vulkan_mesh
{
    uid id;
    matrix4_f32 transform;
    rgba base_color;
    // Number of faces
    i32 faces_n = 0;
    // Number of vertecies
    i32 vertexes_n = 0;
    // Number of vertex indices
    i32 vertex_indexes_n = 0;
    vulkan_buffer vertex_buffer;
    vulkan_buffer vertex_indexes_buffer;
    vulkan_buffer color_buffer;
    /** When the DescriptorSet was last updated.

        NOTE: This is per-frame so we won't store resource handles and instead
        will associate it with a draw command

        NOTE: If this resource update is very far out of date with
        update_timestamp it's indicative of an update bug */
    time_monotonic_ns resource_update_timestamp = 0;
};

struct vulkan_image
{
    uid id;
    uid associated_image;
    VkImage platform_image = VK_NULL_HANDLE;
    vec2_i64 size_;
    v2_f32 size;
    // TODO: These two are temporary
    v2_f32 draw_size;
    v2_f32 position;
    matrix4_f32 transform;
    i32 depth;

    time_monotonic_ns update_timestamp = 0;
    /** When the DescriptorSet was last updated.

        NOTE: This is per-frame so we won't store resource handles and instead
        will associate it with a draw command

        NOTE: If this resource update is very far out of date with
        update_timestamp it's indicative of an update bug */
    time_monotonic_ns resource_update_timestamp = 0;
    vulkan_memory_entry memory;
    i32 uniform_index = 0;
    /** Current tracked layout */
    VkImageLayout platform_layout;
    /** Pixel Channel Layout */
    VkFormat platform_format;
    VkImageView platform_view;
    VkExtent3D extent {};
    i64 last_frame_used = 0;
    bool destroyed = false;
};


struct vulkan_mesh_draw_args
{
    u32 n_vertexes = 0;
    u32 n_instances = 1;
    u32 first_vertex = 0;
    u32 first_instance = 0;
};

enum class e_vulkan_draw : i32
{
    none = 0,
    any = 1,
    mesh = 2,
    image = 3
};

/** This structure insists that no referenced data changes after it's created */
struct vulkan_draw_command
{
    /** What kind of draw command is requested */
    e_vulkan_draw type = e_vulkan_draw::none;
    vulkan_pipeline* pipeline;
    // TODO: I can't for the life of me figure out if I need 1 or multiple desriptor sets per call
    array<VkDescriptorSet> platform_sets;
    i32 resource_index {};
    /** Vulkan DescriptorSet index allocated out of internal vulkan_resources pool */
    i32 set_index {};
    /** Index into the frame's uniform buffers */
    i32 uniform_index {};
    /** Draw ordering depth, pretty important for alpha blending / visualization
     * stability / minimize z fighting. So we'll give it to all draw commands */
    i32 depth = 0;
    matrix4_f32 transform;
    vulkan_mesh* draw_mesh {};
    vulkan_image* draw_image {};
};

/** Manages many descriptor sets related to a pipeline*/
struct vulkan_resources
{
    uid pipeline;
    array<VkDescriptorSet> sets;
    array<VkDescriptorSetLayout> set_layouts;
    pointer<byte> uniforms = nullptr;
    i32 sets_used {};
    i32 set_count {};
};

/** Manages per-frame descriptor sets

 This has to be it's own struct because we may have multiple types of descriptor
 that each need a configurable pool of descriptors to pool out of. */
struct vulkan_frame_resources
{
    array<vulkan_resources> resources;
};

struct vulkan_frame
{
    // The index of the frame drawn since program start
    i64 draw_index = -1;
    /** Current self index of the frame ring we are drawing on, ie 0-2 indexes */
    i32 inflight_index = -1;
    /** Provided by vkAcquireNextImageKHR
        NOTE: apparently this is different to my own internal counter and provided out of order */
    i32 acquired_image_i {};
    frame_general_uniform uniform;
    vulkan_buffer general_uniform_buffer;

    vulkan_buffer blit_uniforms_buffer;
    vulkan_buffer ui_mesh_uniforms_buffer;
    // TODO: Temporary, don't need to be generic right now
    array<vulkan_ui_blit_uniform> blit_uniforms;
    array<vulkan_ui_mesh_uniform> ui_mesh_uniforms;
    i32 ui_mesh_uniforms_used = 0;
    i32 blit_uniforms_used = 0;

    VkCommandBuffer command {};
    /** Synchronized wait to ensure we don't continue working before the relevant image is ready */
    VkFence image_acquire_fence {};
    VkFence end_fence {};
    VkResult end_timeout {};

    /** NOTE: Once an image acquired it cannot be left and must be finished or
     * it will stall the GPU and break the pipeline state without deliberate
     * intervention, therefore we must track when we acquire an image and handle
     * it carefully. */
    bool image_acquired_tag = false;
    // VkSemaphore queue_submit_semaphore {};
    /** Signalled around the end of a frame*/
    VkSemaphore frame_end_semaphore {};
    // NOTE: Need staging buffer for most objects, revisit this later if it's faster
    // raw_pointer general_uniform_data;
    /** All resources */
    vulkan_frame_resources resources;
    array<mesh*> draw_queue_mesh;
    array< render_image*> draw_queue_image;
    array< vulkan_draw_command > draw_queue_command;
};

struct vulkan_render_target
{
    uid id;
    fstring name;
    array<vulkan_frame*> frames;
    /** Max number of inflight frames */
    i32 frames_inflight = 3;
    /** Index of current frame being worked on for this render target */
    i32 frames_inflight_i = 0;
    /** If a vkAcquireNextImageKHR is successful then it must be completed before moving on.
        This tracks if a frame has been acquired.

        WARNING: This will be quite tricky to track state correctly.*/
    pointer<vulkan_swapchain> swapchain;
    /** NOTE: The image acquired is not related to the current frame we're
     * working on and this can cause overlapping semaphore usage if this is not
     * taken into account, because of this it cannot be put in vulkan_frame
     * because that is invalid. Note this is specific to queue submission */
    array<VkSemaphore> queue_submit_semaphores;
};

struct vulkan_surface_capabilities_2_result {
    VkSurfaceCapabilities2KHR surface {};
    bool surface_ok = false;
    VkSurfacePresentScalingCapabilitiesKHR present_scaling {};
    bool present_scaling_ok = false;
    VkSurfacePresentModeCompatibilityKHR present_mode_compatability {};
    VkPresentModeKHR present_mode_data[16];
    bool present_mode_compatability_ok = false;
    /** NOTE: Not supported on X11 and Wayland (Linux), use VK_KHR_display and
        VK_EXT_acquire_drm_display instead */
    // VkSurfaceCapabilitiesFullScreenExclusiveEXT exclusive_fullscreen {};
    // bool exclusive_fullscreen_present;
};

struct vulkan_config
{
    /** Break on validation message */
    bool break_on_validation = false;

    VkClearValue clear_color {{ 0.0f, 0.0f, 0.0f, 0.0f }};

    VkClearValue clear_purple {{ 0.2f, 0.0f, 0.2f, 1.0f }};
    VkClearValue clear_black {{ 0.0f, 0.0f, 0.0f, 0.0f }};
    // NOTE: 1.0 is the correct stand far clip plane for depth buffers
    VkClearValue clear_depth { .depthStencil { 1.0f, 0} };
    time_monotonic_ns image_acquire_timeout = 20'666'666'666;

    i64 memory_redzone_bytes = 64;

    /** Tells Vulkan debug callback when which IDs to enter the debugger on */
    array<config_pair> break_ids;
    /** NOTE: Aparently VK_PRESENT_MODE_IMMEDIATE_KHR and
     * VK_PRESENT_MODE_MAILBOX_KHR may cause issues withe window resizing too
     * fast and recreating the swapchain constantly, which wastes performance
     * and causes timing conditions and race conditions, especially on
     * Windows/X11 window managers where the swapchain subsystem is really
     * ancient and is brittle */
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    i32 frames_inflight_target = 3;
};

using vulkan_result_stats = std::unordered_map<VkResult, i32>;

struct vulkan_stats
{
    vulkan_result_stats queue_submit;
};

struct vulkan_context
{
    // Primary Vulkan instance of to interface with
    VkInstance instance;
    // Primary device to do work on
    VkPhysicalDevice device;
    // Logical device which is reserved logical resoruces from physical device
    VkDevice logical_device;
    // Primary Window surface to draw to
    VkSurfaceKHR surface;
    VkCommandPool command_pool;
    i32 graphics_queue_family = -1;
    i32 present_queue_family = -1;
    VkQueue graphics_queue;
    VkQueue present_queue;

    VkDescriptorPool common_resource_pool;

    /* VkPipelineLayout pipeline_layout; */

    // Primary render pass
    VkRenderPass render_pass;
    // Primary graphics pipeline, associated with render pass
    VkPipeline pipeline;
    vulkan_pipeline mesh_pipeline;
    vulkan_pipeline ui_mesh_pipeline;
    vulkan_pipeline ui_blit_pipeline;

    VkAllocationCallbacks allocator_callback {};
    // A pointer to the callback, may be null to turn it off
    VkAllocationCallbacks* vk_allocator = nullptr;
    i32 frames_inflight_count = 3;
    // TODO:  This should be moved in a render target context
    vulkan_swapchain swapchain;
    /** Primary render target */
    vulkan_render_target* render_target;

    // Section: Entities
    entity_list<vulkan_render_target> render_targets;

    array<mesh*> tmp_meshes;
    array<vulkan_mesh> meshes;
    array<vulkan_image> images;
    // TODO: Need to fill these with actual buffers
    array<vulkan_buffer> buffers;
    array<vulkan_frame> frames_inflight;
    vulkan_memory device_memory;

    i32 mesh_debug_mode_cycle = 0;
    e_vulkan_shader_debug mesh_debug_mode = e_vulkan_shader_debug::none;

    vulkan_transfer_context transfer;

    mesh* draw_mesh;

    // Test Data
    VkDeviceMemory vertex_memory;
    VkBuffer test_triangle_buffer {};
    mesh test_triangle;
    // Different version for window sized viewports
    mesh test_ui_triangle;
    mesh test_ui_square;
    mesh test_ui_circle;
    mesh test_teapot;
    mesh test_whale;
    // OpenGL coordinates
    array<f32> test_triangle_data = {
        0.f, 0.f, 1.f, // TODO: Remove temporary colour
        -0.5f, -0.4330127019f, 0.0f,
        0.f, 1.f, 0.f,
        0.5f, -0.4330127019f, 0.0f,
        1.f, 0.f, 0.f,
        0.0f,  0.4330127019f, 0.0f
    };

    array<f32> test_square_data = {
        0.f, 0.f, 1.f, // TODO: Remove temporary colour
        -0.5f, -0.5, 0.0f,
        0.f, 1.f, 0.f,
        0.5f, -0.5, 0.0f,
        1.f, 0.f, 0.f,
        0.5f, 0.5, 0.0f,

        0.f, 0.f, 1.f, // TODO: Remove temporary colour
        -0.5f, -0.5, 0.0f,
        1.f, 0.f, 0.f,
        0.5f, 0.5, 0.0f,
        0.f, 1.f, 0.f,
        -0.5f, 0.5, 0.0f,
    };


    // Configurables
    VkFormat swapchain_image_format = VK_FORMAT_B8G8R8A8_SRGB;
    VkFormat depth_image_format = VK_FORMAT_D32_SFLOAT;
    /** This should be enough to fit 1 very large object, like 1 million verticies
        1 200 000 × 4 × 3 × 4 = 54.931 MiB

        The rationale being the GPU might be pedantic about where things can be
        stored so memory is chunked this way to account for that. TODO: Needs
        testing how reasonable this is. */
    i64 device_memory_chunk_size = 256_MiB;


    // Platform Independant State
    memory_heap_allocator default_allocator;
    i_allocator* allocator = nullptr;
    /* Top level resource manager for vulkan, needs to be ordered after allocator for
     because Vulkan resoruces are allocated out of the allocator*/
    resource_arena resources;

    bool initialized = false;
    bool restart_vulkan = false;
    bool device_lost = false;
    i64 frames_started = 0;
    /** Count frames completed so we know when it's safe to release resources */
    i64 frames_completed = 0;
    i64 failed_descriptor_updates = 0;
    i64 failed_draw_commands = 0;

    // Transparent mask
    VkPipelineColorBlendAttachmentState ui_blend_attachment {
        .blendEnable = VK_TRUE,
        // TODO: No idea what these factors should be
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD, // Optional
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        // TODO: Previously OP_SUBTRACT, testing
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = (
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT),
    };

    /** Getting VK_SUBOPTIMAL_KHR indicates something is wrong with the surface
        and this seems to be causing issues so we're going to track it a bit more
        carefully */
    bool present_suboptimal_tag = false;

    // SECTION: Configurables
    vulkan_config config;

    vulkan_stats stats;
};

PROC vulkan_fence_wait_reset( VkFence arg, VkResult fence_result ) -> void;

PROC vulkan_allocator_create_callbacks( i_allocator* allocator ) -> VkAllocationCallbacks;

/** Applies a debug label to an object.

 Safe to pass VK_NULL_HANDLE or 0. */
PROC vulkan_label_object( u64 handle, VkObjectType type, fstring name ) -> void;

/** Mesh specific pipeline initialization */
PROC vulkan_pipeline_mesh_init( vulkan_pipeline* arg ) -> fresult;

PROC vulkan_swapchain_init( vulkan_swapchain* arg, VkSwapchainKHR reuse_swapchain )
    -> fresult;

PROC vulkan_buffer_create(
    fstring name,
    i64 size,
    VkBufferUsageFlags type,
    VkSharingMode sharing_mode = VK_SHARING_MODE_EXCLUSIVE
)   -> vulkan_buffer;

/** Helper function to calculate vertex buffer size based on the current function

    NOTE: PLEASE use this function instead of calculating it manually to prevent
    horrible memroy issues. */
PROC vulkan_vertex_buffer_size( i64 vertexes ) -> i64;

PROC vulkan_mesh_init( mesh* arg) -> fresult;

PROC vulkan_image_init( render_image* arg ) -> monad<vulkan_image*>;

/** Frees the handle and device memory associated, will also reset the entity. May lazy delete */
PROC vulkan_image_destroy( vulkan_image* arg ) -> void;

/** Allocates and initializes an depth buffer/image entity */
PROC vulkan_image_depth_allocate() -> monad<vulkan_image*>;

PROC vulkan_frame_init( vulkan_frame* arg ) -> fresult;

/** Initiaize a device memory manager */
PROC vulkan_memory_init( vulkan_memory* arg ) -> fresult;

PROC vulkan_memory_get_block( vulkan_memory context, i64 block_index ) -> vulkan_memory_block&;

/** Returns the index of the best memory type to use for this type. Monad
 * returns with an error if it's bad
 NOTE: This function assumes that all object types use the same (device local) memory */
PROC vulkan_memory_find_best_type_index(
    std::bitset<32> valid_type_bits, VkMemoryPropertyFlags preferred_flags ) -> monad<i32>;

PROC vulkan_memory_allocate_block( vulkan_memory* context, vulkan_memory_block_args* arg ) -> fresult;

/** This is supposed to be used as a convenience function internally for a
    function like vulkan_memory_allocate_buffer(). It performs suballocation
    from device memory as an internal memory manager but without a backing
    type. */
PROC vulkan_memory_allocate_untyped( vulkan_memory* context, vulkan_allocate_args args )
-> monad<vulkan_memory_entry>;

/** Attempt to merge unused entries in each block */
PROC vulkan_memory_coalesce( vulkan_memory* arg ) -> void;

/** Deallocate entry from it's given block, may or may not perform coalescing */
PROC vulkan_memory_deallocate( vulkan_memory* arg, vulkan_memory_entry* allocation )
    -> pointer<vulkan_memory_node>;

/* Go through all blocks and find a memory node matching the allocation specification */
PROC vulkan_memory_search_suitible_node(
    pointer<vulkan_memory> memory, vulkan_allocate_args args )
-> pointer<vulkan_memory_node>;

/* Go through a single block and find a memory node matching the allocation specification */
PROC vulkan_memory_search_suitible_node_from_block(
    pointer<vulkan_memory> memory, pointer<vulkan_memory_block> block, vulkan_allocate_args args )
-> pointer<vulkan_memory_node>;

/** Uniform interface to help set up extra validation and tracking metadata that might be forgotten.

    NOTE: The free index is an indentifying position in vulkan_memory's free list */
PROC vulkan_memory_entry_mark_used(
    pointer<vulkan_memory> memory, pointer<vulkan_memory_node> args, i64 free_index ) -> fresult;

/** Uniform interface to help set up extra validation and tracking metadata that might be forgotten. */
PROC vulkan_memory_entry_mark_free(
    pointer<vulkan_memory> memory, pointer<vulkan_memory_node> args ) -> fresult;

/* Create 2 free entries which redistributed memory allocations */
PROC vulkan_memory_split_entry [[nodiscard]](
    pointer<vulkan_memory> memory,
    pointer<vulkan_memory_node> memory_node,
    vulkan_allocate_args args
)    -> pointer< vulkan_memory_node >;

PROC vulkan_memory_join_entry(
    pointer<vulkan_memory> memory,
    pointer<vulkan_memory_node> node_left,
    pointer<vulkan_memory_node> node_right,
    vulkan_allocate_args args
) -> fresult;

PROC vulkan_memory_join_entry [[nodiscard]](
    pointer<vulkan_memory> memory,
    pointer<vulkan_memory_node> left_node,
    pointer<vulkan_memory_node> right_node
)   -> pointer< vulkan_memory_node >;

PROC vulkan_memory_allocate_buffer( vulkan_memory* arg, vulkan_buffer* buffer ) -> fresult;

PROC vulkan_memory_allocate_image( vulkan_memory* arg, vulkan_image* image ) -> fresult;

PROC vulkan_init_pipelines() -> fresult;

/** Does nothing at present. You SHOULD call it anyway */
PROC vulkan_transfer_init( vulkan_transfer_context* arg ) -> fresult;

PROC vulkan_transfer_find_suitible_buffer( vulkan_transfer_context* context, i64 size )
-> search_result<vulkan_transfer_buffer>;

PROC vulkan_transfer_queue_buffer(
    vulkan_transfer_context* context,
    vulkan_buffer* buffer,
    i64 size,
    i64 buffer_offset
) -> monad< dynamic_span<void> >;

/** Do setup to prepare image so it is present and ready to draw on the GPU

    Images like most Vulkan need to be prepared and transfered in a special way
    before it can be drawn for render, this function serves to do anything
    related to that, transfering data, generating internal state, etc. */
PROC vulkan_image_prepare( render_image* arg ) -> fresult;

PROC vulkan_init() -> fresult;

PROC vulkan_destroy() -> void;

PROC vulkan_tick() -> void;

PROC vulkan_start_frame() -> void;

PROC vulkan_command_setup( vulkan_frame* frame ) -> void;

PROC vulkan_command_annotate_begin(
    VkCommandBuffer command, fstring label, rgba color = rgba_color::white ) -> void;

PROC vulkan_command_annotate_end( VkCommandBuffer command ) -> void;

PROC vulkan_command_draw( vulkan_frame* frame ) -> void;

/** Allocate a new resource (descriptor set) just for this frame */
PROC vulkan_draw_command_acquire_resource(
    vulkan_draw_command* arg, vulkan_frame* frame, vulkan_pipeline* pipeline, i32 count ) -> fresult;

/** Start-frame update to internal command data before starting recording into
    * the Vulkan command queue */
PROC vulkan_command_update_data( vulkan_frame* frame ) -> fresult;

/** Start-frame update to internal command data before starting recording into
 * the Vulkan command queue */
PROC vulkan_ui_mesh_command_update_data(
    vulkan_frame* frame, vulkan_pipeline* pipeline, vulkan_draw_command* draw_command )
    -> void;

/** Start-frame update to internal structures before starting recording into the
 * Vulkan command queue */
PROC vulkan_ui_blit_command_update_data(
    vulkan_frame* frame, vulkan_pipeline* pipeline, vulkan_draw_command* draw_command )
    -> void;

PROC vulkan_command_execute_transfers( vulkan_transfer_context* transfer, vulkan_frame* frame )
    -> fresult;

PROC vulkan_config_reload() -> fresult;

extern vulkan_context* g_vulkan;

}

PROC format_as( VkResult arg ) -> tyon::fstring;
