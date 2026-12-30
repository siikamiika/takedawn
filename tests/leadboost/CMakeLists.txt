# leadboost - who loses the boost at game.leader_no_boost (src/game/leadboost.h).
#   cmake --build <build> --target bo3_leadboost_test && ctest -R bo3_leadboost
add_executable(bo3_leadboost_test test_main.c)
target_include_directories(bo3_leadboost_test PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../src/game)
enable_testing()
add_test(NAME bo3_leadboost COMMAND bo3_leadboost_test)
