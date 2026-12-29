cmake_minimum_required(VERSION 3.16)

# The version of this build. Change it in every build you publish, and publish it under exactly the same text
set(PROJECT_VER "1.0.0")

# example_connect(): Wi-Fi or Ethernet, set up in menuconfig
set(EXTRA_COMPONENT_DIRS $ENV{IDF_PATH}/examples/common_components/protocol_examples_common)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(get_started)
