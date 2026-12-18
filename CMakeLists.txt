cmake_minimum_required(VERSION 3.22)
project(Calibrador VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_DIR_LOCAL "" CACHE PATH "Carpeta con JUCE ya descargado (opcional)")
if(JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                            GIT_TAG 70ab2dbca5af5768dea1c1c2de71cff9f74e7c85)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(Calibrador
  PRODUCT_NAME "Calibrador"
  COMPANY_NAME "Calibrador"
  PLUGIN_MANUFACTURER_CODE Cali
  PLUGIN_CODE Hpc1
  FORMATS VST3
  VST3_CATEGORIES Fx Tools
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Calibrador PRIVATE Plugin.cpp Editor.cpp)
target_compile_definitions(Calibrador PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Calibrador
  PRIVATE juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

enable_testing()
add_executable(dsp_test dsp_test.cpp)
add_test(NAME dsp COMMAND dsp_test)

if(MSVC)
  target_compile_options(Calibrador PUBLIC /utf-8)
  target_compile_options(dsp_test PRIVATE /utf-8)
endif()
