cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(Music VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---- JUCE: third_party/JUCE (offline) or FetchContent (pinned tag) ----
set(MUSIC_JUCE_TAG "8.0.17-security")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${MUSIC_JUCE_TAG}
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- Plugin ----
juce_add_plugin(Music
    COMPANY_NAME "DSK Music"
    COMPANY_WEBSITE "https://dskmusic.com"
    PRODUCT_NAME "Music by DSK"
    BUNDLE_ID com.dskmusic.music
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/branding/music-icon-small.png"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/branding/music-icon.png"   # regenerate: MusicTool icon branding
    PLUGIN_MANUFACTURER_CODE Dskm
    PLUGIN_CODE Mbdk
    FORMATS VST3 AU Standalone   # AU only built on macOS
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE    # an AU instrument (aumu) must accept MIDI for auval; Music by DSK ignores it
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ---- Shared code (plugin + tool/tests compile the same sources) ----
file(GLOB_RECURSE MUSIC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")
list(FILTER MUSIC_SOURCES EXCLUDE REGEX ".*/src/PluginEntry\\.cpp$")

file(GLOB MUSIC_RESOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/*")
if(MUSIC_RESOURCES)
    juce_add_binary_data(MusicData SOURCES ${MUSIC_RESOURCES})
endif()

add_library(MusicShared INTERFACE)
target_sources(MusicShared INTERFACE ${MUSIC_SOURCES})
target_include_directories(MusicShared INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(MusicShared INTERFACE
    MUSIC_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_USE_FLAC=1
    JUCE_SILENCE_XCODE_15_LINKER_WARNING=1)
target_link_libraries(MusicShared INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_cryptography
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
if(TARGET MusicData)
    target_link_libraries(MusicShared INTERFACE MusicData)
endif()
if(MSVC)
    target_compile_options(MusicShared INTERFACE /bigobj /utf-8)
endif()

target_sources(Music PRIVATE src/PluginEntry.cpp)
# Windows: the generated .rc embeds icon.ico, but Ninja does not track it -> rebuild the resources when the icon changes
if(WIN32)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/Music_artefacts/JuceLibraryCode/Music_resources.rc"
        PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Music_artefacts/JuceLibraryCode/icon.ico")
endif()
target_link_libraries(Music PRIVATE MusicShared)

# ---- Tool: unit tests, icon and screenshots ----
juce_add_console_app(MusicTool PRODUCT_NAME "MusicTool")
file(GLOB MUSIC_TOOL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.h")
target_sources(MusicTool PRIVATE ${MUSIC_TOOL_SOURCES})
target_include_directories(MusicTool PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
target_link_libraries(MusicTool PRIVATE MusicShared)

enable_testing()
add_test(NAME music_unit COMMAND MusicTool test)
