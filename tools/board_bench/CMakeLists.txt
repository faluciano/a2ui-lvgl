# Board bench: renders the upstream basic catalog examples on a real display
# and reports timings, heap and stack, and screenshots over the console.
# See README.md.
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(a2ui_board_bench)
