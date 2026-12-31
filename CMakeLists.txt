cmake_minimum_required(VERSION 3.20)

project(SDL_gp LANGUAGES C)

find_package(SDL3 CONFIG REQUIRED)

option(SDL_GP_BUILD_GRADIENT_SHADERS
       "Build optional runtime gradient shader assets" ON)

add_library(SDL_gp INTERFACE)
target_include_directories(SDL_gp INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(SDL_gp INTERFACE SDL3::SDL3)

set(SDL_GP_GRADIENT_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(SDL_GP_GRADIENT_ASSETS)
set(SDL_GP_GRADIENT_CAPABILITIES)
set(SDL_GP_GRADIENT_SPV "")
set(SDL_GP_GRADIENT_SPV_GENERATED FALSE)
set(SDL_GP_GRADIENT_DXIL "")
set(SDL_GP_GRADIENT_METALLIB "")
set(SDL_GP_GRADIENT_METAL_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.msl")

if(SDL_GP_BUILD_GRADIENT_SHADERS)
  find_program(SDL_GP_GLSLC NAMES glslc)
  find_program(SDL_GP_GLSLANG_VALIDATOR NAMES glslangValidator)
  find_program(SDL_GP_DXC NAMES dxc)
  find_program(SDL_GP_XCRUN NAMES xcrun)
  set(SDL_GP_METAL_AVAILABLE FALSE)
  if(APPLE AND SDL_GP_XCRUN)
    execute_process(
      COMMAND "${SDL_GP_XCRUN}" --sdk macosx --find metal
      RESULT_VARIABLE SDL_GP_METAL_RESULT
      OUTPUT_QUIET ERROR_QUIET)
    execute_process(
      COMMAND "${SDL_GP_XCRUN}" --sdk macosx --find metallib
      RESULT_VARIABLE SDL_GP_METALLIB_RESULT
      OUTPUT_QUIET ERROR_QUIET)
    if(SDL_GP_METAL_RESULT EQUAL 0 AND SDL_GP_METALLIB_RESULT EQUAL 0)
      set(SDL_GP_METAL_AVAILABLE TRUE)
    endif()
  endif()

  if(SDL_GP_GLSLC)
    set(SDL_GP_GRADIENT_SPV
        "${SDL_GP_GRADIENT_OUTPUT_DIR}/gradient.frag.spv")
    add_custom_command(
      OUTPUT "${SDL_GP_GRADIENT_SPV}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${SDL_GP_GRADIENT_OUTPUT_DIR}"
      COMMAND "${SDL_GP_GLSLC}" --target-env=vulkan1.0 -fshader-stage=frag
              "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.glsl"
              -o "${SDL_GP_GRADIENT_SPV}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.glsl"
      VERBATIM)
    list(APPEND SDL_GP_GRADIENT_ASSETS "${SDL_GP_GRADIENT_SPV}")
    set(SDL_GP_GRADIENT_SPV_GENERATED TRUE)
    set(SDL_GP_GRADIENT_CAPABILITIES "SPIR-V: enabled (glslc)")
  elseif(SDL_GP_GLSLANG_VALIDATOR)
    set(SDL_GP_GRADIENT_SPV
        "${SDL_GP_GRADIENT_OUTPUT_DIR}/gradient.frag.spv")
    add_custom_command(
      OUTPUT "${SDL_GP_GRADIENT_SPV}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${SDL_GP_GRADIENT_OUTPUT_DIR}"
      COMMAND "${SDL_GP_GLSLANG_VALIDATOR}" -V --target-env vulkan1.0
              -S frag "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.glsl"
              -o "${SDL_GP_GRADIENT_SPV}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.glsl"
      VERBATIM)
    list(APPEND SDL_GP_GRADIENT_ASSETS "${SDL_GP_GRADIENT_SPV}")
    set(SDL_GP_GRADIENT_SPV_GENERATED TRUE)
    set(SDL_GP_GRADIENT_CAPABILITIES
        "SPIR-V: enabled (glslangValidator)")
  else()
    list(APPEND SDL_GP_GRADIENT_CAPABILITIES
         "SPIR-V: unavailable (glslc/glslangValidator not found)")
  endif()

  if(SDL_GP_DXC)
    set(SDL_GP_GRADIENT_DXIL
        "${SDL_GP_GRADIENT_OUTPUT_DIR}/gradient.frag.dxil")
    add_custom_command(
      OUTPUT "${SDL_GP_GRADIENT_DXIL}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${SDL_GP_GRADIENT_OUTPUT_DIR}"
      COMMAND "${SDL_GP_DXC}" -T ps_6_0 -E main
              "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.hlsl"
              -Fo "${SDL_GP_GRADIENT_DXIL}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.hlsl"
      VERBATIM)
    list(APPEND SDL_GP_GRADIENT_ASSETS "${SDL_GP_GRADIENT_DXIL}")
    list(APPEND SDL_GP_GRADIENT_CAPABILITIES "DXIL: enabled (dxc)")
  else()
    list(APPEND SDL_GP_GRADIENT_CAPABILITIES "DXIL: unavailable (dxc not found)")
  endif()

  if(SDL_GP_METAL_AVAILABLE)
    set(SDL_GP_GRADIENT_METALLIB
        "${SDL_GP_GRADIENT_OUTPUT_DIR}/gradient.frag.metallib")
    set(SDL_GP_GRADIENT_AIR
        "${SDL_GP_GRADIENT_OUTPUT_DIR}/gradient.frag.air")
    add_custom_command(
      OUTPUT "${SDL_GP_GRADIENT_METALLIB}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${SDL_GP_GRADIENT_OUTPUT_DIR}"
      COMMAND "${SDL_GP_XCRUN}" -sdk macosx metal -c
              "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.msl"
              -o "${SDL_GP_GRADIENT_AIR}"
      COMMAND "${SDL_GP_XCRUN}" -sdk macosx metallib
              "${SDL_GP_GRADIENT_AIR}" -o "${SDL_GP_GRADIENT_METALLIB}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient.frag.msl"
      BYPRODUCTS "${SDL_GP_GRADIENT_AIR}"
      VERBATIM)
    list(APPEND SDL_GP_GRADIENT_ASSETS "${SDL_GP_GRADIENT_METALLIB}")
    list(APPEND SDL_GP_GRADIENT_CAPABILITIES "Metal: enabled (xcrun metal)")
  else()
    list(APPEND SDL_GP_GRADIENT_CAPABILITIES
         "Metal library: unavailable (requires Apple metal toolchain; MSL source is available)")
  endif()
else()
  list(APPEND SDL_GP_GRADIENT_CAPABILITIES
       "SPIR-V/DXIL/Metal library: disabled (SDL_GP_BUILD_GRADIENT_SHADERS=OFF); MSL source: available")
endif()

add_custom_target(SDL_gp_gradient_shader DEPENDS ${SDL_GP_GRADIENT_ASSETS})

if(SDL_GP_GRADIENT_SPV_GENERATED)
  target_compile_definitions(SDL_gp INTERFACE
    "SDL_GP_GRADIENT_SPV_PATH=\"deps/sdl_gp/shaders/gradient.frag.spv\"")
else()
  target_compile_definitions(SDL_gp INTERFACE "SDL_GP_GRADIENT_SPV_PATH=\"\"")
endif()

string(JOIN "; " SDL_GP_GRADIENT_STATUS ${SDL_GP_GRADIENT_CAPABILITIES})
message(STATUS "SDL_gp gradient shader formats: ${SDL_GP_GRADIENT_STATUS}")

if(SDL_GP_GRADIENT_SPV)
  install(FILES "${SDL_GP_GRADIENT_SPV}"
          DESTINATION "share/SDL_gp/shaders")
endif()
if(SDL_GP_GRADIENT_DXIL)
  install(FILES "${SDL_GP_GRADIENT_DXIL}"
          DESTINATION "share/SDL_gp/shaders")
endif()
if(SDL_GP_GRADIENT_METALLIB)
  install(FILES "${SDL_GP_GRADIENT_METALLIB}"
          DESTINATION "share/SDL_gp/shaders")
endif()
install(FILES "${SDL_GP_GRADIENT_METAL_SOURCE}"
        DESTINATION "share/SDL_gp/shaders")
install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pattern.frag.spv"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pattern.frag.dxil"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pattern.frag.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pattern.frag.hlsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pattern.frag.msl"
        DESTINATION "share/SDL_gp/shaders")
