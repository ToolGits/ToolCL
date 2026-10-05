cmake_minimum_required(VERSION 3.25)

project(ToolCL VERSION 0.4.5 LANGUAGES C)

message(STATUS "Configuring ToolCL ${PROJECT_VERSION}")

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(TOOLCL_BUILD_EXAMPLES "Build ToolCL examples" ON)
option(TOOLCL_BUILD_3D "Build ToolCL 3D examples" ON)
option(TOOLCL_BUILD_TESTS "Build ToolCL tests" ON)
option(TOOLCL_FETCH_3D_DEPS "Fetch GLFW and GLEW when unavailable" ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)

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

target_include_directories(toolcl PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

if(UNIX)
    target_link_libraries(toolcl PUBLIC m)
endif()

if(TOOLCL_BUILD_EXAMPLES)
    add_executable(hello_world
        examples/experimental/hello_world.c
    )

    target_link_libraries(hello_world PRIVATE toolcl)

    add_executable(hello_random
        examples/experimental/hello_random.c
    )

    target_link_libraries(hello_random PRIVATE toolcl)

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
            include(FetchContent)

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
            include(FetchContent)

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

        add_executable(
            hello_3d
            examples/3d/hello_3d.c
        )

        target_link_libraries(
            hello_3d
            PRIVATE
            toolcl
            ${TOOLCL_GLFW_TARGET}
            OpenGL::GL
        )

        add_executable(
            hello_3d_vsync
            examples/3d/hello_3d_vsync.c
        )

        target_link_libraries(
            hello_3d_vsync
            PRIVATE
            toolcl
            ${TOOLCL_GLFW_TARGET}
            OpenGL::GL
        )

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
                toolcl
                ${TOOLCL_GLFW_TARGET}
                ${TOOLCL_GLEW_TARGET}
                OpenGL::GL
            )
        endforeach()
    endif()
endif()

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
            PRIVATE
            toolcl
        )

        add_test(
            NAME ${test}
            COMMAND ${test}
        )
    endforeach()
endif()
add_custom_target(toolcl_verify
    COMMAND
        ${CMAKE_CTEST_COMMAND}
        --test-dir ${PROJECT_BINARY_DIR}
        --output-on-failure
    DEPENDS
        test_logger
        test_math
        test_string
        test_vec
        test_mat4
    USES_TERMINAL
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

add_custom_target(toolcl_package
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${TOOLCL_PACKAGE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_PACKAGE_DIR}/bin"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_PACKAGE_DIR}/lib"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_PACKAGE_DIR}/include"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_PACKAGE_DIR}/source"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TOOLCL_WEBSITE_DOWNLOAD_DIR}"

    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:toolcl>" "${TOOLCL_PACKAGE_DIR}/lib/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_world>" "${TOOLCL_PACKAGE_DIR}/bin/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_random>" "${TOOLCL_PACKAGE_DIR}/bin/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_3d>" "${TOOLCL_PACKAGE_DIR}/bin/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_3d_vsync>" "${TOOLCL_PACKAGE_DIR}/bin/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_3d_lighting>" "${TOOLCL_PACKAGE_DIR}/bin/"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hello_3d_lighting_vsync>" "${TOOLCL_PACKAGE_DIR}/bin/"

    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/include" "${TOOLCL_PACKAGE_DIR}/include"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/src" "${TOOLCL_PACKAGE_DIR}/source/src"
COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/include" "${TOOLCL_PACKAGE_DIR}/source/include"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/examples" "${TOOLCL_PACKAGE_DIR}/source/examples"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/tests" "${TOOLCL_PACKAGE_DIR}/source/tests"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/cmake" "${TOOLCL_PACKAGE_DIR}/source/cmake"

    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_SOURCE_DIR}/CMakeLists.txt" "${TOOLCL_PACKAGE_DIR}/source/CMakeLists.txt"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_SOURCE_DIR}/LICENSE" "${TOOLCL_PACKAGE_DIR}/LICENSE"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_SOURCE_DIR}/README.md" "${TOOLCL_PACKAGE_DIR}/README.md"

    COMMAND ${CMAKE_COMMAND} -E tar "czf" "${TOOLCL_ARCHIVE}" "${TOOLCL_PACKAGE_NAME}"

    COMMAND ${CMAKE_COMMAND}
        -DTOOLCL_ARCHIVE="${TOOLCL_ARCHIVE}"
        -DTOOLCL_CHECKSUM="${TOOLCL_CHECKSUM}"
        -P
        "${PROJECT_SOURCE_DIR}/cmake/write_checksum.cmake"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${TOOLCL_ARCHIVE}"
        "${TOOLCL_WEBSITE_ARCHIVE}"

    COMMAND ${CMAKE_COMMAND} -E copy
        "${TOOLCL_CHECKSUM}"
        "${TOOLCL_WEBSITE_CHECKSUM}"

    DEPENDS
        toolcl_verify
        toolcl
        hello_world
        hello_random
        hello_3d
        hello_3d_vsync
        hello_3d_lighting
        hello_3d_lighting_vsync

    WORKING_DIRECTORY "${TOOLCL_DEPLOY_DIR}"
    USES_TERMINAL
)
