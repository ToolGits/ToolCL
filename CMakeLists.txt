cmake_minimum_required(VERSION 3.25)

project(ToolCL VERSION 0.5.0 LANGUAGES C)

include(GNUInstallDirs)
include(FetchContent)

message(STATUS "Configuring ToolCL ${PROJECT_VERSION}")

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")

option(TOOLCL_BUILD_EXAMPLES "Build ToolCL examples" ON)
option(TOOLCL_BUILD_3D "Build ToolCL 3D examples" ON)
option(TOOLCL_BUILD_TESTS "Build ToolCL tests" ON)
option(TOOLCL_FETCH_3D_DEPS "Fetch GLFW and GLEW when unavailable" ON)

if(TOOLCL_BUILD_3D AND NOT TOOLCL_BUILD_EXAMPLES)
    message(FATAL_ERROR
        "TOOLCL_BUILD_3D requires TOOLCL_BUILD_EXAMPLES"
    )
endif()

set(TOOLCL_SOURCES
    src/logger.c
    src/math.c
    src/vec2.c
    src/vec3.c
    src/mat4.c
    src/string.c
    src/platform.c
)

add_library(toolcl STATIC ${TOOLCL_SOURCES})

add_library(ToolCL::toolcl ALIAS toolcl)

set_target_properties(toolcl PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_include_directories(toolcl PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(UNIX)
    target_link_libraries(toolcl PUBLIC m)
endif()

set(TOOLCL_EXAMPLE_TARGETS)

if(TOOLCL_BUILD_EXAMPLES)
    foreach(example
        hello_world
        hello_random
    )
        add_executable(
            ${example}
            examples/experimental/${example}.c
        )

        target_link_libraries(
            ${example}
            PRIVATE ToolCL::toolcl
        )

        list(APPEND TOOLCL_EXAMPLE_TARGETS ${example})
    endforeach()

    if(TOOLCL_BUILD_3D)
        find_package(OpenGL REQUIRED)
        find_package(PkgConfig QUIET)

        set(TOOLCL_GLFW_TARGET "")
        set(TOOLCL_GLEW_TARGET "")

        if(PkgConfig_FOUND)
            pkg_check_modules(
                GLFW3
                QUIET
                IMPORTED_TARGET
                glfw3
            )
        endif()

        if(TARGET PkgConfig::GLFW3)
            set(TOOLCL_GLFW_TARGET PkgConfig::GLFW3)

        elseif(TOOLCL_FETCH_3D_DEPS)
            FetchContent_Declare(
                glfw
                GIT_REPOSITORY https://github.com/glfw/glfw.git
                GIT_TAG 3.4
            )

            set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

            FetchContent_MakeAvailable(glfw)

            set(TOOLCL_GLFW_TARGET glfw)

        else()
            message(FATAL_ERROR
                "GLFW3 not found and TOOLCL_FETCH_3D_DEPS is OFF"
            )
        endif()

        if(PkgConfig_FOUND)
            pkg_check_modules(
                GLEW
                QUIET
                IMPORTED_TARGET
                glew
            )
        endif()

        if(TARGET PkgConfig::GLEW)
            set(TOOLCL_GLEW_TARGET PkgConfig::GLEW)

        elseif(TOOLCL_FETCH_3D_DEPS)
            FetchContent_Declare(
                glew
                GIT_REPOSITORY https://github.com/nigels-com/glew.git
                GIT_TAG glew-2.2.0
                SOURCE_SUBDIR build/cmake
            )

            set(BUILD_UTILS OFF CACHE BOOL "" FORCE)
            set(BUILD_FRAMEWORK OFF CACHE BOOL "" FORCE)

            FetchContent_MakeAvailable(glew)

            if(TARGET glew_s)
                set(TOOLCL_GLEW_TARGET glew_s)

            elseif(TARGET glew)
                set(TOOLCL_GLEW_TARGET glew)

            else()
                message(FATAL_ERROR
                    "GLEW target was not created"
                )
            endif()

        else()
            message(FATAL_ERROR
                "GLEW not found and TOOLCL_FETCH_3D_DEPS is OFF"
            )
        endif()

        foreach(example
            hello_3d
            hello_3d_vsync
        )
            add_executable(
                ${example}
                examples/3d/${example}.c
            )

            target_link_libraries(
                ${example}
                PRIVATE
                ToolCL::toolcl
                ${TOOLCL_GLFW_TARGET}
                OpenGL::GL
            )

            list(APPEND TOOLCL_EXAMPLE_TARGETS ${example})
        endforeach()

        foreach(example
            hello_3d_lighting
            hello_3d_lighting_vsync
        )
            add_executable(
                ${example}
                examples/3d/${example}.c
            )

            target_link_libraries(
                ${example}
                PRIVATE
                ToolCL::toolcl
                ${TOOLCL_GLFW_TARGET}
                ${TOOLCL_GLEW_TARGET}
                OpenGL::GL
            )

            list(APPEND TOOLCL_EXAMPLE_TARGETS ${example})
        endforeach()
    endif()
endif()

set(TOOLCL_TEST_TARGETS)

if(TOOLCL_BUILD_TESTS)
    enable_testing()

    foreach(test
        test_logger
        test_math
        test_string
        test_vec
        test_mat4
    )
        add_executable(
            ${test}
            tests/${test}.c
        )

        target_link_libraries(
            ${test}
            PRIVATE ToolCL::toolcl
        )

        add_test(
            NAME ${test}
            COMMAND ${test}
        )

        list(APPEND TOOLCL_TEST_TARGETS ${test})
    endforeach()

    add_custom_target(toolcl_verify
        COMMAND
            ${CMAKE_CTEST_COMMAND}
            --test-dir "${PROJECT_BINARY_DIR}"
            --output-on-failure
        DEPENDS
            ${TOOLCL_TEST_TARGETS}
        USES_TERMINAL
    )
endif()

install(
    TARGETS toolcl
    EXPORT ToolCLTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(
    DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    EXPORT ToolCLTargets
    FILE ToolCLTargets.cmake
    NAMESPACE ToolCL::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ToolCL
)

set(TOOLCL_PACKAGE_NAME
    "toolcl-${PROJECT_VERSION}-linux-x86_64"
)

set(TOOLCL_DEPLOY_DIR
    "${PROJECT_BINARY_DIR}/deploy"
)

set(TOOLCL_PACKAGE_DIR
    "${TOOLCL_DEPLOY_DIR}/${TOOLCL_PACKAGE_NAME}"
)

set(TOOLCL_DIST_DIR
    "${PROJECT_SOURCE_DIR}/dist"
)

set(TOOLCL_ARCHIVE
    "${TOOLCL_DIST_DIR}/${TOOLCL_PACKAGE_NAME}.tar.gz"
)

set(TOOLCL_CHECKSUM
    "${TOOLCL_ARCHIVE}.sha256"
)

set(TOOLCL_WEBSITE_DOWNLOAD_DIR
    "${PROJECT_SOURCE_DIR}/website/downloads/${PROJECT_VERSION}/linux-x86_64"
)

set(TOOLCL_WEBSITE_ARCHIVE
    "${TOOLCL_WEBSITE_DOWNLOAD_DIR}/${TOOLCL_PACKAGE_NAME}.tar.gz"
)

set(TOOLCL_WEBSITE_CHECKSUM
    "${TOOLCL_WEBSITE_ARCHIVE}.sha256"
)

file(MAKE_DIRECTORY "${TOOLCL_DEPLOY_DIR}")

set(TOOLCL_PACKAGE_DEPENDS
    toolcl
)

list(APPEND TOOLCL_PACKAGE_DEPENDS
    ${TOOLCL_EXAMPLE_TARGETS}
)

if(TOOLCL_BUILD_TESTS)
    list(APPEND TOOLCL_PACKAGE_DEPENDS
        toolcl_verify
    )
endif()

set(TOOLCL_PACKAGE_COPY_COMMANDS)

foreach(example IN LISTS TOOLCL_EXAMPLE_TARGETS)
    list(APPEND TOOLCL_PACKAGE_COPY_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E copy
            "$<TARGET_FILE:${example}>"
            "${TOOLCL_PACKAGE_DIR}/bin/"
    )
endforeach()

set(TOOLCL_PACKAGE_SOURCE_COMMANDS)

foreach(directory
    examples
    tests
    cmake
)
    if(EXISTS "${PROJECT_SOURCE_DIR}/${directory}")
        list(APPEND TOOLCL_PACKAGE_SOURCE_COMMANDS
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${PROJECT_SOURCE_DIR}/${directory}"
                "${TOOLCL_PACKAGE_DIR}/source/${directory}"
        )
    endif()
endforeach()

add_custom_target(toolcl_package
    COMMAND ${CMAKE_COMMAND} -E remove_directory
        "${TOOLCL_PACKAGE_DIR}"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_PACKAGE_DIR}/bin"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_PACKAGE_DIR}/lib"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_PACKAGE_DIR}/include"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_PACKAGE_DIR}/source"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_DIST_DIR}"

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${TOOLCL_WEBSITE_DOWNLOAD_DIR}"

    COMMAND ${CMAKE_COMMAND} -E copy
        "$<TARGET_FILE:toolcl>"
        "${TOOLCL_PACKAGE_DIR}/lib/"

    ${TOOLCL_PACKAGE_COPY_COMMANDS}

    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/include"
        "${TOOLCL_PACKAGE_DIR}/include"

    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/src"
        "${TOOLCL_PACKAGE_DIR}/source/src"

    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/include"
        "${TOOLCL_PACKAGE_DIR}/source/include"

    ${TOOLCL_PACKAGE_SOURCE_COMMANDS}

    COMMAND ${CMAKE_COMMAND} -E copy
        "${PROJECT_SOURCE_DIR}/CMakeLists.txt"
        "${TOOLCL_PACKAGE_DIR}/source/CMakeLists.txt"

    COMMAND ${CMAKE_COMMAND} -E copy
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${TOOLCL_PACKAGE_DIR}/LICENSE"

    COMMAND ${CMAKE_COMMAND} -E copy
        "${PROJECT_SOURCE_DIR}/README.md"
        "${TOOLCL_PACKAGE_DIR}/README.md"

    COMMAND ${CMAKE_COMMAND} -E tar
        czf
        "${TOOLCL_ARCHIVE}"
        "${TOOLCL_PACKAGE_NAME}"

    COMMAND ${CMAKE_COMMAND}
        "-DTOOLCL_ARCHIVE=${TOOLCL_ARCHIVE}"
        "-DTOOLCL_CHECKSUM=${TOOLCL_CHECKSUM}"
        -P
        "${PROJECT_SOURCE_DIR}/cmake/write_checksum.cmake"

    COMMAND ${CMAKE_COMMAND} -E copy
        "${TOOLCL_ARCHIVE}"
        "${TOOLCL_WEBSITE_ARCHIVE}"

    COMMAND ${CMAKE_COMMAND} -E copy
        "${TOOLCL_CHECKSUM}"
        "${TOOLCL_WEBSITE_CHECKSUM}"

    DEPENDS
        ${TOOLCL_PACKAGE_DEPENDS}

    WORKING_DIRECTORY
        "${TOOLCL_DEPLOY_DIR}"

    USES_TERMINAL
)