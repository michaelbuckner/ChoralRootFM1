# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.22)
project(ChoralRoot VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(gen "${CMAKE_CURRENT_SOURCE_DIR}/../build")
set(tc "${gen}/toolchain")
set(wabt "${tc}/wabt-1.0.42")
set(rt "${wabt}/share/wabt/wasm2c")
add_library(fm1 STATIC "${gen}/device.c" "${rt}/wasm-rt-impl.c" "${rt}/wasm-rt-mem-impl.c"
    "${rt}/wasm-rt-exceptions-impl.c" system.c)
target_include_directories(fm1 PUBLIC "${gen}" "${wabt}/include" "${rt}")
target_compile_definitions(fm1 PUBLIC WASM_RT_USE_MMAP=0 WASM_RT_STACK_DEPTH_COUNT=1 WASM_RT_INSTALL_SIGNAL_HANDLER=0)
target_compile_options(fm1 PRIVATE /bigobj /w)
add_subdirectory("${tc}/JUCE-4f43011b96eb0636104cb3e433894cda98243626" JUCE EXCLUDE_FROM_ALL)
juce_add_plugin(ChoralRoot
    COMPANY_NAME "ChoralRoot"
    BUNDLE_ID "org.choralroot.instrument"
    PLUGIN_MANUFACTURER_CODE ChRt
    PLUGIN_CODE CrF1
    FORMATS VST3
    PRODUCT_NAME "ChoralRoot"
    VST3_CATEGORIES Instrument Synth
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ChoralRoot PRIVATE Processor.cpp Editor.cpp)
target_compile_definitions(ChoralRoot PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ChoralRoot PRIVATE fm1 juce::juce_audio_processors)

juce_add_console_app(Probe PRODUCT_NAME "ChoralRoot Probe")
target_sources(Probe PRIVATE Probe.cpp)
target_compile_definitions(Probe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
target_link_libraries(Probe PRIVATE juce::juce_audio_processors)

juce_add_console_app(Preview PRODUCT_NAME "ChoralRoot Preview")
target_sources(Preview PRIVATE Preview.cpp)
target_include_directories(Preview PRIVATE "${tc}/JUCE-4f43011b96eb0636104cb3e433894cda98243626/modules")
target_compile_definitions(Preview PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(Preview PRIVATE ChoralRoot)
