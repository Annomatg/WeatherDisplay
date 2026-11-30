cmake_minimum_required(VERSION 3.18)
project(WeatherPreview CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(FIRMWARE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(FIRMWARE_SRC ${FIRMWARE_ROOT}/src)
set(FIRMWARE_INCLUDE ${FIRMWARE_ROOT}/include)

# Prefer the Adafruit GFX copy PlatformIO already downloaded for the firmware build.
set(GFX_PIO_DIR "${FIRMWARE_ROOT}/.pio/libdeps/esp32-c3-devkitm-1/Adafruit GFX Library/src")

if(EXISTS "${GFX_PIO_DIR}/Adafruit_GFX.cpp")
  set(GFX_DIR "${GFX_PIO_DIR}")
else()
  include(FetchContent)
  FetchContent_Declare(
    adafruit_gfx
    GIT_REPOSITORY https://github.com/adafruit/Adafruit-GFX-Library.git
    GIT_TAG master
    SOURCE_SUBDIR none
  )
  FetchContent_MakeAvailable(adafruit_gfx)
  # Newer library versions keep the sources in src/
  if(EXISTS "${adafruit_gfx_SOURCE_DIR}/src/Adafruit_GFX.cpp")
    set(GFX_DIR "${adafruit_gfx_SOURCE_DIR}/src")
  else()
    set(GFX_DIR "${adafruit_gfx_SOURCE_DIR}")
  endif()
endif()

if(NOT EXISTS "${GFX_DIR}/Adafruit_GFX.cpp")
  message(FATAL_ERROR "Adafruit_GFX.cpp not found in: ${GFX_DIR}")
endif()
message(STATUS "Using Adafruit GFX from: ${GFX_DIR}")

add_executable(preview
  preview_main.cpp
  ${FIRMWARE_SRC}/weather_render.cpp
  ${FIRMWARE_SRC}/school_render.cpp
  ${FIRMWARE_SRC}/transit_render.cpp
  ${FIRMWARE_SRC}/gif_encoder.cpp
  ${FIRMWARE_SRC}/pixel_font.cpp
  ${FIRMWARE_SRC}/calendar_render.cpp
  ${FIRMWARE_SRC}/frost_render.cpp
  ${FIRMWARE_SRC}/frost_rule.cpp
  ${FIRMWARE_SRC}/dwd_render.cpp
  ${FIRMWARE_SRC}/dwd_format.cpp
  ${FIRMWARE_SRC}/fuel_render.cpp
  ${FIRMWARE_SRC}/fuel_format.cpp
  "${GFX_DIR}/Adafruit_GFX.cpp"
)

target_include_directories(preview PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/shim
  "${GFX_DIR}"
  ${FIRMWARE_SRC}
  ${FIRMWARE_INCLUDE}
)

target_compile_definitions(preview PRIVATE ARDUINO=100 PREVIEW_BUILD=1)