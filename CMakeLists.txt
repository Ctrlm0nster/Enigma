cmake_minimum_required(VERSION 3.22)

project(Enigma VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(ENIGMA_INSTALL_DATA_DIR "${CMAKE_INSTALL_DATADIR}/enigma")
file(RELATIVE_PATH ENIGMA_INSTALL_RESOURCE_DIR "${CMAKE_INSTALL_FULL_BINDIR}"
     "${CMAKE_INSTALL_FULL_DATADIR}/enigma")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENIGMA_ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan" OFF)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

function(enigma_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
  endif()
endfunction()

function(enigma_enable_sanitizers target)
  if(ENIGMA_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -fno-omit-frame-pointer
                                             -fsanitize=address,undefined)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()

set(ENIGMA_CORE_SOURCES
  src/Charactermap.cpp
  src/Rotor.cpp
  src/Reflector.cpp
  src/Plugboard.cpp
  src/EnigmaMachine.cpp
  src/EnigmaSettings.cpp
)

add_library(EnigmaCore ${ENIGMA_CORE_SOURCES})
target_include_directories(EnigmaCore PUBLIC include)
target_compile_features(EnigmaCore PUBLIC cxx_std_20)
enigma_set_warnings(EnigmaCore)
enigma_enable_sanitizers(EnigmaCore)

option(ENIGMA_BUILD_WORKBENCH "Build Enigma Workbench GUI application" ON)
option(ENIGMA_REQUIRE_SHADER_VALIDATION "Require spirv-val for Workbench builds" OFF)

set(ENIGMA_WORKBENCH_AVAILABLE FALSE)
if(ENIGMA_BUILD_WORKBENCH)
  find_package(Vulkan)
  find_package(glfw3 CONFIG)
  if(NOT TARGET glfw)
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
      pkg_check_modules(GLFW IMPORTED_TARGET glfw3)
      if(TARGET PkgConfig::GLFW)
        add_library(glfw ALIAS PkgConfig::GLFW)
      endif()
    endif()
  endif()
  find_package(Freetype)
  find_package(JPEG)
  find_package(ALSA)

  if(Vulkan_FOUND AND (TARGET glfw OR TARGET glfw3) AND Freetype_FOUND AND JPEG_FOUND)
    set(ENIGMA_WORKBENCH_AVAILABLE TRUE)
  else()
    message(STATUS "Graphics packages not found. Building EnigmaCore and EnigmaBombe.")
  endif()
endif()

if(ENIGMA_WORKBENCH_AVAILABLE)
  if(TARGET Vulkan::glslc)
    set(GLSLC_EXECUTABLE Vulkan::glslc)
  elseif(Vulkan_GLSLC_EXECUTABLE)
    set(GLSLC_EXECUTABLE "${Vulkan_GLSLC_EXECUTABLE}")
  else()
    find_program(GLSLC_EXECUTABLE glslc REQUIRED)
  endif()

  find_program(SPIRV_VAL_EXECUTABLE spirv-val)
  if(ENIGMA_REQUIRE_SHADER_VALIDATION AND NOT SPIRV_VAL_EXECUTABLE)
    message(FATAL_ERROR "Workbench shader validation requires spirv-val from SPIRV-Tools")
  endif()

  set(SHADER_SOURCES
    src/workbench/shaders/solid.vert
    src/workbench/shaders/solid.frag
    src/workbench/shaders/sampled.vert
    src/workbench/shaders/sampled.frag
  )

  set(SPV_OUTPUTS "")
  set(SPV_VALIDATION_COMMANDS "")
  foreach(SHADER ${SHADER_SOURCES})
    get_filename_component(SHADER_NAME ${SHADER} NAME)
    set(SPV_FILE "${CMAKE_CURRENT_BINARY_DIR}/shaders/${SHADER_NAME}.spv")
    add_custom_command(
      OUTPUT ${SPV_FILE}
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
      COMMAND ${GLSLC_EXECUTABLE} --target-env=vulkan1.3 ${CMAKE_CURRENT_SOURCE_DIR}/${SHADER} -o ${SPV_FILE}
      DEPENDS ${SHADER}
      VERBATIM
    )
    list(APPEND SPV_OUTPUTS ${SPV_FILE})
    if(SPIRV_VAL_EXECUTABLE)
      list(APPEND SPV_VALIDATION_COMMANDS
        COMMAND "${SPIRV_VAL_EXECUTABLE}" --target-env vulkan1.3 "${SPV_FILE}")
    endif()
  endforeach()

  add_custom_target(EnigmaShaders ALL DEPENDS ${SPV_OUTPUTS})
  if(SPIRV_VAL_EXECUTABLE)
    add_custom_target(EnigmaValidateShaders
      ${SPV_VALIDATION_COMMANDS}
      DEPENDS ${SPV_OUTPUTS}
      COMMENT "Validating Enigma shaders for Vulkan 1.3"
      VERBATIM
    )
    add_dependencies(EnigmaShaders EnigmaValidateShaders)
  endif()

  set(ENIGMA_SOURCES
    src/main.cpp
    src/workbench/Session.cpp
    src/workbench/SessionStorage.cpp
    src/workbench/Layout.cpp
    src/workbench/Input.cpp
    src/workbench/View.cpp
    src/workbench/FontAtlas.cpp
    src/workbench/ImageDecoder.cpp
    src/workbench/DrawCommand.cpp
    src/workbench/VulkanRenderer.cpp
    src/workbench/RuntimePaths.cpp
    src/workbench/AudioEngine.cpp
  )
  set_source_files_properties(src/workbench/RuntimePaths.cpp PROPERTIES
    COMPILE_DEFINITIONS "ENIGMA_INSTALL_RESOURCE_DIR=\"${ENIGMA_INSTALL_RESOURCE_DIR}\"")

  add_executable(Enigma ${ENIGMA_SOURCES})
  target_include_directories(Enigma PRIVATE src ${FREETYPE_INCLUDE_DIRS} ${JPEG_INCLUDE_DIR})
  target_link_libraries(Enigma PRIVATE EnigmaCore Vulkan::Vulkan glfw Freetype::Freetype JPEG::JPEG)
  if(ALSA_FOUND)
    target_compile_definitions(Enigma PRIVATE ENIGMA_HAS_ALSA=1)
    target_link_libraries(Enigma PRIVATE ALSA::ALSA)
  endif()
  enigma_set_warnings(Enigma)
  enigma_enable_sanitizers(Enigma)
  add_dependencies(Enigma EnigmaShaders)

  set(ENIGMA_ASSETS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Enigma-Imperial-War-Museum.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/enigma-mark.tga"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/workbench-enamel.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/workbench-keycap.tga"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/workbench-paper.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ATTRIBUTION.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/InstrumentSerif-Regular.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/InstrumentSerif-OFL.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Inter-Medium.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Inter-SemiBold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Inter-OFL.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/IBMPlexMono-Medium.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/IBMPlexMono-OFL.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Montserrat-OFL.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/JetBrainsMono-OFL.txt"
  )
  add_custom_target(EnigmaAssets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Enigma>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${ENIGMA_ASSETS} "$<TARGET_FILE_DIR:Enigma>/assets"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Enigma>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${SPV_OUTPUTS} "$<TARGET_FILE_DIR:Enigma>/shaders"
    DEPENDS ${ENIGMA_ASSETS} ${SPV_OUTPUTS}
    VERBATIM
  )
  add_dependencies(Enigma EnigmaAssets)

  install(TARGETS Enigma RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(FILES ${ENIGMA_ASSETS} DESTINATION "${ENIGMA_INSTALL_DATA_DIR}/assets")
  install(FILES ${SPV_OUTPUTS} DESTINATION "${ENIGMA_INSTALL_DATA_DIR}/shaders")
endif()

include(CTest)
if(BUILD_TESTING)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/Catch2/CMakeLists.txt")
    set(ENIGMA_CATCH2_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/Catch2")
    add_subdirectory(libs/Catch2 EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(
      Catch2
      URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.5.2.tar.gz
      URL_HASH SHA256=269543a49eb76f40b3f93ff231d4c24c27a7e16c90e47d2e45bcc564de470c6e
    )
    FetchContent_MakeAvailable(Catch2)
    set(ENIGMA_CATCH2_SOURCE_DIR "${catch2_SOURCE_DIR}")
  endif()

  if(ENIGMA_WORKBENCH_AVAILABLE)
    add_executable(EnigmaTests
      test/test_main.cpp
      src/workbench/Session.cpp
      src/workbench/Layout.cpp
      src/workbench/Input.cpp
      src/workbench/View.cpp
      src/workbench/FontAtlas.cpp
      src/workbench/ImageDecoder.cpp
      src/workbench/DrawCommand.cpp
      src/workbench/VulkanRenderer.cpp
      src/workbench/RuntimePaths.cpp
      src/workbench/AudioEngine.cpp
    )
    target_include_directories(EnigmaTests PRIVATE src ${FREETYPE_INCLUDE_DIRS} ${JPEG_INCLUDE_DIR})
    target_compile_definitions(EnigmaTests PRIVATE CATCH_CONFIG_NO_COUNTER)
    target_link_libraries(EnigmaTests PRIVATE EnigmaCore Catch2::Catch2WithMain Vulkan::Vulkan glfw Freetype::Freetype JPEG::JPEG)
    if(ALSA_FOUND)
      target_compile_definitions(EnigmaTests PRIVATE ENIGMA_HAS_ALSA=1)
      target_link_libraries(EnigmaTests PRIVATE ALSA::ALSA)
    endif()
    enigma_set_warnings(EnigmaTests)
    enigma_enable_sanitizers(EnigmaTests)
    add_dependencies(EnigmaTests EnigmaAssets EnigmaShaders)
  else()
    add_executable(EnigmaTests
      test/test_main.cpp
      src/workbench/Session.cpp
    )
    target_include_directories(EnigmaTests PRIVATE src)
    target_compile_definitions(EnigmaTests PRIVATE CATCH_CONFIG_NO_COUNTER ENIGMA_CORE_ONLY=1)
    target_link_libraries(EnigmaTests PRIVATE EnigmaCore Catch2::Catch2WithMain)
    enigma_set_warnings(EnigmaTests)
    enigma_enable_sanitizers(EnigmaTests)
  endif()

  target_sources(EnigmaTests PRIVATE
    src/workbench/SessionStorage.cpp
    test/session_storage_tests.cpp
  )
  include(${ENIGMA_CATCH2_SOURCE_DIR}/extras/Catch.cmake)
  catch_discover_tests(EnigmaTests)
endif()

include(cmake/Bombe.cmake)

install(FILES LICENSE NOTICE DESTINATION "${ENIGMA_INSTALL_DATA_DIR}")

set(CPACK_GENERATOR TGZ)
set(CPACK_PACKAGE_NAME Enigma)
if(NOT TARGET Enigma)
  set(CPACK_PACKAGE_NAME EnigmaBombe)
endif()
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" ENIGMA_PACKAGE_PLATFORM)
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${ENIGMA_PACKAGE_PLATFORM}")
set(CPACK_PACKAGE_CHECKSUM SHA256)
include(CPack)

find_package(Doxygen OPTIONAL_COMPONENTS dot)
if(DOXYGEN_FOUND)
  add_custom_target(docs
    COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Generating API documentation with Doxygen and Mermaid diagrams"
    VERBATIM
  )
endif()
