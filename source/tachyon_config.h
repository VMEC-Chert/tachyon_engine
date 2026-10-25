
// WARNING: Define this to your actual root before compiling!!!
#define TRIANGULATE_PROJECT_ROOT "/local/repos/vmec_repo/external/tachyon_engine"

/* NOTE: You may want dependencies managed seperately from this repository.  If
   this is the case you can set this to 1 and the dependencies will use standard
   search paths instead.

   NOTE: This SHOULD be 1 if you're using vendored dependencies especially through
   a dependency-managing system like CMake fetch, vcpkg or Bazel
   TODO: This needs a better system to seperate the config file from the repository.

   TODO: This should be 0 by default to allow a build-system free compile. This
   is very important for end developer convenience*/
#define TYON_COMPILER_MANAGED_INCLUDES 1

#define TYON_LIB_MERGED_UNITY 1

#define TYON_ENGINE_MAIN_STANDALONE 1

#define TYON_X11_ON REFLECTION_PLATFORM_LINUX

#define TYON_WAYLAND_ON REFLECTION_PLATFORM_LINUX

// Dumb fix for C++ conflict
// NOTE: This is an internal fix provided in my fork of the Vulkan headers.
// TODO: This should really be served as a part tachyon library at some point
#define VK_VMEC_APPLY_MODULE_FIX 1
