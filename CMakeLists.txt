cmake_minimum_required(VERSION 3.22)

# Single source of truth for the version: VERSION (MAJOR.MINOR.PATCH).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DUALSONE_VERSION_STR)
string(STRIP "${DUALSONE_VERSION_STR}" DUALSONE_VERSION_STR)

# macOS release builds: -DDUALSONE_UNIVERSAL=ON builds arm64 + x86_64. Otherwise CMAKE_OSX_ARCHITECTURES is left
# to the user (empty: this machine's architecture, so Intel Macs build x86_64). Switching universal off again
# restores what was set before it, instead of staying universal in the cache.
option(DUALSONE_UNIVERSAL "Build arm64 + x86_64 on macOS" OFF)
if(APPLE AND DUALSONE_UNIVERSAL)
    if(NOT DEFINED DUALSONE_ARCHS_BEFORE_UNIVERSAL)
        set(DUALSONE_ARCHS_BEFORE_UNIVERSAL "${CMAKE_OSX_ARCHITECTURES}" CACHE INTERNAL "")
    endif()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS (empty: this machine's)" FORCE)
elseif(APPLE AND DEFINED DUALSONE_ARCHS_BEFORE_UNIVERSAL)
    set(CMAKE_OSX_ARCHITECTURES "${DUALSONE_ARCHS_BEFORE_UNIVERSAL}" CACHE STRING "Build architectures for macOS (empty: this machine's)" FORCE)
    unset(DUALSONE_ARCHS_BEFORE_UNIVERSAL CACHE)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")

project(DualLoudnessComp VERSION ${DUALSONE_VERSION_STR})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# A sibling checkout is only trusted when it sits on the pinned revision: warn when it does not.
function(dualsone_check_pin name dir rev)
    execute_process(COMMAND git -C "${dir}" rev-parse HEAD OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND git -C "${dir}" rev-parse "${rev}^{commit}" OUTPUT_VARIABLE pin OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT head OR NOT head STREQUAL pin)
        message(WARNING "${name} at ${dir} is not at the pinned revision ${rev} (HEAD ${head})")
    endif()
endfunction()

# JUCE and GoodLookinUI are not vendored. Local builds use the sibling checkouts below; when they are not
# there (CI), the same pinned revisions are fetched.
set(JUCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../HarmonicCompressor/JUCE" CACHE PATH "JUCE checkout")
if(EXISTS "${JUCE_ROOT}/CMakeLists.txt")
    dualsone_check_pin(JUCE "${JUCE_ROOT}" 8.0.15)
    add_subdirectory("${JUCE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/juce")
else()
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
    set(JUCE_ROOT "${juce_SOURCE_DIR}" CACHE PATH "JUCE checkout" FORCE)
endif()

set(GOODLOOKINUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../HybridEQ/third_party/GoodLookinUI" CACHE PATH "GoodLookinUI toolkit location")
if(EXISTS "${GOODLOOKINUI_ROOT}/CMakeLists.txt")
    dualsone_check_pin(GoodLookinUI "${GOODLOOKINUI_ROOT}" 54ad7984b63daf4008ddc9844cb7c21f0238005a)
    add_subdirectory("${GOODLOOKINUI_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/goodlookinui")
else()
    FetchContent_Declare(goodlookinui GIT_REPOSITORY https://github.com/MistaMin/GoodLookinUI.git
                         GIT_TAG 54ad7984b63daf4008ddc9844cb7c21f0238005a)
    FetchContent_MakeAvailable(goodlookinui)
    set(GOODLOOKINUI_ROOT "${goodlookinui_SOURCE_DIR}" CACHE PATH "GoodLookinUI toolkit location" FORCE)
endif()
set_target_properties(goodlookinui goodlookinui_juce PROPERTIES SYSTEM TRUE)   # toolkit headers: not ours to warn about

# The knob design (style, colour, label, position) is a GoodLookinUI CSV, embedded at build time.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Designs/DualLoudnessComp.csv")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Designs/DualLoudnessComp.csv" DLC_DESIGN_TEXT)
configure_file(Designs/EmbeddedDesign.h.in generated/EmbeddedDesign.h @ONLY)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
# VST3, LV2 and Standalone everywhere, AU on macOS, CLAP through clap-juce-extensions. AAX is built when the
# AAX SDK is present beside the repo (never distributed or committed).
set(DUALSONE_FORMATS VST3 LV2 Standalone)
if(APPLE)
    list(APPEND DUALSONE_FORMATS AU)
endif()
set(DUALSONE_AAX_SDK "${CMAKE_CURRENT_SOURCE_DIR}/../aax-sdk-2-8-1" CACHE PATH "Optional AAX SDK location")
option(DUALSONE_BUILD_AAX "Build the AAX format when the SDK is available" ON)
if(DUALSONE_BUILD_AAX AND (APPLE OR WIN32) AND EXISTS "${DUALSONE_AAX_SDK}/Interfaces/AAX.h")
    juce_set_aax_sdk_path("${DUALSONE_AAX_SDK}")
    list(APPEND DUALSONE_FORMATS AAX)
else()
    message(STATUS "AAX SDK not used")
endif()
message(STATUS "DualSone formats: ${DUALSONE_FORMATS}")

juce_add_plugin(DualLoudnessComp
    FORMATS ${DUALSONE_FORMATS}
    PLUGIN_MANUFACTURER_CODE OpGr
    PLUGIN_CODE Dsne
    PRODUCT_NAME "DualSone"
    COMPANY_NAME "OpenGrid"
    BUNDLE_ID com.opengrid.dualsone
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/dualsone-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/dualsone-icon.png"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES "Fx Dynamics"
    AU_MAIN_TYPE kAudioUnitType_Effect
    AAX_CATEGORY AAX_ePlugInCategory_Dynamics
    LV2URI "urn:opengrid:dualsone")

option(DUALSONE_BUILD_CLAP "Build the CLAP plugin" ON)
if(DUALSONE_BUILD_CLAP)
    set(DUALSONE_CLAP_EXT_SOURCE "" CACHE PATH "Use an existing clap-juce-extensions checkout")
    if(DUALSONE_CLAP_EXT_SOURCE)
        set(FETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS "${DUALSONE_CLAP_EXT_SOURCE}")
    endif()
    FetchContent_Declare(
        clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        # Pinned commit on main (the last tag predates JUCE 8); same as the other OpenGrid plugins.
        GIT_TAG        55525c9858d4b25687be7759a5e0f70eccef218e
        GIT_SUBMODULES_RECURSE TRUE
    )
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET DualLoudnessComp
        CLAP_ID "com.opengrid.dualsone"
        CLAP_FEATURES audio-effect compressor stereo
        CLAP_MANUAL_URL ""
        CLAP_SUPPORT_URL "")
endif()

juce_generate_juce_header(DualLoudnessComp)

target_sources(DualLoudnessComp PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(DualLoudnessComp PRIVATE Source "${CMAKE_CURRENT_BINARY_DIR}/generated")

target_compile_definitions(DualLoudnessComp PUBLIC
    GOODLOOKINUI_ENABLE_EDITOR=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(DualLoudnessComp
    PRIVATE
        goodlookinui_juce
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline render tool (same core, BS.1770 statistics, gain traces)
# ---------------------------------------------------------------------------
juce_add_console_app(dlc_render PRODUCT_NAME "dlc_render")
juce_generate_juce_header(dlc_render)
target_sources(dlc_render PRIVATE tools/Render.cpp)
target_include_directories(dlc_render PRIVATE Source)
target_compile_definitions(dlc_render PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(dlc_render
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Core tests (no JUCE)
# ---------------------------------------------------------------------------
enable_testing()
add_executable(dlc_core_tests tests/CoreTests.cpp)
target_include_directories(dlc_core_tests PRIVATE Source)
target_compile_options(dlc_core_tests PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/W4,-Wall -Wextra>)
add_test(NAME core COMMAND dlc_core_tests)

# Plugin tests: the real processor and editor sources in a console app (auval and hosts cover the built bundles)
juce_add_console_app(dlc_plugin_tests PRODUCT_NAME "dlc_plugin_tests")
juce_generate_juce_header(dlc_plugin_tests)
target_sources(dlc_plugin_tests PRIVATE tests/PluginTests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(dlc_plugin_tests PRIVATE Source "${CMAKE_CURRENT_BINARY_DIR}/generated")
# JUCE_MODAL_LOOPS_PERMITTED: the tests run the message loop (runDispatchLoopUntil) so the editor's timer runs as in a host.
target_compile_definitions(dlc_plugin_tests PRIVATE GOODLOOKINUI_ENABLE_EDITOR=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DualSone"
    JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(dlc_plugin_tests
    PRIVATE
        goodlookinui_juce
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME plugin COMMAND dlc_plugin_tests)

# Offline tools (render, license collection, manual, report), in a temporary folder.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_test(NAME tools COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools_tests.py $<TARGET_FILE:dlc_render>)
endif()

# Benchmark harness for bench_matrix.py (the processor as hosts run it).
juce_add_console_app(dlc_bench PRODUCT_NAME "dlc_bench")
juce_generate_juce_header(dlc_bench)
target_sources(dlc_bench PRIVATE tools/Bench.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(dlc_bench PRIVATE Source "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(dlc_bench PRIVATE GOODLOOKINUI_ENABLE_EDITOR=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DualSone")
target_link_libraries(dlc_bench
    PRIVATE
        goodlookinui_juce
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
