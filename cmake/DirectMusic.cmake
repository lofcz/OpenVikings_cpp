option(OV_ENABLE_DMUSIC "Synthesize original DirectMusic scores with dmusic and SDL3" ON)
if(NOT OV_ENABLE_DMUSIC)
    return()
endif()

enable_language(C)
include(FetchContent)
find_program(OV_PATCH_EXECUTABLE patch REQUIRED)
# Use the same revision and score fixes as tools/vcpkg/ports/dmusic.
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(DM_BUILD_STATIC ON)
set(DM_BUILD_EXAMPLES OFF)
set(DM_ENABLE_ASAN OFF)
FetchContent_Declare(dmusic
    URL https://codeload.github.com/GothicKit/dmusic/tar.gz/b73b270b94714b8ec8d9d0b2a9f3a5c445da52d1
    URL_HASH SHA256=ac91c0f16075f929ee2b636cafb20c909c6af706bd03241f5775d379ae3cd6c5
    PATCH_COMMAND "${OV_PATCH_EXECUTABLE}" -p1 -i "${CMAKE_CURRENT_LIST_DIR}/../tools/vcpkg/ports/dmusic/cultures-pattern-tracks.patch"
)
FetchContent_MakeAvailable(dmusic)
target_sources(ov_engine PRIVATE src/DMManager.cpp src/SDLMusicDriver.cpp)
target_compile_definitions(ov_engine PUBLIC OV_ENABLE_DMUSIC=1)
target_link_libraries(ov_engine PRIVATE dmusic)

set(OV_MUSIC_DIRECTORY "" CACHE PATH "Optional original DataX/DM directory containing SGT scores and DLS banks")
if(BUILD_TESTING AND OV_MUSIC_DIRECTORY)
    add_executable(music_test tests/Music.cpp)
    target_link_libraries(music_test PRIVATE ov_engine)
    add_test(NAME music COMMAND music_test "${OV_MUSIC_DIRECTORY}")
    set_tests_properties(music PROPERTIES TIMEOUT 20)
endif()
