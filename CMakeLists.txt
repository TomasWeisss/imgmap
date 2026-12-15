cmake_minimum_required(VERSION 3.28...4.4)
project(imgmap
  VERSION 0.1
  LANGUAGES C CXX
)

# Static CRT for every target (deps included): one self-contained exe, no vcruntime DLLs to load at startup.
# Must be set before the dependencies are added.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Dependencies
include(cmake/fetch-deps.cmake)


# Target
file(GLOB_RECURSE CPP_SOURCE_FILES CONFIGURE_DEPENDS "src/*.h" "src/*.cpp")
add_executable(${PROJECT_NAME}
  ${CPP_SOURCE_FILES}
  src/win.manifest
)

set_target_properties(${PROJECT_NAME} PROPERTIES
  CXX_EXTENSIONS OFF
  CXX_SCAN_FOR_MODULES OFF # No C++20 modules, skip per-file dependency scan
)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME} PRIVATE APP_NAME="${PROJECT_NAME}")
target_compile_definitions(${PROJECT_NAME} PRIVATE VK_NO_PROTOTYPES)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if (WIN32)
    # UNICODE: Generic Win32 calls resolve to W, always call explicitly
    target_compile_definitions(${PROJECT_NAME} PRIVATE
      UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
    )
endif ()

target_link_libraries(${PROJECT_NAME} PRIVATE
  Vulkan::Headers
  volk::volk
  glfw
  GPUOpen::VulkanMemoryAllocator
  Vulkan::UtilityHeaders
)


# Compiler flags
if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
      $<$<COMPILE_LANGUAGE:CXX>:/W4 /w14062 /utf-8 /Zc:preprocessor /Zc:__cplusplus>
    )
else ()
    target_compile_options(${PROJECT_NAME} PRIVATE
      $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -pedantic -Wno-sign-compare>
    )
endif ()


# Build and run debug
add_custom_target(run
  COMMAND ${PROJECT_NAME}
  DEPENDS ${PROJECT_NAME}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL
)
