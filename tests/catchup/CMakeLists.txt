# catchup - the catch-up boost's rules (src/game/catchup.h).
#   cmake --build <build> --target bo3_catchup_test && ctest -R bo3_catchup
cmake_minimum_required(VERSION 3.20)
if(NOT TARGET burnout3)
    project(bo3_catchup_test C)
    set(CMAKE_C_STANDARD 11)
endif()
add_executable(bo3_catchup_test test_main.c)
target_include_directories(bo3_catchup_test PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../src/game)
enable_testing()
add_test(NAME bo3_catchup COMMAND bo3_catchup_test)
