cmake_minimum_required(VERSION 3.7)
project(Filters)

include(filters.cmake)

add_definitions(-fpic)

SET(LUNASVG_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/dec_lunasvg.c
        ${CMAKE_CURRENT_SOURCE_DIR}/svg_render.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/page_fonts.c
        ${CMAKE_CURRENT_SOURCE_DIR}/svg_stubs.c
)

# lunasvg (with plutovg), and the runtime the module brings with it: plutovg
# uses setjmp, for which the solvers export nothing. With WebAssembly
# exceptions and these archives, it stays inside the module.
#
# That C++ library must not mix with the solver's: -Bsymbolic keeps the module's
# data to itself, and the archives and include/__config_site name the library
# std::_BV instead of std::__2, so that no function of the solver's answers for
# one of them.
SET(LUNASVG_LIBS
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/liblunasvg.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libc++-legacyexcept.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libc++abi-legacyexcept.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libunwind-legacyexcept.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libruntime.a
)

SET(LUNASVG_INC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/lunasvg
)

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/svg_render.cpp
        PROPERTIES COMPILE_FLAGS "-std=c++17 -O2 -fwasm-exceptions -DLUNASVG_BUILD_STATIC -DPLUTOVG_BUILD_STATIC -sUSE_ZLIB=1")
# without this, the compiler sees fmodf() written in terms of fmod() and turns
# it into a call to fmodf(): to itself, until the stack runs out
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/svg_stubs.c PROPERTIES COMPILE_FLAGS "-fno-builtin")
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/page_fonts.c PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fonts/sans.ttf")

add_filter(lunasvg
        "${LUNASVG_SRC}"
        "${LUNASVG_LIBS}"
        []
        ""
        "${LUNASVG_INC}"
        "-fwasm-exceptions -s SUPPORT_LONGJMP=wasm -s USE_ZLIB=1 -Wl,-Bsymbolic"
        "1")
