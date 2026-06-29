cmake_minimum_required(VERSION 3.20)

project(microflash_consumer LANGUAGES C)

find_package(microflash CONFIG REQUIRED)
include(CTest)

if (BUILD_TESTING)
    enable_testing()
endif()

add_executable(microflash_consumer main.c)
target_link_libraries(microflash_consumer PRIVATE microflash::microflash)
target_compile_features(microflash_consumer PRIVATE c_std_99)
add_test(NAME microflash.consumer COMMAND microflash_consumer)
