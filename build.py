#!/usr/bin/env python3

import argparse
import sys
import typing
import json

# (cd /local/repos/vmec_repo/vmec ; clear; CC=clang CXX=clang++ bazelisk build "@sdl3" )

# clear ; bazel build //:tachyon_engine --sandbox_debug ; znotify

import source.python.tachyon_library as tyon

# SECTION: Argument parsing

# Temporary lazy option adding
_tool_flags = [
    "dry_run",
    "prototype_mode"
]

config_option: typing.TypeAlias = tyon.config_option
tool_config_define: list[config_option] = [
    config_option( name= "action", description = "Mode of operation for this command",
                   bool_option_yes = False,
                   value_choices = [
                       "build", "test", "prototype"
                   ] ),
    config_option( name= "dry_run", description = "Simulate modifying or destructive actions" ),
    config_option( name= "prototype_mode", description = "Run temporary prototyping only script" ),
]
tool_config: dict[str, config_option] = {
}

# Add all options to an easy to lookup dictionary
for x_option in tool_config_define:
    tool_config[ x_option.name ] = x_option
    tyon.tyon_log( tool_config[ x_option.name ] )

options = argparse.ArgumentParser()

# Add all config options as command line arguments
for k_option, v_option in tool_config.items():
    option_flag = "--" + v_option.name
    if v_option.bool_option_yes:
        options.add_argument(
            option_flag, action="store_true",
            help = v_option.description
        )
    else:
        if v_option.value_choices:
            options.add_argument(
                option_flag,
                action="store",
                help = v_option.description,
                choices = v_option.value_choices
            )
        else:
            options.add_argument(
                option_flag,
                action="store",
                help = v_option.description,
            )


# args, unknown_args = options.parse_known_args()
args = options.parse_args()
parsed_args = vars(args)
# Update internal config
for k_arg, v_arg in parsed_args.items():
    arg_exists: bool = (k_arg in tool_config)
    if arg_exists:
        is_bool = tool_config[ k_arg ].bool_option_yes
        if is_bool:
            tool_config[ k_arg ].on = v_arg
        else:
            tool_config[ k_arg ].value = v_arg

tyon.tyon_log( "Build Tool Config State:", tool_config )
# Write out config state for debugging
config_file_size_limit = 10000
def config_save_to_file( config: dict, config_filename: str ) -> bool:
    json_config = {}
    import dataclasses
    for k_option, v_option in tool_config.items():
        if not v_option.bool_option_yes:
            json_config[ "k_option" ] = v_option.value
        else:
            json_config[ "k_option" ] = v_option.on

    try:
        with open( config_filename, "w" ) as config_file:
            json_serial = json.dumps(json_config, indent = 1 )
            config_file.write( json_serial )
            # Null terminate the file before closing
            config_file.write( "\n" )
            tyon.log( "Write config file to '{config_file}'" )
    except Exception as e:
        tyon.log_error( f"Failed to write config file to: '{config_filename}'" )
        tyon.log_error( f"{e}" )
        return False
    return True
config_save_to_file( tool_config, "transient/config/build.json" )

# Main Program
def build_library():
    tyon.tyon_log( "Action: Building in library mode" )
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

def run_tests():
    tyon.tyon_log( "Action: Building and running tests" )
    # Redundant currently
    # tyon.execute( "CC=clang CXX=clang++ bazel test --compilation_mode=dbg '@tachyon_engine//source/tests:vulkan_basic_init' --test_output=all" )

    tyon.log( "Building and packaging tests" )
    tyon.execute_list( [
            "bazel",
            "run",
            "//:package_install_tests",
            "--compilation_mode=dbg",
            "--repo_env=CC=clang",
            "--repo_env=CXX=clang++"
        ])

    tyon.log( "Executing tests" )
    tyon.execute_list([ "transient/package/tests/runtime/vulkan_basic_init" ])
    tyon.execute_list([ "transient/package/tests/runtime/vulkan_tick" ])

tyon.tyon_log( "value", type(tool_config[ "action" ].value), tool_config[ "action" ].value )
if tool_config[ "action" ].value == None:
    tyon.tyon_error( "'action' arugment was not provided" )
    sys.exit( 1 )
elif tool_config[ "action" ].value == "build":
    build_library()

elif tool_config[ "action" ].value == "test":
    run_tests()

elif  tool_config[ "action" ].value == "prototype":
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

else:
    tyon.tyon_error( "\n\naction arugment was not provided a valid value, provided value: ",
                    tool_config[ "action" ].value)
    sys.exit( 1 )
