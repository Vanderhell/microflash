cmake_minimum_required(VERSION 3.20)

project(microflash LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(MICROFLASH_ENABLE_WARNINGS_AS_ERRORS "Treat project warnings as errors" ON)

if (BUILD_TESTING)
    enable_language(CXX)
    enable_testing()
endif()

add_library(microflash src/mflash.c)
add_library(microflash::microflash ALIAS microflash)

target_include_directories(microflash
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_compile_features(microflash PUBLIC c_std_99)
set_target_properties(microflash PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
)

if (MICROFLASH_ENABLE_WARNINGS_AS_ERRORS)
    target_compile_options(microflash PRIVATE
        $<$<C_COMPILER_ID:MSVC>:/W4 /WX>
        $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
    )
endif()

if (BUILD_TESTING)
    add_executable(microflash_tests tests/test_all.c)
    target_link_libraries(microflash_tests PRIVATE microflash)
    target_include_directories(microflash_tests PRIVATE include)
    set_target_properties(microflash_tests PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )
    if (MICROFLASH_ENABLE_WARNINGS_AS_ERRORS)
        target_compile_options(microflash_tests PRIVATE
            $<$<C_COMPILER_ID:MSVC>:/W4 /WX>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
        )
    endif()
    add_test(NAME microflash.runtime COMMAND microflash_tests)

    function(microflash_add_compile_fail_test test_name source_file)
        if (MSVC)
            add_test(NAME ${test_name}
                COMMAND ${CMAKE_C_COMPILER}
                        /nologo
                        /std:c11
                        /W4
                        /WX
                        /Zs
                        /I${CMAKE_CURRENT_SOURCE_DIR}/include
                        ${CMAKE_CURRENT_SOURCE_DIR}/${source_file}
            )
        else()
            add_test(NAME ${test_name}
                COMMAND ${CMAKE_C_COMPILER}
                        -std=c99
                        -Werror
                        -I${CMAKE_CURRENT_SOURCE_DIR}/include
                        -fsyntax-only
                        ${CMAKE_CURRENT_SOURCE_DIR}/${source_file}
            )
        endif()
        set_tests_properties(${test_name} PROPERTIES WILL_FAIL TRUE)
    endfunction()

    microflash_add_compile_fail_test(compile_fail_adapter_removed tests/compile_fail_adapter_removed.c)
    microflash_add_compile_fail_test(compile_fail_driver_signature tests/compile_fail_driver_signature.c)
    microflash_add_compile_fail_test(compile_fail_read_const tests/compile_fail_read_const.c)

    add_executable(microflash_include_twice tests/include_twice.c)
    target_include_directories(microflash_include_twice PRIVATE include)
    target_link_libraries(microflash_include_twice PRIVATE microflash)
    set_target_properties(microflash_include_twice PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )
    add_test(NAME microflash.include_twice COMMAND microflash_include_twice)

    add_executable(microflash_multi_tu
        tests/multi_tu_a.c
        tests/multi_tu_b.c
        tests/multi_tu_main.c
    )
    target_include_directories(microflash_multi_tu PRIVATE include)
    target_link_libraries(microflash_multi_tu PRIVATE microflash)
    set_target_properties(microflash_multi_tu PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )
    add_test(NAME microflash.multi_tu COMMAND microflash_multi_tu)

    add_executable(microflash_cpp_consumer
        tests/cxx_consumer.cpp
    )
    target_include_directories(microflash_cpp_consumer PRIVATE include)
    target_link_libraries(microflash_cpp_consumer PRIVATE microflash)
    set_target_properties(microflash_cpp_consumer PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )
    add_test(NAME microflash.cpp_consumer COMMAND microflash_cpp_consumer)
endif()

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/microflashConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/microflashConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microflash
    NO_CHECK_REQUIRED_COMPONENTS_MACRO
)

install(TARGETS microflash
    EXPORT microflashTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES include/mflash.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT microflashTargets
    NAMESPACE microflash::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microflash
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/microflashConfig.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/microflash
)
