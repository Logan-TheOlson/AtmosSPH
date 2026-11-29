cmake_minimum_required(VERSION 3.20 FATAL_ERROR)
set(NAME Stjarna)
project(${NAME})

# Single-config generators (Makefiles/Ninja) default to an unoptimized build; make Release the default.
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(STJARNA_STATIC   "Link SDL3 and the C++ runtime statically: a self-contained release build" OFF)
option(STJARNA_PORTABLE "Target a baseline x86-64 CPU instead of -march=native (for builds you share)" OFF)

include(FetchContent)
FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui
        GIT_TAG        docking
        GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(volk
        GIT_REPOSITORY https://github.com/zeux/volk
        GIT_TAG        master
        GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(volk)

# Detect Vulkan SDK cleanly without triggering false warnings on package-managed environments
if (NOT IS_DIRECTORY $ENV{VULKAN_SDK})
    if (WIN32)
        message(WARNING "Vulkan SDK not detected, if installed please set VULKAN_SDK env var or manually provide libraries")
    else()
        message(STATUS "Vulkan SDK environment variable not found; fallback to native system package discovery")
    endif()
else()
    message(STATUS "Found Vulkan SDK in $ENV{VULKAN_SDK}")
    include_directories(SYSTEM $ENV{VULKAN_SDK}/include)
endif()

find_package(Vulkan REQUIRED)

# Clean, Cross-Platform discovery for SDL3
if (STJARNA_STATIC)
    # Build SDL3 from source as a static library so the executable needs no SDL3 install/DLL.
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON  CACHE BOOL "" FORCE)
    set(SDL_TESTS  OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL
            GIT_TAG        release-3.4.20
            GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(SDL3)
    set(SDL_LIBRARY SDL3::SDL3-static)
elseif (WIN32)
    set(SDL3_ROOT "C:/SDL3/x86_64-w64-mingw32" CACHE PATH "Root directory of the SDL3 SDK (containing lib/)")
    find_library(SDL_LIBRARY NAMES SDL3 HINTS "${SDL3_ROOT}/lib" REQUIRED)
else()
    # On CachyOS/Arch, find natively using system targets
    find_package(SDL3 REQUIRED)
    set(SDL_LIBRARY SDL3::SDL3)
endif()

# Shader compiler: glslc (Vulkan SDK / shaderc) or, failing that, glslangValidator.
find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
if (GLSLC)
    set(SHADER_COMPILE ${GLSLC})
else()
    find_program(GLSLANG glslangValidator HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)
    set(SHADER_COMPILE ${GLSLANG} -V)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/")

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(SHADER_OUT ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/shaders)
add_custom_command(
        OUTPUT  ${SHADER_OUT}/circle.vert.spv ${SHADER_OUT}/circle.frag.spv
        COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUT}
        COMMAND ${SHADER_COMPILE} ${SHADER_DIR}/circle.vert -o ${SHADER_OUT}/circle.vert.spv
        COMMAND ${SHADER_COMPILE} ${SHADER_DIR}/circle.frag -o ${SHADER_OUT}/circle.frag.spv
        DEPENDS ${SHADER_DIR}/circle.vert ${SHADER_DIR}/circle.frag
        VERBATIM
)
add_custom_command(
        OUTPUT  ${SHADER_OUT}/rect.vert.spv ${SHADER_OUT}/rect.frag.spv
        COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUT}
        COMMAND ${SHADER_COMPILE} ${SHADER_DIR}/rect.vert -o ${SHADER_OUT}/rect.vert.spv
        COMMAND ${SHADER_COMPILE} ${SHADER_DIR}/rect.frag -o ${SHADER_OUT}/rect.frag.spv
        DEPENDS ${SHADER_DIR}/rect.vert ${SHADER_DIR}/rect.frag
        VERBATIM
)
add_custom_target(Shaders DEPENDS
        ${SHADER_OUT}/circle.vert.spv ${SHADER_OUT}/circle.frag.spv
        ${SHADER_OUT}/rect.vert.spv ${SHADER_OUT}/rect.frag.spv
)

