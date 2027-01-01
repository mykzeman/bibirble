cmake_minimum_required(VERSION 3.16)

# Static vcpkg triplets (x64-windows-static, build.ps1's default) link
# wxWidgets, zlib and the MSVC runtime into the exe, so Bibirble.exe needs no
# DLLs and no Visual C++ Redistributable. Must match the triplet's static CRT.
if(VCPKG_TARGET_TRIPLET MATCHES "-static$")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# The version: bump it here (and BIBIRBLE_VERSION_LABEL) before tagging a
# release. The release tag must match: v0.5.0-alpha (see release.yml).
project(Bibirble VERSION 0.7.2)
set(BIBIRBLE_VERSION_LABEL "alpha")  # "alpha", "alphaview" (alpha preview), "beta", "rc1", or "" for a full release

set(BIBIRBLE_VERSION_NAME "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
if(PROJECT_VERSION_PATCH GREATER 0)
    string(APPEND BIBIRBLE_VERSION_NAME ".${PROJECT_VERSION_PATCH}")
endif()
set(BIBIRBLE_VERSION_TAG "v${PROJECT_VERSION}")
if(NOT BIBIRBLE_VERSION_LABEL STREQUAL "")
    string(APPEND BIBIRBLE_VERSION_NAME " ${BIBIRBLE_VERSION_LABEL}")
    string(APPEND BIBIRBLE_VERSION_TAG "-${BIBIRBLE_VERSION_LABEL}")
endif()
configure_file(src/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)
# release.yml checks the pushed tag against this.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/version_tag.txt" "${BIBIRBLE_VERSION_TAG}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Try common locations for wxWidgets on Windows before calling find_package.
# If you have WXWIN set in your environment or wxWidgets is installed to C:/wxWidgets,
# this helps CMake locate it.
if(NOT DEFINED wxWidgets_ROOT_DIR)
    if(DEFINED ENV{WXWIN})
        set(wxWidgets_ROOT_DIR $ENV{WXWIN})
    elseif(EXISTS "C:/wxWidgets")
        set(wxWidgets_ROOT_DIR "C:/wxWidgets")
    endif()
endif()

# Find wxWidgets (explicit COMPONENTS list). net: wxWebRequest, for the updater.
find_package(wxWidgets COMPONENTS net core base REQUIRED)
include(${wxWidgets_USE_FILE})

# Find nlohmann_json (for JSON parsing)
find_package(nlohmann_json REQUIRED)
# The Bible versions ship gzipped (bibles/*.json.gz); zlib unpacks them.
find_package(ZLIB REQUIRED)

# Source files
set(SOURCES
    src/main.cpp
    src/BibirbleWindow.cpp
    src/BibirbleWindow.h
    src/GameRow.cpp
    src/GameRow.h
    src/ChapterDialog.cpp
    src/ChapterDialog.h
    src/ColourGuideDialog.cpp
    src/ColourGuideDialog.h
    src/BibleData.cpp
    src/BibleData.h
    src/BibleVersions.h
    src/EmbeddedData.cpp
    src/EmbeddedData.h
    src/SeededRandom.cpp
    src/SeededRandom.h
    src/UsefulVerses.h
    src/ChristmasVerses.h
    src/LentVerses.h
    src/MichaelEvent.cpp
    src/MichaelEvent.h
    src/MichaelScreen.cpp
    src/MichaelScreen.h
    src/Theme.h
    src/AgeCheck.h
    src/AppVersion.cpp
    src/AppVersion.h
    src/Updater.cpp
    src/Updater.h
    src/GameState.cpp
    src/GameState.h
    src/GuessColor.h
    src/PersistenceManager.cpp
    src/PersistenceManager.h
    src/StartScreen.cpp
    src/StartScreen.h
    src/StoryMap.cpp
    src/StoryMap.h
    src/StoryProgress.cpp
    src/StoryProgress.h
    src/StoryMapScreen.cpp
    src/StoryMapScreen.h
    src/StoryWorldMap.cpp
    src/StoryWorldMap.h
    src/StoryScreen.cpp
    src/StoryScreen.h
    src/WordPuzzle.cpp
    src/WordPuzzle.h
    src/SettingsScreen.cpp
    src/SettingsScreen.h
    src/loading_dialog.h
    src/WrappingText.h
)

# Compile the Bible versions (bible_sections*.json), story_map.json and the app icon into the program (Bibirble.rc
# on Windows, .incbin on Linux) so the game ships as a single file.
if(WIN32)
    list(APPEND SOURCES Bibirble.rc)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The path goes in as literal text (not a -D macro, which would let
    # predefined macros like `linux` rewrite parts of it).
    set(BIBIRBLE_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/icons/bibirble.png")
    set(BIBIRBLE_STORY_FILE "${CMAKE_CURRENT_SOURCE_DIR}/story_map.json")
    set(BIBIRBLE_WORDS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/data/words.txt")
    # symbol prefix -> file: every Bible version (bibles/<id>.json.gz, built by
    # tools/sort.py) plus the other data files.
    set(BIBIRBLE_BLOBS "")
    set(BIBIRBLE_BIBLE_TABLE "")
    set(BIBIRBLE_BIBLE_ROWS "")
    file(GLOB BIBIRBLE_BIBLE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bibles/*.json.gz")
    foreach(bible IN LISTS BIBIRBLE_BIBLE_FILES)
        get_filename_component(bible_name "${bible}" NAME)
        string(REPLACE ".json.gz" "" bible_id "${bible_name}")
        list(APPEND BIBIRBLE_BLOBS "bible_${bible_id}|${bible}")
        string(APPEND BIBIRBLE_BIBLE_TABLE
            "extern \"C\" const char bibirble_bible_${bible_id}_start[];\n"
            "extern \"C\" const char bibirble_bible_${bible_id}_end[];\n")
        string(APPEND BIBIRBLE_BIBLE_ROWS
            "    {\"${bible_id}\", bibirble_bible_${bible_id}_start, bibirble_bible_${bible_id}_end},\n")
    endforeach()
    list(APPEND BIBIRBLE_BLOBS
        "icon|${BIBIRBLE_ICON_FILE}"
        "story|${BIBIRBLE_STORY_FILE}"
        "storyimg|${CMAKE_CURRENT_SOURCE_DIR}/data/story_map.png"
        "extras|${CMAKE_CURRENT_SOURCE_DIR}/data/chapter_extras.json"
        "words|${BIBIRBLE_WORDS_FILE}")
    set(BIBIRBLE_BLOB_CPP "${CMAKE_CURRENT_BINARY_DIR}/EmbeddedDataBlob.cpp")
    set(BIBIRBLE_BLOB_ASM "")
    set(BIBIRBLE_BLOB_FILES "")
    foreach(blob IN LISTS BIBIRBLE_BLOBS)
        string(REPLACE "|" ";" parts "${blob}")
        list(GET parts 0 name)
        list(GET parts 1 path)
        list(APPEND BIBIRBLE_BLOB_FILES "${path}")
        string(APPEND BIBIRBLE_BLOB_ASM
            "    \".global bibirble_${name}_start\\n\"\n"
            "    \".global bibirble_${name}_end\\n\"\n"
            "    \"bibirble_${name}_start:\\n\"\n"
            "    \".incbin \\\"${path}\\\"\\n\"\n"
            "    \"bibirble_${name}_end:\\n\"\n")
    endforeach()
    file(WRITE "${BIBIRBLE_BLOB_CPP}"
        "// Generated by CMakeLists.txt: embeds the Bible versions' verse files,\n"
        "// story_map.json, data/words.txt and the app icon\n"
        "// (see src/EmbeddedData.cpp).\n"
        "__asm__(\n"
        "    \".section .rodata\\n\"\n"
        "${BIBIRBLE_BLOB_ASM}"
        "    \".previous\\n\");\n"
        "\n"
        "// The embedded Bible versions, looked up by id in src/EmbeddedData.cpp.\n"
        "${BIBIRBLE_BIBLE_TABLE}"
        "struct EmbeddedBible { const char* id; const char* start; const char* end; };\n"
        "extern const EmbeddedBible kEmbeddedBibles[] = {\n"
        "${BIBIRBLE_BIBLE_ROWS}"
        "};\n"
        "extern const int kEmbeddedBibleCount = sizeof(kEmbeddedBibles) / sizeof(kEmbeddedBibles[0]);\n")
    set_source_files_properties("${BIBIRBLE_BLOB_CPP}" PROPERTIES
        OBJECT_DEPENDS "${BIBIRBLE_BLOB_FILES}")
    set_source_files_properties(src/EmbeddedData.cpp PROPERTIES
        COMPILE_DEFINITIONS "BIBIRBLE_HAS_INCBIN=1")
    list(APPEND SOURCES "${BIBIRBLE_BLOB_CPP}")
endif()

# Create executable
# WIN32: a windowed app on Windows (no console window); ignored elsewhere.
add_executable(Bibirble WIN32 ${SOURCES})

# Link libraries
target_include_directories(Bibirble PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(Bibirble ${wxWidgets_LIBRARIES} nlohmann_json::nlohmann_json ZLIB::ZLIB)
if(WIN32)
    # wxWebRequest's Windows backend (static builds don't bring it along).
    target_link_libraries(Bibirble winhttp)
endif()

# Story Mode logic tests (no wx needed): cmake --build build --target story_tests && ctest --test-dir build
enable_testing()
add_executable(story_tests
    tests/story_tests.cpp
    src/MichaelEvent.cpp
    src/BibleData.cpp
    src/GameState.cpp
    src/SeededRandom.cpp
    src/EmbeddedData.cpp
    src/StoryMap.cpp
    src/StoryProgress.cpp
    src/WordPuzzle.cpp
)
if(DEFINED BIBIRBLE_BLOB_CPP)
    target_sources(story_tests PRIVATE "${BIBIRBLE_BLOB_CPP}")  # EmbeddedData.cpp reads its symbols
endif()
target_include_directories(story_tests PRIVATE src)
target_compile_definitions(story_tests PRIVATE BIBIRBLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(story_tests nlohmann_json::nlohmann_json ZLIB::ZLIB)
add_test(NAME story_tests COMMAND story_tests)

# Updater logic tests (version numbers, picking a release; no wx or network).
add_executable(update_tests tests/update_tests.cpp src/AppVersion.cpp)
target_include_directories(update_tests PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(update_tests nlohmann_json::nlohmann_json)
add_test(NAME update_tests COMMAND update_tests)

# Set startup project on Windows
if(MSVC)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Bibirble)
endif()
