#!/usr/bin/env python3

import argparse
import sys

# (cd /local/repos/vmec_repo/vmec ; clear; CC=clang CXX=clang++ bazelisk build "@sdl3" )

# clear ; bazel build //:tachyon_engine --sandbox_debug ; znotify

import source.python.tachyon_library as tyon

_tool_options = [
    "dry_run",
    "prototype_mode"
]
tool_options = {}
options = argparse.ArgumentParser()

for v_option in _tool_options:
    tool_options[ v_option ] = None
    option_flag = "--" + v_option
    options.add_argument( option_flag, action="store_true" )

# args, unknown_args = options.parse_known_args()
args = options.parse_args()
tool_options.update( vars(args) )
tyon.tyon_log( "Build Tool Config State:", tool_options )

if not tool_options[ "prototype_mode" ]:
    error_code = tyon.execute_list([
        "bazel",
        "build",
        "//:tachyon_engine",
        "--compilation_mode=dbg",
        "--sandbox_debug",
        "--verbose_failures",
        "--experimental_sibling_repository_layout",
        "--repo_env=CC=clang",
        "--repo_env=CXX=clang++",
    ])
    tyon.execute_list( [
        "bazel",
        "run",
        "//:package_install",
        "--repo_env=CC=clang",
        "--repo_env=CXX=clang++"
    ])
    tyon.execute( "notify-send 'Shell Finished' --hint string:sound-file:/usr/share/sounds/ocean/stereo/power-plug.oga" )
    sys.exit( error_code )

else:
    # Prototyping Commands
    error_code = tyon.execute_list([
        "bazel",
        "build",
        "//:tachyon_engine",
        "--compilation_mode=dbg",
        "--sandbox_debug",
        "--verbose_failures",
        "--experimental_sibling_repository_layout",
        # "--compile_one_dependency",
        "--copt=-E"
    ])
    sys.exit( error_code )

# Test
tyon.execute( "CC=clang CXX=clang++ bazel test --compilation_mode=dbg '@tachyon_engine//source/tests:vulkan_basic_init' --test_output=all" )

tyon.execute_list( [
        "bazel",
        "run",
        "//:package_install_tests",
        "--compilation_mode=dbg",
        "--repo_env=CC=clang",
        "--repo_env=CXX=clang++"
    ])

tyon.execute_list([[
    " transient/package/tests/runtime/vulkan_basic_init"
]])
