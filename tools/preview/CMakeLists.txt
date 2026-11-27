cmake_minimum_required(VERSION 3.18)
project(WeatherPreview CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# SOURCE_SUBDIR points to a non-existing folder so CMake only downloads the repo.
FetchContent_Declare(
  adafruit_gfx
  GIT_REPOSITORY https://github.com/adafruit/Adafruit-GFX-Library.git
  GIT_TAG master
  SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(adafruit_gfx)

set(FIRMWARE_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_executable(preview
  preview_main.cpp
  ${FIRMWARE_SRC}/weather_render.cpp
  ${FIRMWARE_SRC}/gif_encoder.cpp
  ${adafruit_gfx_SOURCE_DIR}/Adafruit_GFX.cpp
)

target_include_directories(preview PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/shim
  ${adafruit_gfx_SOURCE_DIR}
  ${FIRMWARE_SRC}
)

target_compile_definitions(preview PRIVATE ARDUINO=100 PREVIEW_BUILD=1)