# Shaders and the Karla UI font (shipped with imgui's misc/fonts) are embedded into the executable
# as byte arrays, so a release needs no files next to it.
set(EMBED_DIR ${CMAKE_BINARY_DIR}/embedded)
set(EMBEDDED_SOURCES "")
function(embed_file input symbol)
    set(out ${EMBED_DIR}/${symbol}.cpp)
    add_custom_command(
            OUTPUT  ${out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${EMBED_DIR}
            COMMAND ${CMAKE_COMMAND} -DINPUT=${input} -DOUTPUT=${out} -DSYMBOL=${symbol}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFile.cmake
            DEPENDS ${input} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFile.cmake
            VERBATIM
    )
    list(APPEND EMBEDDED_SOURCES ${out})
    set(EMBEDDED_SOURCES ${EMBEDDED_SOURCES} PARENT_SCOPE)
endfunction()
embed_file(${SHADER_OUT}/circle.vert.spv Embedded_circle_vert)
embed_file(${SHADER_OUT}/circle.frag.spv Embedded_circle_frag)
embed_file(${SHADER_OUT}/rect.vert.spv   Embedded_rect_vert)
embed_file(${SHADER_OUT}/rect.frag.spv   Embedded_rect_frag)
embed_file(${imgui_SOURCE_DIR}/misc/fonts/Karla-Regular.ttf Embedded_font_karla)

# Safe Platform Platform Flags
if (WIN32)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DVK_USE_PLATFORM_WIN32_KHR")
elseif (UNIX AND NOT APPLE)
    # Check if we want Wayland or fallback to X11 if using an X11 session
    if ("$ENV{XDG_SESSION_TYPE}" STREQUAL "wayland")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DVK_USE_PLATFORM_WAYLAND_KHR")
    else()
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DVK_USE_PLATFORM_XLIB_KHR")
    endif()
endif()
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DNOMINMAX")
if (MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /EHsc")
endif()

add_library(imgui_lib STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
)
target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
        ${Vulkan_INCLUDE_DIRS}
)
target_compile_definitions(imgui_lib PRIVATE
        IMGUI_IMPL_VULKAN_USE_VOLK
        "IMGUI_IMPL_VULKAN_VOLK_FILENAME=<volk.h>"
        VK_NO_PROTOTYPES
)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(imgui_lib PRIVATE -Wno-stringop-overflow)
endif()
target_link_libraries(imgui_lib PUBLIC volk PRIVATE ${SDL_LIBRARY})

add_executable(${NAME}
        src/main.cpp
        src/physics/Sph.cpp
        src/engine/Engine.cpp
        src/engine/EngineSim.cpp
        src/engine/EngineUi.cpp
        src/engine/EnginePanels.cpp
        src/engine/ProfileLogger.cpp
        src/engine/Object.cpp
        src/engine/Scene.cpp
        src/engine/ScenePresetIO.cpp
        src/renderer/App.cpp
        src/renderer/Window.cpp
        src/renderer/VulkanContext.cpp
        src/ui/Workspace.cpp
        src/ui/Widgets.cpp
        src/ui/Style.cpp
        src/ui/EventGizmo.cpp
        src/util/Profiler.cpp
        src/util/ThreadPool.cpp
        src/util/Recorder.cpp
        src/util/DataRecorder.cpp
        src/util/RunNaming.cpp
        src/util/Vector.cpp
        src/util/AppDir.cpp
        ${EMBEDDED_SOURCES}
        src/util/ColorPattern.cpp
        src/physics/GravityParams.cpp
        src/physics/Quadtree.cpp
        src/physics/Gravity.cpp
        resource.rc
        Stjarna.manifest
)

target_include_directories(${NAME} PRIVATE include)
target_compile_definitions(${NAME} PRIVATE VK_NO_PROTOTYPES)
if (WIN32)
    target_compile_definitions(${NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
set_target_properties(${NAME} PROPERTIES DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(${NAME} PRIVATE cxx_std_20)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    if (STJARNA_PORTABLE)
        target_compile_options(${NAME} PRIVATE $<$<CONFIG:Release>:-O3 -march=x86-64-v2 -mtune=generic>)
    else()
        target_compile_options(${NAME} PRIVATE $<$<CONFIG:Release>:-O3 -march=native>)
    endif()
elseif (MSVC)
    target_compile_options(${NAME} PRIVATE $<$<CONFIG:Release>:/O2 /arch:AVX2>)
endif()
target_link_libraries(${NAME} PRIVATE ${SDL_LIBRARY} imgui_lib volk)
add_dependencies(${NAME} Shaders)

if (MINGW)
    target_link_options(${NAME} PRIVATE -static-libgcc -static-libstdc++ -mwindows)
    if (STJARNA_STATIC)
        target_link_options(${NAME} PRIVATE -static)  # winpthread etc. linked in: no extra DLLs
    else()
        get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
        add_custom_command(TARGET ${NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${MINGW_BIN_DIR}/libwinpthread-1.dll" "$<TARGET_FILE_DIR:${NAME}>"
                VERBATIM
        )
    endif()
elseif (STJARNA_STATIC AND UNIX AND NOT APPLE)
    target_link_options(${NAME} PRIVATE -static-libgcc -static-libstdc++)
endif ()

# Fixed: Wrapped inside an if(WIN32) block so it won't crash Linux builds
if (WIN32 AND NOT STJARNA_STATIC)
    add_custom_command(TARGET ${NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL3_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:${NAME}>"
            VERBATIM
    )
endif()
