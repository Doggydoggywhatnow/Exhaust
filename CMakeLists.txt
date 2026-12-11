cmake_minimum_required(VERSION 3.20)
project(exhaust VERSION 0.0.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC) # the macOS trash call (src/platform/trash_mac.m, under 150 lines)
endif()


# ---- Vendored dependencies (third_party/, see third_party/VERSIONS.md) ----
# SDL3: static, only what Exhaust uses. Audio stays for lib-Peep output (6c-ii).
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/SDL EXCLUDE_FROM_ALL)

# FreeType: no optional libraries (zlib, bzip2, png, harfbuzz, brotli).
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(third_party/freetype EXCLUDE_FROM_ALL)

# Exhaust's own code: C11, no extensions, hardening and warnings. Set after the
# vendored libraries so their own build settings are left alone.
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
# zlib and libpng (FreeType needs libpng to read color emoji bitmaps), built
# from third_party/ with their own warnings left alone.
add_library(zlib_static STATIC
  third_party/zlib/adler32.c third_party/zlib/crc32.c third_party/zlib/deflate.c third_party/zlib/infback.c
  third_party/zlib/inffast.c third_party/zlib/inflate.c third_party/zlib/inftrees.c third_party/zlib/trees.c
  third_party/zlib/zutil.c)
target_include_directories(zlib_static PUBLIC third_party/zlib)
target_compile_definitions(zlib_static PRIVATE _LARGEFILE64_SOURCE=1)
if(NOT MSVC)
  target_compile_options(zlib_static PRIVATE -w)
else()
  target_compile_definitions(zlib_static PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
endif()
add_library(png_static STATIC
  third_party/libpng/png.c third_party/libpng/pngerror.c third_party/libpng/pngget.c third_party/libpng/pngmem.c
  third_party/libpng/pngpread.c third_party/libpng/pngread.c third_party/libpng/pngrio.c
  third_party/libpng/pngrtran.c third_party/libpng/pngrutil.c third_party/libpng/pngset.c
  third_party/libpng/pngtrans.c third_party/libpng/pngwio.c third_party/libpng/pngwrite.c
  third_party/libpng/pngwtran.c third_party/libpng/pngwutil.c)
target_include_directories(png_static PUBLIC third_party/libpng)
# No SIMD filter code: the portable C paths are used on every CPU.
target_compile_definitions(png_static PRIVATE PNG_ARM_NEON_OPT=0 PNG_INTEL_SSE_OPT=0 PNG_MIPS_MSA_OPT=0
  PNG_POWERPC_VSX_OPT=0 PNG_LOONGARCH_LSX_OPT=0)
target_link_libraries(png_static PUBLIC zlib_static)
if(NOT MSVC)
  target_compile_options(png_static PRIVATE -w)
else()
  target_compile_definitions(png_static PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# FreeType reads PNG-compressed bitmaps (CBDT, sbix) through libpng.
target_compile_definitions(freetype PRIVATE FT_CONFIG_OPTION_USE_PNG)
target_link_libraries(freetype PRIVATE $<BUILD_INTERFACE:png_static>)

# HarfBuzz: the single-file build, OpenType shaping with FreeType table access.
add_library(harfbuzz STATIC third_party/harfbuzz/src/harfbuzz-world.cc)
target_include_directories(harfbuzz PUBLIC third_party/harfbuzz/src)
target_compile_definitions(harfbuzz PRIVATE HB_HAS_FREETYPE=1 HB_HAS_SUBSET=1 HAVE_FREETYPE=1 HAVE_FT_GET_VAR_BLEND_COORDINATES=1
  HAVE_FT_SET_VAR_BLEND_COORDINATES=1 HAVE_FT_DONE_MM_VAR=1 HAVE_FT_GET_TRANSFORM=1 HB_NO_PRAGMA_GCC_DIAGNOSTIC)
target_link_libraries(harfbuzz PUBLIC freetype)
set_target_properties(harfbuzz PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(NOT MSVC)
  target_compile_options(harfbuzz PRIVATE -fno-exceptions -fno-rtti -w)
else()
  target_compile_options(harfbuzz PRIVATE /utf-8 /bigobj /wd4244 /wd4267 /wd4996)   # /bigobj: harfbuzz-world.cc is one object with the core, hb-ft and the subsetter (CI run 45165903473, error C1128)
endif()

# SheenBidi: Unicode bidirectional algorithm, single-file (unity) build.
add_library(sheenbidi STATIC third_party/SheenBidi/Source/SheenBidi.c)
target_include_directories(sheenbidi PUBLIC third_party/SheenBidi/Headers PRIVATE third_party/SheenBidi/Source)
target_compile_definitions(sheenbidi PRIVATE SB_CONFIG_UNITY)
if(NOT MSVC)
  target_compile_options(sheenbidi PRIVATE -w)
else()
  target_compile_options(sheenbidi PRIVATE /utf-8 /wd4244 /wd4267 /wd4996)
endif()

if(NOT MSVC)
  add_compile_options(-Wall -Wextra -fstack-protector-strong
    $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>)
else()
  # MSVC flags the standard C library (fopen, getenv, fscanf) as "unsafe"; the
  # portable C calls are intended, so the deprecation noise is switched off.
  add_compile_options(/W3 /GS)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

configure_file(include/exhaust_version.h.in include/exhaust_version.h)

# ---- AccessKit: the screen reader bridge (Rust, built offline from third_party) ----
# The only Rust in Exhaust. cargo builds a static library from the vendored crates
# (third_party/accesskit-c/vendor, see tools/vendor_a11y.sh); no network is used.
# -DEXHAUST_A11Y=OFF skips it for a build on a machine without cargo; the program
# then has no accessibility tree, so the official builds always have it on.
option(EXHAUST_A11Y "Build the AccessKit screen reader bridge (needs cargo)" ON)
if(EXHAUST_A11Y)
  find_program(CARGO cargo)
  if(NOT CARGO)
    message(FATAL_ERROR "cargo was not found. Install Rust (https://rustup.rs) or configure with -DEXHAUST_A11Y=OFF.")
  endif()
  set(ACCESSKIT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/accesskit-c)
  set(ACCESSKIT_TARGET_DIR ${CMAKE_CURRENT_BINARY_DIR}/accesskit-target)
  if(MSVC)
    set(ACCESSKIT_LIB ${ACCESSKIT_TARGET_DIR}/release/accesskit.lib)
  else()
    set(ACCESSKIT_LIB ${ACCESSKIT_TARGET_DIR}/release/libaccesskit.a)
  endif()
  file(GLOB_RECURSE ACCESSKIT_SOURCES ${ACCESSKIT_DIR}/src/*.rs)
  add_custom_command(OUTPUT ${ACCESSKIT_LIB}
    COMMAND ${CMAKE_COMMAND} -E env CARGO_TARGET_DIR=${ACCESSKIT_TARGET_DIR} MAKEFLAGS=
            CARGO_PROFILE_RELEASE_DEBUG=false   # accesskit-c's own profile keeps debug info: it would bloat the program
            ${CARGO} build --release --offline --locked
    WORKING_DIRECTORY ${ACCESSKIT_DIR}   # so cargo finds .cargo/config.toml (the vendored sources)
    DEPENDS ${ACCESSKIT_DIR}/Cargo.toml ${ACCESSKIT_DIR}/Cargo.lock ${ACCESSKIT_SOURCES}
    COMMENT "Building AccessKit with cargo (offline)")
  add_custom_target(accesskit_build DEPENDS ${ACCESSKIT_LIB})
  add_library(accesskit STATIC IMPORTED GLOBAL)
  set_target_properties(accesskit PROPERTIES IMPORTED_LOCATION ${ACCESSKIT_LIB}
    INTERFACE_INCLUDE_DIRECTORIES ${ACCESSKIT_DIR}/include)
  add_dependencies(accesskit accesskit_build)
  # system libraries the Rust code needs (from `cargo rustc -- --print native-static-libs`)
  if(WIN32)
    set_property(TARGET accesskit PROPERTY INTERFACE_LINK_LIBRARIES kernel32 ntdll userenv ws2_32 dbghelp synchronization)
  elseif(APPLE)
    set_property(TARGET accesskit PROPERTY INTERFACE_LINK_LIBRARIES "-framework AppKit" "-framework Foundation" objc m)
  else()
    set_property(TARGET accesskit PROPERTY INTERFACE_LINK_LIBRARIES pthread m dl rt util)
  endif()
endif()

# ---- Built-in fonts, embedded as C arrays by tools/embed.c ----
add_executable(embed tools/embed.c)
set(FONT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts)
set(FONTS_C ${CMAKE_CURRENT_BINARY_DIR}/fonts_embedded.c)
set(FONT_FILES
  ex_font_ui_regular          ${FONT_DIR}/atkinson-hyperlegible/AtkinsonHyperlegible-Regular.ttf
  ex_font_ui_bold             ${FONT_DIR}/atkinson-hyperlegible/AtkinsonHyperlegible-Bold.ttf
  ex_font_ui_italic           ${FONT_DIR}/atkinson-hyperlegible/AtkinsonHyperlegible-Italic.ttf
  ex_font_ui_bold_italic      ${FONT_DIR}/atkinson-hyperlegible/AtkinsonHyperlegible-BoldItalic.ttf
  ex_font_mono_regular        ${FONT_DIR}/atkinson-hyperlegible-mono/AtkinsonHyperlegibleMono-Regular.ttf
  ex_font_mono_bold           ${FONT_DIR}/atkinson-hyperlegible-mono/AtkinsonHyperlegibleMono-Bold.ttf
  ex_font_mono_italic         ${FONT_DIR}/atkinson-hyperlegible-mono/AtkinsonHyperlegibleMono-Italic.ttf
  ex_font_mono_bold_italic    ${FONT_DIR}/atkinson-hyperlegible-mono/AtkinsonHyperlegibleMono-BoldItalic.ttf
  ex_font_math                ${FONT_DIR}/stix-two-math/STIXTwoMath-Regular.otf)
set(FONT_DEPS "")
foreach(item IN LISTS FONT_FILES)
  if(item MATCHES "\\.(ttf|otf)$")
    list(APPEND FONT_DEPS ${item})
  endif()
endforeach()
add_custom_command(OUTPUT ${FONTS_C}
  COMMAND embed ${FONTS_C} ${FONT_FILES}
  DEPENDS embed ${FONT_DEPS}
  COMMENT "Embedding built-in fonts")

set(THEME_C ${CMAKE_CURRENT_BINARY_DIR}/themes_embedded.c)
set(THEME_DIR ${CMAKE_CURRENT_SOURCE_DIR}/data/themes)
add_custom_command(OUTPUT ${THEME_C}
  COMMAND embed ${THEME_C}
    ex_theme_dark ${THEME_DIR}/exhaust-dark.theme ex_theme_light ${THEME_DIR}/exhaust-light.theme
    ex_theme_hc_dark ${THEME_DIR}/exhaust-hc-dark.theme ex_theme_hc_light ${THEME_DIR}/exhaust-hc-light.theme
  DEPENDS embed ${THEME_DIR}/exhaust-dark.theme ${THEME_DIR}/exhaust-light.theme
    ${THEME_DIR}/exhaust-hc-dark.theme ${THEME_DIR}/exhaust-hc-light.theme
  COMMENT "Embedding built-in themes")

# The icons: SVG files in data/icons/, embedded as C arrays (the names are those of ICON_LIST in src/ui/icons.c) and drawn by nanosvg.
set(ICON_NAMES files search bookmark backlinks links tags properties file_properties outline footnotes new_note new_folder sort expand more palette graph canvas theme
  sidebar_left sidebar_right mode trash copy external move clipboard chevron_right chevron_down gear wand arrow_left arrow_right book play pause volume)
set(ICONS_C ${CMAKE_CURRENT_BINARY_DIR}/icons_embedded.c)
set(ICON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/data/icons)
set(ICON_ARGS "")
set(ICON_DEPS "")
foreach(n IN LISTS ICON_NAMES)
  list(APPEND ICON_ARGS ex_icon_svg_${n} ${ICON_DIR}/${n}.svg)
  list(APPEND ICON_DEPS ${ICON_DIR}/${n}.svg)
endforeach()
add_custom_command(OUTPUT ${ICONS_C}
  COMMAND embed ${ICONS_C} ${ICON_ARGS}
  DEPENDS embed ${ICON_DEPS}
  COMMENT "Embedding the SVG icons")

# ---- Libraries ----
add_library(exhaust_core STATIC src/version.c)
target_include_directories(exhaust_core PUBLIC include ${CMAKE_CURRENT_BINARY_DIR}/include)

add_library(exhaust_buffer STATIC src/buffer/buffer.c src/buffer/doc.c src/buffer/journal.c src/util/worker.c src/util/sha256.c)
target_include_directories(exhaust_buffer PUBLIC include)
target_link_libraries(exhaust_buffer PUBLIC SDL3::SDL3-static)

add_library(exhaust_templates STATIC src/notes/templates.c)
target_include_directories(exhaust_templates PUBLIC include)
target_link_libraries(exhaust_templates PUBLIC exhaust_datefmt exhaust_vault exhaust_platform)

add_library(exhaust_notes STATIC src/notes/note_codec.c src/notes/diff.c src/notes/watcher.c src/notes/journal_writer.c src/notes/history.c src/notes/notes.c)
target_include_directories(exhaust_notes PUBLIC include)
target_link_libraries(exhaust_notes PUBLIC exhaust_vault exhaust_buffer exhaust_platform)

add_library(exhaust_ini STATIC src/util/ini.c)
target_include_directories(exhaust_ini PUBLIC include)

add_library(exhaust_workspace STATIC src/workspace/workspace.c src/workspace/session.c src/workspace/layouts.c)
target_include_directories(exhaust_workspace PUBLIC include)
target_link_libraries(exhaust_workspace PUBLIC exhaust_ini exhaust_vault exhaust_buffer exhaust_platform SDL3::SDL3-static)

# ---- Settings: the table of known keys is generated from docs/formats.md ----
add_executable(gen_tables tools/gen_tables.c)
add_executable(gen_vault tools/gen_vault.c)
target_link_libraries(gen_vault PRIVATE exhaust_platform)
set(SETTINGS_SCHEMA_C ${CMAKE_CURRENT_BINARY_DIR}/settings_schema.c)
set(COMMAND_TABLE_C ${CMAKE_CURRENT_BINARY_DIR}/command_table.c)
add_custom_command(
  OUTPUT ${SETTINGS_SCHEMA_C} ${COMMAND_TABLE_C}
  COMMAND gen_tables ${CMAKE_CURRENT_SOURCE_DIR}/docs/formats.md ${SETTINGS_SCHEMA_C} ${COMMAND_TABLE_C}
  DEPENDS gen_tables ${CMAKE_CURRENT_SOURCE_DIR}/docs/formats.md
  COMMENT "Generating the settings and command tables from docs/formats.md")
add_library(exhaust_settings STATIC src/settings/slash.c src/settings/settings.c src/settings/hotkeys.c src/settings/shell.c src/settings/registry.c src/settings/apply.c ${SETTINGS_SCHEMA_C} ${COMMAND_TABLE_C})
target_include_directories(exhaust_settings PUBLIC include)
target_link_libraries(exhaust_settings PUBLIC exhaust_workspace exhaust_buffer exhaust_platform exhaust_unicode SDL3::SDL3-static)

add_library(exhaust_vault STATIC src/vault/vault.c src/vault/registry.c src/vault/manager.c)
target_include_directories(exhaust_vault PUBLIC include)
target_link_libraries(exhaust_vault PUBLIC exhaust_platform exhaust_buffer exhaust_ini)

add_library(exhaust_platform STATIC src/platform/paths.c src/platform/input.c src/platform/files.c src/platform/cputime.c src/platform/integration.c src/platform/watch_native.c)
target_include_directories(exhaust_platform PUBLIC include)
target_link_libraries(exhaust_platform PUBLIC SDL3::SDL3-static)
if(APPLE)
  target_sources(exhaust_platform PRIVATE src/platform/trash_mac.m)
  target_link_libraries(exhaust_platform PUBLIC "-framework Foundation" "-framework CoreServices")
elseif(WIN32)
  target_link_libraries(exhaust_platform PUBLIC shell32 advapi32)
endif()

# The Markdown tokenizer and the HTML subset: only the UTF-8 helpers, so the fuzz targets can link just these.
# PCRE2 (BSD): 8-bit, UTF and Unicode properties, no JIT. Used for find and replace and, later, for search.
add_library(pcre2_8 STATIC
  third_party/pcre2/pcre2_auto_possess.c third_party/pcre2/pcre2_chartables.c third_party/pcre2/pcre2_chkdint.c
  third_party/pcre2/pcre2_compile.c third_party/pcre2/pcre2_config.c third_party/pcre2/pcre2_context.c
  third_party/pcre2/pcre2_convert.c third_party/pcre2/pcre2_dfa_match.c third_party/pcre2/pcre2_error.c
  third_party/pcre2/pcre2_extuni.c third_party/pcre2/pcre2_find_bracket.c third_party/pcre2/pcre2_maketables.c
  third_party/pcre2/pcre2_match.c third_party/pcre2/pcre2_match_data.c third_party/pcre2/pcre2_newline.c
  third_party/pcre2/pcre2_ord2utf.c third_party/pcre2/pcre2_pattern_info.c third_party/pcre2/pcre2_script_run.c
  third_party/pcre2/pcre2_serialize.c third_party/pcre2/pcre2_string_utils.c third_party/pcre2/pcre2_study.c
  third_party/pcre2/pcre2_substitute.c third_party/pcre2/pcre2_substring.c third_party/pcre2/pcre2_tables.c
  third_party/pcre2/pcre2_ucd.c third_party/pcre2/pcre2_valid_utf.c third_party/pcre2/pcre2_xclass.c)
target_include_directories(pcre2_8 PUBLIC third_party/pcre2)
target_compile_definitions(pcre2_8 PUBLIC PCRE2_CODE_UNIT_WIDTH=8 PCRE2_STATIC PRIVATE HAVE_CONFIG_H SUPPORT_UNICODE)
if(MSVC)
  target_compile_options(pcre2_8 PRIVATE /w)
else()
  target_compile_options(pcre2_8 PRIVATE -w)
endif()

add_library(exhaust_find STATIC src/find/find.c)
target_include_directories(exhaust_find PUBLIC include)
target_link_libraries(exhaust_find PUBLIC pcre2_8)

set(DICT_C ${CMAKE_CURRENT_BINARY_DIR}/dictionaries_embedded.c)
set(DICT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/dictionaries/en_US)
add_custom_command(OUTPUT ${DICT_C}
  COMMAND embed ${DICT_C} ex_dict_en_us_aff ${DICT_DIR}/en_US.aff ex_dict_en_us_dic ${DICT_DIR}/en_US.dic
  DEPENDS embed ${DICT_DIR}/en_US.aff ${DICT_DIR}/en_US.dic
  COMMENT "Embedding the English (US) dictionary")
add_library(exhaust_spell STATIC src/spell/spell.c src/spell/words.c src/spell/builtin.c ${DICT_C})
target_include_directories(exhaust_spell PUBLIC include)
target_link_libraries(exhaust_spell PUBLIC pcre2_8 exhaust_markdown SDL3::SDL3-static)

add_library(exhaust_markdown STATIC src/markdown/html.c src/markdown/markdown.c src/markdown/md_inline.c src/markdown/reading.c src/markdown/slides.c third_party/md4c/md4c.c)
target_include_directories(exhaust_markdown PRIVATE src/markdown third_party/md4c)
set_source_files_properties(third_party/md4c/md4c.c PROPERTIES COMPILE_OPTIONS "$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>")
target_include_directories(exhaust_markdown PUBLIC include)
target_link_libraries(exhaust_markdown PUBLIC exhaust_unicode)

# UTF-8 and grapheme clusters: no dependencies, so the fuzz targets can link just this.
add_library(exhaust_unicode STATIC src/text/utf8.c src/text/grapheme.c src/text/grapheme_data.c src/text/nfc.c src/text/nfc_data.c)
target_include_directories(exhaust_unicode PUBLIC include PRIVATE src/text)


# SQLite (public domain) with FTS5, for the index. Every connection is used by one thread at a time (SQLITE_THREADSAFE=2).
find_package(Threads REQUIRED)
add_library(sqlite3_static STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3_static PUBLIC third_party/sqlite)
target_compile_definitions(sqlite3_static PRIVATE SQLITE_ENABLE_FTS5 SQLITE_ENABLE_DBSTAT_VTAB SQLITE_THREADSAFE=2 SQLITE_OMIT_LOAD_EXTENSION
  SQLITE_DQS=0 SQLITE_DEFAULT_MEMSTATUS=0 SQLITE_OMIT_DEPRECATED SQLITE_OMIT_SHARED_CACHE SQLITE_DEFAULT_WAL_SYNCHRONOUS=1)
target_link_libraries(sqlite3_static PUBLIC Threads::Threads)
if(NOT MSVC)
  target_compile_options(sqlite3_static PRIVATE -w)
  target_link_libraries(sqlite3_static PUBLIC m)
else()
  target_compile_options(sqlite3_static PRIVATE /w)
endif()
# libyaml (MIT), to read the properties of a note.
add_library(yaml_static STATIC third_party/libyaml/src/api.c third_party/libyaml/src/dumper.c third_party/libyaml/src/emitter.c
  third_party/libyaml/src/loader.c third_party/libyaml/src/parser.c third_party/libyaml/src/reader.c third_party/libyaml/src/scanner.c
  third_party/libyaml/src/writer.c)
target_include_directories(yaml_static PUBLIC third_party/libyaml/include PRIVATE third_party/libyaml/src)
target_compile_definitions(yaml_static PUBLIC YAML_DECLARE_STATIC PRIVATE EXHAUST_INDENT_SEQUENCES=1 YAML_VERSION_MAJOR=0 YAML_VERSION_MINOR=2 YAML_VERSION_PATCH=5 "YAML_VERSION_STRING=\"0.2.5\"")
if(NOT MSVC)
  target_compile_options(yaml_static PRIVATE -w)
  target_compile_definitions(yaml_static PRIVATE _POSIX_C_SOURCE=200809L)   # strdup under -std=c11 (without it the pointer is cut to 32 bits)
else()
  target_compile_options(yaml_static PRIVATE /w)
endif()

# The index: SQLite database in the OS cache folder, the extractor and the indexer thread (sub-slices 4a, 4b).
# yyjson (MIT), to read JSON Canvas files (6a): only the reader, the value writer for unknown keys, and the number-as-text mode are used.
add_library(yyjson_static STATIC third_party/yyjson/src/yyjson.c)
target_include_directories(yyjson_static PUBLIC third_party/yyjson/src)
if(NOT MSVC)
  target_compile_options(yyjson_static PRIVATE -w)
  target_link_libraries(yyjson_static PUBLIC m)
else()
  target_compile_options(yyjson_static PRIVATE /w)
endif()
add_library(exhaust_datefmt STATIC src/util/datefmt.c)
target_include_directories(exhaust_datefmt PUBLIC include)
if(NOT MSVC)
  target_link_libraries(exhaust_datefmt PUBLIC m)
endif()
add_library(exhaust_base STATIC src/base/expr.c src/base/expr_value.c src/base/yaml.c src/base/base.c)
target_include_directories(exhaust_base PUBLIC include)
target_link_libraries(exhaust_base PUBLIC exhaust_datefmt pcre2_8 yaml_static)
add_library(exhaust_canvas STATIC src/canvas/canvas.c)
target_include_directories(exhaust_canvas PUBLIC include)
target_link_libraries(exhaust_canvas PUBLIC yyjson_static)

add_library(exhaust_index STATIC src/index/db.c src/index/extract.c src/index/props.c src/index/indexer.c src/index/store_extra.c src/index/store_v3.c src/index/links.c src/index/graph.c src/index/propquery.c src/index/propsuggest.c src/index/propedit.c src/index/rename.c src/index/base_data.c src/index/base_expand.c src/index/embed_expand.c src/index/search.c src/index/query.c src/index/compose.c src/index/linkwrite.c src/index/attached.c)
target_include_directories(exhaust_index PUBLIC include PRIVATE src/index)
target_link_libraries(exhaust_index PUBLIC exhaust_templates exhaust_notes exhaust_markdown exhaust_unicode exhaust_find exhaust_ini exhaust_canvas exhaust_base sqlite3_static yaml_static)

# Finding your way: quick switcher, command palette, outline, bookmarks, random note, footnotes (sub-slices 4b-iii, 4b-iv).
add_library(exhaust_nav STATIC src/nav/switcher.c src/nav/outline.c src/nav/footnotes.c src/nav/random.c src/nav/bookmarks.c)
target_include_directories(exhaust_nav PUBLIC include PRIVATE src/index)
target_link_libraries(exhaust_nav PUBLIC exhaust_index exhaust_settings exhaust_vault exhaust_ini exhaust_markdown)

add_library(exhaust_text STATIC src/text/font.c
  src/text/fontdb.c src/text/shape.c src/text/fonts_table.c src/text/math.c ${FONTS_C})
target_include_directories(exhaust_text PUBLIC include PRIVATE src/text)
target_link_libraries(exhaust_text PUBLIC exhaust_unicode freetype harfbuzz sheenbidi exhaust_platform)

add_library(exhaust_export STATIC src/export/fontsubset.c src/export/pdfwrite.c src/export/pdfcheck.c src/export/pdfexport.c src/export/exportjob.c)
target_include_directories(exhaust_export PUBLIC include)
target_include_directories(exhaust_export PRIVATE src/text)
target_link_libraries(exhaust_export PUBLIC exhaust_buffer harfbuzz exhaust_text zlib_static exhaust_markdown exhaust_diagram exhaust_image exhaust_theme exhaust_platform)

add_library(exhaust_diagram STATIC src/diagram/diagram.c src/diagram/layered.c src/diagram/flowchart.c src/diagram/sequence.c src/diagram/classdiagram.c src/diagram/statediagram.c src/diagram/erdiagram.c src/diagram/pie.c src/diagram/gantt.c src/diagram/style.c src/diagram/mindmap.c src/diagram/timeline.c src/diagram/journey.c src/diagram/quadrant.c src/diagram/gitgraph.c src/diagram/xychart.c src/diagram/requirement.c src/diagram/sankey.c src/diagram/packet.c src/diagram/kanban.c src/diagram/blockdiag.c src/diagram/radar.c src/diagram/c4.c src/diagram/architecture.c src/diagram/treemap.c)
target_include_directories(exhaust_diagram PUBLIC include PRIVATE src/diagram)
target_link_libraries(exhaust_diagram PUBLIC exhaust_text exhaust_datefmt)
if(NOT MSVC)
  target_link_libraries(exhaust_diagram PUBLIC m)
endif()

add_library(exhaust_layout STATIC src/graph/layout.c src/graph/graphopts.c)
target_include_directories(exhaust_layout PUBLIC include)
target_link_libraries(exhaust_layout PUBLIC exhaust_buffer SDL3::SDL3-static)
if(NOT MSVC)
  target_link_libraries(exhaust_layout PUBLIC m)
endif()

add_library(exhaust_render STATIC src/render/render.c src/render/atlas.c src/render/mathdraw.c)
target_include_directories(exhaust_render PUBLIC include)
target_link_libraries(exhaust_render PUBLIC exhaust_text SDL3::SDL3-static)
if(NOT MSVC)
  target_link_libraries(exhaust_render PUBLIC m)
endif()

# Clay (layout), compiled as its own unit without our warning flags.
add_library(clay_impl STATIC src/ui/clay_impl.c)
target_include_directories(clay_impl PUBLIC third_party/clay)
if(NOT MSVC)
  target_compile_options(clay_impl PRIVATE -w)
endif()

add_library(exhaust_a11y STATIC src/a11y/a11y_tree.c src/a11y/a11y_snapshot.c src/a11y/a11y_adapter.c)
target_include_directories(exhaust_a11y PUBLIC include)
target_link_libraries(exhaust_a11y PUBLIC SDL3::SDL3-static)
if(EXHAUST_A11Y)
  target_compile_definitions(exhaust_a11y PUBLIC EX_HAVE_A11Y)
  target_link_libraries(exhaust_a11y PUBLIC accesskit)
endif()

# libwebp (decoder only, pure C: HAVE_CONFIG_H with no WEBP_HAVE_* switches off every SIMD path), stb_image, nanosvg: the picture decoders (6c-i)
add_library(webp_dec_static STATIC
  third_party/libwebp/src/dec/alpha_dec.c third_party/libwebp/src/dec/buffer_dec.c third_party/libwebp/src/dec/frame_dec.c third_party/libwebp/src/dec/idec_dec.c
  third_party/libwebp/src/dec/io_dec.c third_party/libwebp/src/dec/quant_dec.c third_party/libwebp/src/dec/tree_dec.c third_party/libwebp/src/dec/vp8_dec.c
  third_party/libwebp/src/dec/vp8l_dec.c third_party/libwebp/src/dec/webp_dec.c
  third_party/libwebp/src/dsp/alpha_processing.c third_party/libwebp/src/dsp/cpu.c third_party/libwebp/src/dsp/dec.c third_party/libwebp/src/dsp/dec_clip_tables.c
  third_party/libwebp/src/dsp/filters.c third_party/libwebp/src/dsp/lossless.c third_party/libwebp/src/dsp/rescaler.c third_party/libwebp/src/dsp/upsampling.c
  third_party/libwebp/src/dsp/yuv.c
  third_party/libwebp/src/utils/bit_reader_utils.c third_party/libwebp/src/utils/color_cache_utils.c third_party/libwebp/src/utils/filters_utils.c
  third_party/libwebp/src/utils/huffman_utils.c third_party/libwebp/src/utils/palette.c third_party/libwebp/src/utils/quant_levels_dec_utils.c
  third_party/libwebp/src/utils/random_utils.c third_party/libwebp/src/utils/rescaler_utils.c third_party/libwebp/src/utils/thread_utils.c third_party/libwebp/src/utils/utils.c)
target_include_directories(webp_dec_static PUBLIC third_party/libwebp PUBLIC third_party/libwebp/src)
target_compile_definitions(webp_dec_static PRIVATE HAVE_CONFIG_H)
if(NOT MSVC)
  target_compile_options(webp_dec_static PRIVATE -w)
else()
  target_compile_options(webp_dec_static PRIVATE /w)
endif()
# dav1d (AV1 decoder, for AVIF pictures; portable C only, config in third_party/dav1d/config.h). The files that exist once for each bit depth are built twice.
set(DAV1D_DIR third_party/dav1d/src)
set(DAV1D_COMMON cdf cpu ctx data decode dequant_tables getbits intra_edge itx_1d lf_mask lib log mem msac obu pal picture qm ref refmvs scan tables thread_task warpmv wedge)
set(DAV1D_TMPL cdef_apply_tmpl cdef_tmpl fg_apply_tmpl filmgrain_tmpl ipred_prepare_tmpl ipred_tmpl itx_tmpl lf_apply_tmpl loopfilter_tmpl looprestoration_tmpl lr_apply_tmpl mc_tmpl recon_tmpl)
set(DAV1D_SRCS "")
foreach(f ${DAV1D_COMMON})
  list(APPEND DAV1D_SRCS ${DAV1D_DIR}/${f}.c)
endforeach()
foreach(bd 8 16)
  set(objs "")
  foreach(f ${DAV1D_TMPL})
    list(APPEND objs ${DAV1D_DIR}/${f}.c)
  endforeach()
  add_library(dav1d_${bd}bpc OBJECT ${objs})
  target_compile_definitions(dav1d_${bd}bpc PRIVATE BITDEPTH=${bd})
  target_include_directories(dav1d_${bd}bpc PRIVATE third_party/dav1d third_party/dav1d/include third_party/dav1d/include/dav1d)
  if(MSVC)
    target_include_directories(dav1d_${bd}bpc PRIVATE third_party/dav1d/include/compat/msvc)
    target_compile_options(dav1d_${bd}bpc PRIVATE /w)
  else()
    target_compile_options(dav1d_${bd}bpc PRIVATE -w)
  endif()
  set_target_properties(dav1d_${bd}bpc PROPERTIES POSITION_INDEPENDENT_CODE ON)
  if(NOT WIN32)
    target_compile_definitions(dav1d_${bd}bpc PRIVATE _GNU_SOURCE _DARWIN_C_SOURCE)         # posix_memalign and the pthread names: the build is -std=c11 on some compilers
  endif()
endforeach()
if(WIN32)
  list(APPEND DAV1D_SRCS ${DAV1D_DIR}/win32/thread.c)
endif()
add_library(dav1d_static STATIC ${DAV1D_SRCS} $<TARGET_OBJECTS:dav1d_8bpc> $<TARGET_OBJECTS:dav1d_16bpc>)
target_include_directories(dav1d_static PRIVATE third_party/dav1d third_party/dav1d/include third_party/dav1d/include/dav1d PUBLIC third_party/dav1d/include)
if(MSVC)
  target_include_directories(dav1d_static PRIVATE third_party/dav1d/include/compat/msvc)
  target_compile_options(dav1d_static PRIVATE /w)
else()
  target_compile_options(dav1d_static PRIVATE -w)
endif()
if(NOT WIN32)
  target_compile_definitions(dav1d_static PRIVATE _GNU_SOURCE _DARWIN_C_SOURCE)
endif()
find_package(Threads REQUIRED)
target_link_libraries(dav1d_static PUBLIC Threads::Threads)
add_library(exhaust_image STATIC src/image/image.c src/image/avif.c)
target_include_directories(exhaust_image PUBLIC include PRIVATE src/image third_party/stb third_party/nanosvg)
target_link_libraries(exhaust_image PUBLIC webp_dec_static dav1d_static)
if(NOT MSVC)
  target_link_libraries(exhaust_image PUBLIC m)
endif()
# lib-Peep (WAV and FLAC decoders in assembly: NASM for x86-64, the platform's assembler for ARM64), dr_mp3, stb_vorbis, the player over SDL3 audio (6c-ii)
set(PEEP_DIR ${CMAKE_SOURCE_DIR}/third_party/libpeep)
set(PEEP_OBJS "")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
  find_program(NASM_EXECUTABLE nasm)
  if(NOT NASM_EXECUTABLE)
    message(FATAL_ERROR "NASM is needed to build lib-Peep on x86-64 (apt install nasm, choco install nasm, brew install nasm)")
  endif()
  if(WIN32)
    set(PEEP_FMT win64)
    set(PEEP_DEFS -DWIN64)
    set(PEEP_EXT obj)
  elseif(APPLE)
    message(FATAL_ERROR "lib-Peep does not build for Intel Macs yet (its ELF section names): see docs/ISSUES.md")
  else()
    set(PEEP_FMT elf64)
    set(PEEP_DEFS "")
    set(PEEP_EXT o)
  endif()
  foreach(f peep flac wav wavc)
    set(out ${CMAKE_BINARY_DIR}/libpeep_${f}.${PEEP_EXT})
    add_custom_command(OUTPUT ${out}
      COMMAND ${NASM_EXECUTABLE} -f ${PEEP_FMT} ${PEEP_DEFS} -I ${PEEP_DIR}/ ${PEEP_DIR}/${f}.asm -o ${out}
      DEPENDS ${PEEP_DIR}/${f}.asm ${PEEP_DIR}/abi.inc COMMENT "NASM ${f}.asm")
    list(APPEND PEEP_OBJS ${out})
  endforeach()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  enable_language(ASM)
  set(PEEP_ARM_TARGET linux)
  if(APPLE)
    set(PEEP_ARM_TARGET apple)
  endif()
  foreach(f peep flac wav wavc)
    list(APPEND PEEP_OBJS ${PEEP_DIR}/arm64/${f}.s)
  endforeach()
  set_source_files_properties(${PEEP_OBJS} PROPERTIES COMPILE_OPTIONS "" INCLUDE_DIRECTORIES "${PEEP_DIR}/arm64;${PEEP_DIR}/arm64/${PEEP_ARM_TARGET}")
else()
  message(FATAL_ERROR "lib-Peep has no port for the processor ${CMAKE_SYSTEM_PROCESSOR}")
endif()
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  set_source_files_properties(${PEEP_OBJS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
endif()
add_library(peep_static STATIC ${PEEP_OBJS})
set_target_properties(peep_static PROPERTIES LINKER_LANGUAGE C)
target_include_directories(peep_static PUBLIC ${PEEP_DIR})
add_library(exhaust_audio STATIC src/audio/audio.c)
target_include_directories(exhaust_audio PUBLIC include PRIVATE third_party/dr_libs third_party/stb)
target_link_libraries(exhaust_audio PUBLIC peep_static SDL3::SDL3-static)
if(NOT MSVC)
  target_compile_options(exhaust_audio PRIVATE -Wno-unused-function)
  target_link_libraries(exhaust_audio PUBLIC m)
endif()
# libmpv at run time: headers only (third_party/mpv); the library is opened with SDL_LoadObject, never linked (6c-iii)
add_library(exhaust_mpv STATIC src/media/mpv.c)
target_include_directories(exhaust_mpv PUBLIC include PRIVATE third_party/mpv)
target_link_libraries(exhaust_mpv PUBLIC SDL3::SDL3-static)
# PDFium at run time: three headers of its public API (third_party/pdfium); the library is opened with SDL_LoadObject, never linked (6c-iv)
add_library(exhaust_pdf STATIC src/media/pdf.c)
target_include_directories(exhaust_pdf PUBLIC include PRIVATE third_party/pdfium/public)
target_link_libraries(exhaust_pdf PUBLIC SDL3::SDL3-static)
add_library(exhaust_theme STATIC src/ui/theme.c src/ui/theme_data.c src/settings/themes.c ${THEME_C})
target_include_directories(exhaust_theme PUBLIC include)
target_link_libraries(exhaust_theme PUBLIC exhaust_ini exhaust_platform SDL3::SDL3-static)
add_library(exhaust_ui STATIC src/ui/diagramdraw.c src/ui/graphview.c src/ui/canvasview.c src/ui/baseview.c src/ui/imageview.c src/ui/imagecache.c src/ui/audioview.c src/ui/mediaview.c src/ui/pdfview.c src/ui/slider.c src/ui/graph_panel.c src/ui/explorer.c src/ui/sample_window.c src/ui/ui_a11y.c src/ui/editor.c src/ui/editor_layout.c src/ui/editor_fold.c src/ui/editor_keys.c src/ui/editor_format.c src/ui/editor_table.c src/ui/editor_smart.c src/ui/settings_view.c src/ui/settings_rows.c src/ui/findbar.c src/ui/reading_view.c src/ui/ui.c src/ui/list.c src/ui/icons.c src/ui/service.c src/ui/views.c src/ui/popwin.c src/ui/ribbon.c src/ui/statusbar.c src/ui/dialogs.c src/ui/history_dialog.c src/ui/panels.c src/ui/fileactions.c src/ui/editor_menu.c src/ui/calendar.c src/ui/fileprops.c src/ui/panes.c src/ui/vault_screen.c src/ui/qa.c ${ICONS_C})
target_include_directories(exhaust_ui PUBLIC include PRIVATE src/ui third_party/nanosvg)
target_link_libraries(exhaust_ui PUBLIC exhaust_plugins exhaust_diagram exhaust_pdf exhaust_mpv exhaust_audio exhaust_image exhaust_base exhaust_canvas exhaust_theme exhaust_layout exhaust_nav exhaust_index exhaust_spell exhaust_settings exhaust_find exhaust_render exhaust_buffer exhaust_vault exhaust_a11y exhaust_workspace exhaust_markdown clay_impl)
if(NOT MSVC)
  target_link_libraries(exhaust_ui PUBLIC m)
endif()

add_executable(exhaust src/main.c)
target_link_libraries(exhaust PRIVATE exhaust_import exhaust_export exhaust_templates exhaust_core exhaust_render exhaust_ui exhaust_notes exhaust_settings)
# Release builds are stripped of symbols (the size budget is for the installed program).
if(NOT MSVC AND NOT APPLE)
  target_link_options(exhaust PRIVATE $<$<CONFIG:Release>:-s>)
endif()
install(TARGETS exhaust RUNTIME DESTINATION bin)
# License texts of the code and fonts linked or embedded into the executable.
install(FILES
  third_party/SDL/LICENSE.txt
  DESTINATION share/exhaust/licenses RENAME SDL3-LICENSE.txt)
install(FILES third_party/freetype/docs/FTL.TXT
  DESTINATION share/exhaust/licenses RENAME FreeType-FTL.txt)
if(EXHAUST_A11Y)
  install(FILES third_party/accesskit-c/LICENSE-MIT third_party/accesskit-c/LICENSE-APACHE
          third_party/accesskit-c/LICENSE.chromium DESTINATION share/exhaust/licenses/accesskit)
  install(DIRECTORY third_party/accesskit-c/vendor/ DESTINATION share/exhaust/licenses/rust
          FILES_MATCHING PATTERN "LICENSE*" PATTERN "COPYING*" PATTERN "UNLICENSE*")
endif()
install(FILES third_party/clay/LICENSE.md
  DESTINATION share/exhaust/licenses RENAME Clay-LICENSE.txt)
install(FILES third_party/harfbuzz/COPYING
  DESTINATION share/exhaust/licenses RENAME HarfBuzz-COPYING.txt)
install(FILES third_party/SheenBidi/LICENSE
  DESTINATION share/exhaust/licenses RENAME SheenBidi-LICENSE.txt)
install(FILES third_party/zlib/LICENSE
  DESTINATION share/exhaust/licenses RENAME zlib-LICENSE.txt)
install(FILES third_party/libpng/LICENSE
  DESTINATION share/exhaust/licenses RENAME libpng-LICENSE.txt)
install(FILES third_party/pcre2/LICENCE
  DESTINATION share/exhaust/licenses RENAME PCRE2-LICENCE.txt)
install(FILES third_party/md4c/LICENSE.md
  DESTINATION share/exhaust/licenses RENAME md4c-LICENSE.md)
install(FILES third_party/yyjson/LICENSE
  DESTINATION share/exhaust/licenses RENAME yyjson-LICENSE.txt)
install(FILES third_party/dictionaries/en_US/README_en_US.txt
  DESTINATION share/exhaust/licenses RENAME Dictionary-en_US-SCOWL.txt)
install(FILES third_party/unicode/LICENSE.txt
  DESTINATION share/exhaust/licenses RENAME Unicode-LICENSE.txt)
install(FILES third_party/fonts/atkinson-hyperlegible/OFL.txt
  DESTINATION share/exhaust/licenses RENAME AtkinsonHyperlegible-OFL.txt)
install(FILES third_party/fonts/atkinson-hyperlegible-mono/OFL.txt
  DESTINATION share/exhaust/licenses RENAME AtkinsonHyperlegibleMono-OFL.txt)
install(FILES third_party/fonts/stix-two-math/OFL.txt
  DESTINATION share/exhaust/licenses RENAME STIXTwoMath-OFL.txt)

# ---- Tests ----
enable_testing()
add_executable(test_version tests/test_version.c)
target_link_libraries(test_version PRIVATE exhaust_core)
add_test(NAME version COMMAND test_version)

add_executable(test_utf8 tests/test_utf8.c)
target_link_libraries(test_utf8 PRIVATE exhaust_text)
add_test(NAME utf8 COMMAND test_utf8)

add_executable(test_buffer tests/test_buffer.c)
target_link_libraries(test_buffer PRIVATE exhaust_buffer)
add_test(NAME buffer COMMAND test_buffer)

add_executable(test_journal_replay tests/test_journal_replay.c)
target_link_libraries(test_journal_replay PRIVATE exhaust_buffer)
add_test(NAME journal_replay COMMAND test_journal_replay)

add_executable(test_worker_queue tests/test_worker_queue.c)
target_link_libraries(test_worker_queue PRIVATE exhaust_buffer)
add_test(NAME worker_queue COMMAND test_worker_queue)

add_executable(test_theme_editor tests/test_theme_editor.c)
target_link_libraries(test_theme_editor PRIVATE exhaust_ui exhaust_settings exhaust_theme exhaust_platform)
add_test(NAME theme_editor COMMAND test_theme_editor)
add_executable(test_theme_manager tests/test_theme_manager.c)
target_link_libraries(test_theme_manager PRIVATE exhaust_theme exhaust_platform)
add_test(NAME theme_manager COMMAND test_theme_manager)
add_executable(test_theme tests/test_theme.c)
target_link_libraries(test_theme PRIVATE exhaust_ui)
add_test(NAME theme COMMAND test_theme)

add_executable(test_no_color_literals tests/test_no_color_literals.c)
target_link_libraries(test_no_color_literals PRIVATE exhaust_platform)
add_test(NAME no_color_literals COMMAND test_no_color_literals ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_editor_widget tests/test_editor_widget.c)
target_link_libraries(test_editor_widget PRIVATE exhaust_ui)
add_test(NAME editor_widget COMMAND test_editor_widget)

if(EXHAUST_A11Y)
  add_executable(test_a11y_link tests/test_a11y_link.c)
  target_link_libraries(test_a11y_link PRIVATE accesskit)
  add_test(NAME a11y_link COMMAND test_a11y_link)
endif()

# libFuzzer targets (clang only): cmake -DEXHAUST_FUZZ=ON -DCMAKE_C_COMPILER=clang
option(EXHAUST_FUZZ "Build the libFuzzer targets in tests/fuzz (clang)" OFF)
if(EXHAUST_FUZZ)
  target_compile_options(exhaust_unicode PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  add_executable(fuzz_utf8 tests/fuzz/fuzz_utf8.c)
  target_compile_options(fuzz_utf8 PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_utf8 PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_utf8 PRIVATE exhaust_unicode)
  target_compile_options(exhaust_markdown PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  target_compile_options(exhaust_index PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  add_executable(fuzz_frontmatter tests/fuzz/fuzz_frontmatter.c)
  target_compile_options(fuzz_frontmatter PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_frontmatter PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_frontmatter PRIVATE exhaust_index)
  target_compile_options(exhaust_canvas PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  target_compile_options(yyjson_static PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  target_compile_options(exhaust_base PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  target_compile_options(exhaust_datefmt PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  target_compile_options(yaml_static PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
  add_executable(fuzz_base tests/fuzz/fuzz_base.c)
  target_compile_options(fuzz_base PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_base PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_base PRIVATE exhaust_base)
  add_executable(fuzz_base_expr tests/fuzz/fuzz_base_expr.c)
  target_compile_options(fuzz_base_expr PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_base_expr PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_base_expr PRIVATE exhaust_base)
  add_executable(fuzz_image tests/fuzz/fuzz_image.c)
  target_compile_options(fuzz_image PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_image PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_image PRIVATE exhaust_image)
  add_executable(fuzz_audio tests/fuzz/fuzz_audio.c)
  target_compile_options(fuzz_audio PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_audio PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_audio PRIVATE exhaust_audio)
  add_executable(fuzz_math tests/fuzz/fuzz_math.c)
  target_compile_options(fuzz_math PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_math PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_math PRIVATE exhaust_text)
  add_executable(fuzz_import tests/fuzz/fuzz_import.c)
  target_compile_options(fuzz_import PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_import PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_import PRIVATE exhaust_import)
  add_executable(fuzz_mermaid tests/fuzz/fuzz_mermaid.c)
  target_compile_options(fuzz_mermaid PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_mermaid PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_mermaid PRIVATE exhaust_diagram)
  add_executable(fuzz_canvas tests/fuzz/fuzz_canvas.c)
  target_compile_options(fuzz_canvas PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_canvas PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_canvas PRIVATE exhaust_canvas)
  foreach(fz fuzz_markdown fuzz_html)
    add_executable(${fz} tests/fuzz/${fz}.c)
    target_compile_options(${fz} PRIVATE -fsanitize=fuzzer,address,undefined)
    target_link_options(${fz} PRIVATE -fsanitize=fuzzer,address,undefined)
    target_link_libraries(${fz} PRIVATE exhaust_markdown)
  endforeach()
endif()

add_executable(test_a11y_wrapper tests/test_a11y_wrapper.c)
target_link_libraries(test_a11y_wrapper PRIVATE exhaust_ui)
add_test(NAME a11y_wrapper COMMAND test_a11y_wrapper)

# The AT-SPI client for the CI job of 7h: only where its library is installed (the job installs it; a build without it has no such test).
if(EXHAUST_A11Y AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(ATSPI QUIET atspi-2 gobject-2.0 glib-2.0)
  endif()
  if(ATSPI_FOUND)
    add_executable(a11y_client_atspi tests/a11y_client_atspi.c)
    target_include_directories(a11y_client_atspi PRIVATE ${ATSPI_INCLUDE_DIRS})
    target_link_libraries(a11y_client_atspi PRIVATE ${ATSPI_LIBRARIES})
    target_link_directories(a11y_client_atspi PRIVATE ${ATSPI_LIBRARY_DIRS})
    add_test(NAME a11y_atspi COMMAND ${CMAKE_SOURCE_DIR}/tests/a11y_atspi.sh $<TARGET_FILE:exhaust> $<TARGET_FILE:a11y_client_atspi>)
    set_tests_properties(a11y_atspi PROPERTIES RUN_SERIAL TRUE TIMEOUT 240)
  endif()
endif()

add_executable(test_a11y_adapters tests/test_a11y_adapters.c)
target_link_libraries(test_a11y_adapters PRIVATE exhaust_ui)
add_test(NAME a11y_adapters COMMAND test_a11y_adapters)

add_executable(test_a11y_dump tests/test_a11y_dump.c)
target_link_libraries(test_a11y_dump PRIVATE exhaust_ui)
add_test(NAME a11y_dump COMMAND test_a11y_dump ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/a11y_sample.txt)

add_executable(test_keyboard_nav tests/test_keyboard_nav.c)
target_link_libraries(test_keyboard_nav PRIVATE exhaust_ui)
add_test(NAME keyboard_nav COMMAND test_keyboard_nav ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/focus_order.txt)

add_executable(test_workspace_layout tests/test_workspace_layout.c)
target_link_libraries(test_workspace_layout PRIVATE exhaust_workspace)
if(NOT MSVC)
  target_link_libraries(test_workspace_layout PRIVATE m)
endif()
add_test(NAME workspace_layout COMMAND test_workspace_layout layout)
add_test(NAME session_restore COMMAND test_workspace_layout session)

add_executable(test_session tests/test_session.c)
target_link_libraries(test_session PRIVATE exhaust_workspace exhaust_layout)
add_test(NAME session_restore_files COMMAND test_session)

add_executable(test_panes tests/test_panes.c)
target_link_libraries(test_panes PRIVATE exhaust_ui)
add_test(NAME workspace_layout_panes COMMAND test_panes)
add_executable(test_sidebar_handle tests/test_sidebar_handle.c)
target_link_libraries(test_sidebar_handle PRIVATE exhaust_ui)
add_test(NAME sidebar_handle COMMAND test_sidebar_handle)

add_executable(test_tab_strip tests/test_tab_strip.c)
target_link_libraries(test_tab_strip PRIVATE exhaust_ui)
add_test(NAME tab_strip COMMAND test_tab_strip)

add_executable(test_pane_header tests/test_pane_header.c)
target_link_libraries(test_pane_header PRIVATE exhaust_ui)
add_test(NAME pane_header COMMAND test_pane_header)

add_executable(test_sidebar_views tests/test_sidebar_views.c)
target_link_libraries(test_sidebar_views PRIVATE exhaust_ui)
add_test(NAME sidebar_views COMMAND test_sidebar_views)

add_executable(test_settings tests/test_settings.c)
target_link_libraries(test_settings PRIVATE exhaust_settings)
target_compile_definitions(test_settings PRIVATE DOC_PATH="${CMAKE_CURRENT_SOURCE_DIR}/docs/formats.md")
add_test(NAME settings COMMAND test_settings)

add_executable(test_registry tests/test_registry.c)
target_link_libraries(test_registry PRIVATE exhaust_settings)
target_compile_definitions(test_registry PRIVATE DOC_PATH="${CMAKE_CURRENT_SOURCE_DIR}/docs/formats.md")
add_test(NAME registry COMMAND test_registry)

add_executable(test_integration tests/test_integration.c)
target_link_libraries(test_integration PRIVATE exhaust_platform)
add_test(NAME platform_integration COMMAND test_integration)

add_executable(test_gen_vault tests/test_gen_vault.c)
target_link_libraries(test_gen_vault PRIVATE exhaust_platform)
add_dependencies(test_gen_vault gen_vault)
add_test(NAME gen_vault COMMAND test_gen_vault $<TARGET_FILE:gen_vault>)

add_executable(test_vault_manager tests/test_vault_manager.c)
target_link_libraries(test_vault_manager PRIVATE exhaust_ui)
add_test(NAME vault_manager COMMAND test_vault_manager)

add_executable(test_index tests/test_index.c)
target_link_libraries(test_index PRIVATE exhaust_index exhaust_platform)
add_dependencies(test_index gen_vault)
foreach(m cold rebuild compat size)
  add_test(NAME index_${m} COMMAND test_index $<TARGET_FILE:gen_vault> ${m})
endforeach()
add_test(NAME ui_not_blocked COMMAND test_index $<TARGET_FILE:gen_vault> ui)
add_test(NAME index_busy_counted COMMAND test_index $<TARGET_FILE:gen_vault> busy)

add_executable(test_links tests/test_links.c)
target_link_libraries(test_links PRIVATE exhaust_index exhaust_platform)
add_dependencies(test_links gen_vault)
add_test(NAME links COMMAND test_links ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/links_vault ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/links_sample.txt)
add_test(NAME unlinked_lookup COMMAND test_links --lookup $<TARGET_FILE:gen_vault>)

add_executable(test_graph tests/test_graph.c)
target_link_libraries(test_graph PRIVATE exhaust_index exhaust_platform exhaust_layout)
add_dependencies(test_graph gen_vault)
add_test(NAME graph_data COMMAND test_graph $<TARGET_FILE:gen_vault>)

add_executable(test_graph_layout tests/test_graph_layout.c)
target_link_libraries(test_graph_layout PRIVATE exhaust_layout)
add_test(NAME graph_perf COMMAND test_graph_layout)

add_executable(test_graph_frame tests/test_graph_frame.c)
target_link_libraries(test_graph_frame PRIVATE exhaust_ui exhaust_render)
add_test(NAME graph_frame COMMAND test_graph_frame)

add_executable(test_graph_options tests/test_graph_options.c)
target_link_libraries(test_graph_options PRIVATE exhaust_ui exhaust_index exhaust_render exhaust_platform)
add_test(NAME graph_options COMMAND test_graph_options)

add_executable(test_graph_drag tests/test_graph_drag.c)
target_link_libraries(test_graph_drag PRIVATE exhaust_ui exhaust_index exhaust_render exhaust_platform)
add_test(NAME graph_drag COMMAND test_graph_drag)
add_executable(test_graph_keyboard tests/test_graph_keyboard.c)
target_link_libraries(test_graph_keyboard PRIVATE exhaust_ui exhaust_index exhaust_render exhaust_platform)
add_test(NAME graph_keyboard COMMAND test_graph_keyboard)
set_tests_properties(graph_frame PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")

add_executable(test_props tests/test_props.c)
target_link_libraries(test_props PRIVATE exhaust_index exhaust_platform)
add_test(NAME properties COMMAND test_props)
add_executable(test_propsuggest tests/test_propsuggest.c)
target_link_libraries(test_propsuggest PRIVATE exhaust_index exhaust_platform)
add_test(NAME property_suggest COMMAND test_propsuggest)
add_executable(test_switcher tests/test_switcher.c)
target_link_libraries(test_switcher PRIVATE exhaust_nav exhaust_platform)
add_test(NAME switcher COMMAND test_switcher)
add_executable(test_nav tests/test_nav.c)
target_link_libraries(test_nav PRIVATE exhaust_nav exhaust_platform)
add_test(NAME navigation_panes COMMAND test_nav)
add_executable(test_query tests/test_query.c)
target_link_libraries(test_query PRIVATE exhaust_index exhaust_platform)
add_test(NAME query_block COMMAND test_query blocks)
add_test(NAME saved_queries COMMAND test_query saved)
add_executable(test_search tests/test_search.c)
target_link_libraries(test_search PRIVATE exhaust_index exhaust_platform)
add_dependencies(test_search gen_vault)
foreach(c text or_not_group regex file path content case tag line block section task task_todo task_done property results)
  add_test(NAME search_${c} COMMAND test_search ${c})
endforeach()
add_test(NAME search_perf COMMAND test_search perf $<TARGET_FILE:gen_vault>)
add_executable(test_rename tests/test_rename.c)
target_link_libraries(test_rename PRIVATE exhaust_index exhaust_platform)
foreach(c wikilink embed markdown_relative markdown_url_encoded property_links heading_and_block moved_note duplicates folder_move crlf_and_bom dry_run canvas canvas_moved canvas_dry_run canvas_broken wikilink_relative base_links not_indexed_yet not_indexed_yet_moved dot_slash markdown_up_rename markdown_up_rename_index_moved)
  add_test(NAME rename_${c} COMMAND test_rename ${c})
endforeach()
add_executable(test_base_expr tests/test_base_expr.c)
target_link_libraries(test_base_expr PRIVATE exhaust_base)
add_test(NAME base_expr COMMAND test_base_expr)
add_executable(test_base_core tests/test_base_core.c)
target_link_libraries(test_base_core PRIVATE exhaust_base)
add_test(NAME base_core COMMAND test_base_core)
add_executable(test_base_index tests/test_base_index.c)
target_link_libraries(test_base_index PRIVATE exhaust_index exhaust_platform)
add_test(NAME base_index COMMAND test_base_index)
add_executable(test_datefmt tests/test_datefmt.c)
target_link_libraries(test_datefmt PRIVATE exhaust_datefmt)
add_test(NAME datefmt COMMAND test_datefmt)
add_executable(test_canvas tests/test_canvas.c)
target_link_libraries(test_canvas PRIVATE exhaust_canvas)
foreach(c roundtrip layouts)
  add_test(NAME canvas_${c} COMMAND test_canvas ${c} ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/canvas/sample.canvas)
endforeach()
foreach(c unknown edit bad_input geometry ids)
  add_test(NAME canvas_${c} COMMAND test_canvas ${c})
endforeach()
# The frontmatter fuzz target run over random mutations of sample notes (libFuzzer runs it for 60 seconds in CI).
add_executable(test_frontmatter_random tests/fuzz/fuzz_frontmatter.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_frontmatter_random PRIVATE exhaust_index)
add_executable(test_base_random tests/fuzz/fuzz_base.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_base_random PRIVATE exhaust_base)
add_test(NAME base_random COMMAND test_base_random 20000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/sample.base ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/kanban.base ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/group_order_repeat.base)
add_executable(test_base_expr_random tests/fuzz/fuzz_base_expr.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_base_expr_random PRIVATE exhaust_base)
add_test(NAME base_expr_random COMMAND test_base_expr_random 20000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/seed1.expr ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/seed2.expr ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/seed3.expr ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/seed4.expr ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/base/seed5.expr)
add_executable(test_image_random tests/fuzz/fuzz_image.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_image_random PRIVATE exhaust_image)
add_test(NAME image_random COMMAND test_image_random 1500 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern.png ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern.jpg ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern.gif ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern.bmp ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern_lossless.webp ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern_lossy.webp ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern.avif ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/pattern_alpha.avif ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images/shapes.svg)
add_executable(test_canvas_random tests/fuzz/fuzz_canvas.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_canvas_random PRIVATE exhaust_canvas)
add_test(NAME canvas_random COMMAND test_canvas_random 20000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/canvas/sample.canvas)
add_test(NAME frontmatter_random COMMAND test_frontmatter_random 20000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/links_vault/Home.md
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/links_vault/Beta.md ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md)

add_executable(test_tokenizer tests/test_tokenizer.c)
target_link_libraries(test_tokenizer PRIVATE exhaust_markdown exhaust_platform)
add_test(NAME tokenizer COMMAND test_tokenizer ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/tokenizer_sample.txt)

add_executable(test_tokenizer_incremental tests/test_tokenizer_incremental.c)
target_link_libraries(test_tokenizer_incremental PRIVATE exhaust_markdown exhaust_platform)
add_test(NAME tokenizer_incremental COMMAND test_tokenizer_incremental ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md)

add_executable(test_html tests/test_html.c)
target_link_libraries(test_html PRIVATE exhaust_markdown)
add_test(NAME html COMMAND test_html ${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz/regression_html_depth.bin)

add_executable(test_base_view tests/test_base_view.c)
target_link_libraries(test_base_view PRIVATE exhaust_ui exhaust_platform exhaust_base)
add_test(NAME base_layouts COMMAND test_base_view)
add_executable(test_image tests/test_image.c)
target_link_libraries(test_image PRIVATE exhaust_image exhaust_platform)
add_test(NAME images COMMAND test_image ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images)
add_executable(test_image_view tests/test_image_view.c)
target_link_libraries(test_image_view PRIVATE exhaust_ui exhaust_platform)
add_test(NAME image_view COMMAND test_image_view ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images)
add_executable(test_audio tests/test_audio.c)
target_link_libraries(test_audio PRIVATE exhaust_audio exhaust_platform)
add_test(NAME audio COMMAND test_audio ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio)
add_executable(test_audio_random tests/fuzz/fuzz_audio.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_audio_random PRIVATE exhaust_audio)
add_test(NAME audio_random COMMAND test_audio_random 800 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone16.wav ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone.flac ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone.mp3 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone.ogg ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone_alaw.wav ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone_ima.wav ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio/tone24.wav)
add_executable(test_mermaid_random tests/fuzz/fuzz_mermaid.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_mermaid_random PRIVATE exhaust_diagram)
add_test(NAME mermaid_random COMMAND test_mermaid_random 3000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/flow1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/flow2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/flow3.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/flow4.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/seq1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/seq2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/class1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/state1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/er1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/pie1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/gantt1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/mind1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/time1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/journey1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/quad1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/git1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/git2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/xy1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/xy2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/req1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/sankey1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/packet1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/kanban1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/block1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/block2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/radar1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/radar2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/c4_1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/c4_2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/arch1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/arch2.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/treemap1.mmd ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid/treemap2.mmd)
add_executable(test_import_random tests/fuzz/fuzz_import.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_import_random PRIVATE exhaust_import)
add_test(NAME import_random COMMAND test_import_random 4000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_html.bin ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_html2.bin ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_csv.bin ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_csv2.bin ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_zip.bin ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/import/seed_zip2.bin)
add_executable(test_math_random tests/fuzz/fuzz_math.c tests/fuzz/mutate_driver.c)
target_link_libraries(test_math_random PRIVATE exhaust_text)
add_test(NAME math_random COMMAND test_math_random 3000 ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed0.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed1.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed2.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed3.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed4.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed5.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed6.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed7.tex ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/math/seed8.tex)
add_executable(test_audio_view tests/test_audio_view.c)
target_link_libraries(test_audio_view PRIVATE exhaust_ui exhaust_platform)
add_test(NAME audio_view COMMAND test_audio_view ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/audio)
add_library(stub_mpv SHARED tests/stub_mpv.c)
target_include_directories(stub_mpv PRIVATE third_party/mpv)
add_executable(test_mpv tests/test_mpv.c)
target_link_libraries(test_mpv PRIVATE exhaust_mpv)
add_dependencies(test_mpv stub_mpv)
add_test(NAME mpv_loader COMMAND test_mpv $<TARGET_FILE:stub_mpv>)
# R1: the same player against a REAL libmpv. The test is registered only when a library is given (the add-on package job of CI, or by hand:
# cmake -DEXHAUST_MPV_REAL_LIB=/usr/lib/x86_64-linux-gnu/libmpv.so.2 ...), because the core build must not need one.
add_executable(test_mpv_real tests/test_mpv_real.c)
target_link_libraries(test_mpv_real PRIVATE exhaust_mpv)
if(NOT MSVC)
  target_link_libraries(test_mpv_real PRIVATE m)
endif()
set(EXHAUST_MPV_REAL_LIB "" CACHE FILEPATH "A real libmpv for the test mpv_real (R1)")
if(EXHAUST_MPV_REAL_LIB)
  add_test(NAME mpv_real COMMAND test_mpv_real ${EXHAUST_MPV_REAL_LIB} ${CMAKE_BINARY_DIR}/mpv_real_files)
  set_tests_properties(mpv_real PROPERTIES TIMEOUT 120)
endif()
add_executable(test_media_view tests/test_media_view.c)
target_link_libraries(test_media_view PRIVATE exhaust_ui)
add_dependencies(test_media_view stub_mpv)
add_test(NAME media_view COMMAND test_media_view $<TARGET_FILE:stub_mpv>)
add_library(stub_pdfium SHARED tests/stub_pdfium.c)
target_include_directories(stub_pdfium PRIVATE third_party/pdfium/public)
target_compile_definitions(stub_pdfium PRIVATE COMPONENT_BUILD FPDF_IMPLEMENTATION)      # the header exports its functions only then (dllexport on Windows)
add_executable(test_pdf tests/test_pdf.c)
target_link_libraries(test_pdf PRIVATE exhaust_pdf)
add_dependencies(test_pdf stub_pdfium)
add_test(NAME pdf_loader COMMAND test_pdf $<TARGET_FILE:stub_pdfium> ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.pdf)
# R1: the document service against a REAL PDFium (tests/data/real.pdf is written by tools/make_test_pdf.py). Registered only when a library is given
# (the add-on package job of CI, or by hand: cmake -DEXHAUST_PDFIUM_REAL_LIB=/path/to/libpdfium.so ...).
add_executable(test_pdf_real tests/test_pdf_real.c)
target_link_libraries(test_pdf_real PRIVATE exhaust_pdf)
set(EXHAUST_PDFIUM_REAL_LIB "" CACHE FILEPATH "A real PDFium for the test pdf_real (R1)")
if(EXHAUST_PDFIUM_REAL_LIB)
  add_test(NAME pdf_real COMMAND test_pdf_real ${EXHAUST_PDFIUM_REAL_LIB} ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/real.pdf)
  set_tests_properties(pdf_real PROPERTIES TIMEOUT 120)
endif()
add_executable(test_pdf_view tests/test_pdf_view.c)
target_link_libraries(test_pdf_view PRIVATE exhaust_ui exhaust_platform)
add_dependencies(test_pdf_view stub_pdfium)
add_test(NAME pdf_viewer COMMAND test_pdf_view $<TARGET_FILE:stub_pdfium> ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.pdf)
add_test(NAME pdf_private COMMAND test_pdf_view $<TARGET_FILE:stub_pdfium> ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.pdf)
add_executable(test_embed tests/test_embed.c)
target_link_libraries(test_embed PRIVATE exhaust_ui exhaust_index exhaust_platform)
target_include_directories(test_embed PRIVATE src/ui)
add_test(NAME embeds COMMAND test_embed)
add_executable(test_canvas_view tests/test_canvas_view.c)
target_link_libraries(test_canvas_view PRIVATE exhaust_ui exhaust_platform)
add_test(NAME canvas_view COMMAND test_canvas_view ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/canvas/sample.canvas)
add_executable(test_live_preview tests/test_live_preview.c)
target_link_libraries(test_live_preview PRIVATE exhaust_ui exhaust_markdown)
add_executable(test_reading_view tests/test_reading_view.c)
target_link_libraries(test_reading_view PRIVATE exhaust_ui exhaust_markdown)
target_include_directories(test_reading_view PRIVATE src/ui)
add_test(NAME reading_view COMMAND test_reading_view ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md)
add_executable(test_folding tests/test_folding.c)
target_link_libraries(test_folding PRIVATE exhaust_ui exhaust_markdown)
add_test(NAME reading_mode_folding COMMAND test_folding)
add_executable(test_find tests/test_find.c)
target_link_libraries(test_find PRIVATE exhaust_find)
add_test(NAME editing_find COMMAND test_find)
add_executable(test_edit_format tests/test_edit_format.c)
target_link_libraries(test_edit_format PRIVATE exhaust_ui exhaust_markdown)
add_test(NAME editing_format COMMAND test_edit_format)
add_executable(test_hotkeys_screen tests/test_hotkeys_screen.c)
target_link_libraries(test_hotkeys_screen PRIVATE exhaust_ui exhaust_settings exhaust_platform)
add_test(NAME hotkeys_screen COMMAND test_hotkeys_screen)
add_executable(test_hotkeys tests/test_hotkeys.c)
target_link_libraries(test_hotkeys PRIVATE exhaust_settings exhaust_platform)
add_test(NAME hotkeys COMMAND test_hotkeys)
add_executable(test_settings_pages tests/test_settings_pages.c)
target_link_libraries(test_settings_pages PRIVATE exhaust_ui exhaust_settings exhaust_platform)
add_test(NAME settings_pages COMMAND test_settings_pages)
add_test(NAME feature_pages COMMAND test_settings_pages features)
add_executable(test_blocks tests/test_blocks.c)
target_link_libraries(test_blocks PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME live_blocks COMMAND test_blocks)
add_executable(test_prop_edit tests/test_prop_edit.c)
target_link_libraries(test_prop_edit PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME prop_edit COMMAND test_prop_edit)
add_executable(test_table_wrap tests/test_table_wrap.c)
target_link_libraries(test_table_wrap PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
target_include_directories(test_table_wrap PRIVATE src/ui)
add_test(NAME table_wrap COMMAND test_table_wrap)
add_executable(test_calendar tests/test_calendar.c)
target_link_libraries(test_calendar PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME calendar COMMAND test_calendar)
add_executable(test_icons tests/test_icons.c)
target_link_libraries(test_icons PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME icon_extent COMMAND test_icons)
add_executable(test_tooltips tests/test_tooltips.c)
target_link_libraries(test_tooltips PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME tooltips COMMAND test_tooltips)
add_executable(test_fonts tests/test_fonts.c)
target_link_libraries(test_fonts PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
target_include_directories(test_fonts PRIVATE src/ui)
add_test(NAME fonts_live COMMAND test_fonts ${CMAKE_CURRENT_SOURCE_DIR}/tests/fonts)
add_executable(test_linkwrite tests/test_linkwrite.c)
target_link_libraries(test_linkwrite PRIVATE exhaust_index exhaust_platform)
add_test(NAME link_format COMMAND test_linkwrite)

add_executable(test_display tests/test_display.c)
target_link_libraries(test_display PRIVATE exhaust_ui exhaust_markdown exhaust_settings)
add_test(NAME editor_display COMMAND test_display)

add_executable(test_smart tests/test_smart.c)
target_link_libraries(test_smart PRIVATE exhaust_ui exhaust_settings)
add_test(NAME smart_typing COMMAND test_smart)

add_executable(test_table_edit tests/test_table_edit.c)
target_link_libraries(test_table_edit PRIVATE exhaust_ui exhaust_markdown)
add_test(NAME table_edit COMMAND test_table_edit)
add_executable(test_shortcuts tests/test_shortcuts.c)
target_link_libraries(test_shortcuts PRIVATE exhaust_ui exhaust_platform)
add_test(NAME editing_shortcuts COMMAND test_shortcuts ${CMAKE_CURRENT_SOURCE_DIR}/docs/formats.md)
add_executable(test_rect tests/test_rect.c)
target_link_libraries(test_rect PRIVATE exhaust_ui)
add_test(NAME editing_rect COMMAND test_rect)
add_executable(test_findbar tests/test_findbar.c)
target_link_libraries(test_findbar PRIVATE exhaust_ui)
target_include_directories(test_findbar PRIVATE src/ui)
add_test(NAME editing_findbar COMMAND test_findbar)
add_executable(test_find_reading tests/test_find_reading.c)
target_link_libraries(test_find_reading PRIVATE exhaust_ui exhaust_markdown)
target_include_directories(test_find_reading PRIVATE src/ui)
add_test(NAME find_reading COMMAND test_find_reading)
add_executable(test_slash tests/test_slash.c)
target_link_libraries(test_slash PRIVATE exhaust_settings)
target_include_directories(test_slash PRIVATE include)
add_test(NAME editing_slash COMMAND test_slash)
add_executable(test_slash_editor tests/test_slash_editor.c)
target_link_libraries(test_slash_editor PRIVATE exhaust_ui exhaust_settings)
add_test(NAME editing_slash_editor COMMAND test_slash_editor)
add_executable(test_spell tests/test_spell.c)
target_link_libraries(test_spell PRIVATE exhaust_spell)
add_test(NAME spellcheck COMMAND test_spell)
add_executable(test_spell_editor tests/test_spell_editor.c)
target_link_libraries(test_spell_editor PRIVATE exhaust_ui exhaust_spell)
add_test(NAME spellcheck_editor COMMAND test_spell_editor)
add_test(NAME live_preview COMMAND test_live_preview ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md)

add_executable(test_incremental_tokenize tests/test_incremental_tokenize.c)
target_link_libraries(test_incremental_tokenize PRIVATE exhaust_ui exhaust_markdown)
add_test(NAME incremental_tokenize COMMAND test_incremental_tokenize ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md)

add_executable(test_reading tests/test_reading.c)
target_link_libraries(test_reading PRIVATE exhaust_markdown exhaust_platform)
add_test(NAME reading_mode COMMAND test_reading ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample_note.md ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/reading_sample.txt)

add_executable(test_reading_props tests/test_reading_props.c)
target_link_libraries(test_reading_props PRIVATE exhaust_markdown exhaust_platform)
add_test(NAME reading_props COMMAND test_reading_props)

add_executable(settings_child tests/settings_child.c)
target_link_libraries(settings_child PRIVATE exhaust_settings)
add_executable(test_settings_writethrough tests/test_settings_writethrough.c)
target_link_libraries(test_settings_writethrough PRIVATE exhaust_settings)
add_dependencies(test_settings_writethrough settings_child)
add_test(NAME settings_writethrough COMMAND test_settings_writethrough $<TARGET_FILE:settings_child>)

add_executable(test_vault_tree tests/test_vault_tree.c)
target_link_libraries(test_vault_tree PRIVATE exhaust_vault)
add_test(NAME vault_tree COMMAND test_vault_tree)

add_executable(test_panels tests/test_panels.c)
target_link_libraries(test_panels PRIVATE exhaust_ui)
add_test(NAME panels COMMAND test_panels)
add_executable(test_long_names tests/test_long_names.c)
target_link_libraries(test_long_names PRIVATE exhaust_ui)
add_test(NAME long_names COMMAND test_long_names)
add_executable(test_wrap tests/test_wrap.c)
target_link_libraries(test_wrap PRIVATE exhaust_ui)
add_test(NAME wrap COMMAND test_wrap)

add_executable(test_editor_cost tests/test_editor_cost.c)
target_link_libraries(test_editor_cost PRIVATE exhaust_ui)
add_test(NAME editor_cost COMMAND test_editor_cost)
add_executable(test_frame_budget tests/test_frame_budget.c)
target_link_libraries(test_frame_budget PRIVATE exhaust_ui exhaust_base)
add_test(NAME frame_budget COMMAND test_frame_budget)
if(NOT WIN32)
  add_test(NAME app_scripts COMMAND ${CMAKE_SOURCE_DIR}/tests/app_scripts.sh $<TARGET_FILE:exhaust>)
  # app_scripts is wait-dominated (scripted `wait`s: about 23 s of CPU in 300 s of wall time on an idle Linux machine), so its time grows with every case and with a slower runner (macOS timed out
  # at 300 s in the CI of W8); the timeout is there to catch a hung program, and 600 s still does (ISSUES 120). New real-program cases go in a script of their own (app_scripts_view.sh).
  set_tests_properties(app_scripts PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
  add_test(NAME app_scripts_view COMMAND ${CMAKE_SOURCE_DIR}/tests/app_scripts_view.sh $<TARGET_FILE:exhaust>)
  set_tests_properties(app_scripts_view PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
  add_test(NAME popout_windows COMMAND ${CMAKE_SOURCE_DIR}/tests/popout_scripts.sh $<TARGET_FILE:exhaust>)
  set_tests_properties(popout_windows PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
  add_test(NAME ui_no_blocking_calls COMMAND ${CMAKE_SOURCE_DIR}/tools/check_ui_blocking.sh)
endif()
# QA scenarios (docs/QA.md): the real program, headless, driven by name through the accessibility tree; each tests/qa/*.qa has a vault of its own.
# qa_run is portable C (SDL's process functions), so this runs on Windows as well.
add_executable(qa_run tools/qa_run.c)
target_link_libraries(qa_run PRIVATE SDL3::SDL3-static)
add_test(NAME qa_scenarios COMMAND qa_run $<TARGET_FILE:exhaust> ${CMAKE_SOURCE_DIR}/tests/qa)
set_tests_properties(qa_scenarios PROPERTIES RUN_SERIAL TRUE TIMEOUT 900 LABELS ui)
# The runner itself must report a check that fails, at its line (a runner that always passed would make qa_scenarios worthless).
add_test(NAME qa_runner_fails COMMAND qa_run $<TARGET_FILE:exhaust> ${CMAKE_SOURCE_DIR}/tests/qa_selftest)
set_tests_properties(qa_runner_fails PROPERTIES RUN_SERIAL TRUE TIMEOUT 120 LABELS ui PASS_REGULAR_EXPRESSION "QA FAIL at line 7")
add_executable(test_qa tests/test_qa.c)
target_link_libraries(test_qa PRIVATE exhaust_ui)
add_test(NAME qa_module COMMAND test_qa)
add_executable(test_explorer tests/test_explorer.c)
target_link_libraries(test_explorer PRIVATE exhaust_ui)
add_test(NAME explorer COMMAND test_explorer)
add_executable(test_tree_drag tests/test_tree_drag.c)
target_link_libraries(test_tree_drag PRIVATE exhaust_ui)
add_test(NAME tree_drag COMMAND test_tree_drag)
add_executable(test_title_scroll tests/test_title_scroll.c)
target_link_libraries(test_title_scroll PRIVATE exhaust_ui exhaust_markdown)
target_include_directories(test_title_scroll PRIVATE src/ui)
add_test(NAME title_scroll COMMAND test_title_scroll)

add_executable(test_shell_ui tests/test_shell_ui.c)
target_link_libraries(test_shell_ui PRIVATE exhaust_ui exhaust_theme)
add_test(NAME shell_ui COMMAND test_shell_ui)

add_executable(test_layouts tests/test_layouts.c)
target_link_libraries(test_layouts PRIVATE exhaust_workspace exhaust_buffer)
add_test(NAME layouts COMMAND test_layouts)

foreach(t file_safety write_failure watch_fallback watch_native recovery own_save_events)
  add_executable(test_${t} tests/test_${t}.c)
  target_link_libraries(test_${t} PRIVATE exhaust_notes)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

add_executable(autosave_child tests/autosave_child.c)
target_link_libraries(autosave_child PRIVATE exhaust_notes)
add_executable(test_autosave_crash tests/test_autosave_crash.c)
target_link_libraries(test_autosave_crash PRIVATE exhaust_notes)
add_dependencies(test_autosave_crash autosave_child)
add_test(NAME autosave_crash COMMAND test_autosave_crash $<TARGET_FILE:autosave_child>)

add_executable(test_shaping tests/test_shaping.c)
target_link_libraries(test_shaping PRIVATE exhaust_text)
add_test(NAME shaping COMMAND test_shaping ${CMAKE_CURRENT_SOURCE_DIR}/third_party/unicode
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/fonts)

add_executable(test_mermaid tests/test_mermaid.c)
target_link_libraries(test_mermaid PRIVATE exhaust_ui exhaust_render exhaust_diagram exhaust_text)
target_include_directories(test_mermaid PRIVATE src/ui)
add_test(NAME mermaid_basic COMMAND test_mermaid ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid)
add_test(NAME mermaid_more COMMAND test_mermaid ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/mermaid --more)

add_executable(test_slides tests/test_slides.c)
target_link_libraries(test_slides PRIVATE exhaust_markdown)
add_test(NAME slides COMMAND test_slides)

add_executable(test_format_converter tests/test_format_converter.c)
target_link_libraries(test_format_converter PRIVATE exhaust_index exhaust_platform)
add_test(NAME format_converter COMMAND test_format_converter)

add_executable(test_compose tests/test_compose.c)
target_link_libraries(test_compose PRIVATE exhaust_index exhaust_templates exhaust_platform)
add_test(NAME compose COMMAND test_compose)

add_executable(test_templates tests/test_templates.c)
target_link_libraries(test_templates PRIVATE exhaust_templates exhaust_vault exhaust_platform)
add_test(NAME dates_templates COMMAND test_templates)

add_executable(test_math tests/test_math.c)
target_link_libraries(test_math PRIVATE exhaust_ui exhaust_render exhaust_text)
target_include_directories(test_math PRIVATE src/ui)
add_test(NAME math COMMAND test_math)

add_executable(test_font_subset tests/test_font_subset.c)
target_link_libraries(test_font_subset PRIVATE exhaust_export exhaust_text exhaust_platform)
add_test(NAME font_subset COMMAND test_font_subset ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts)

add_executable(test_pdf_writer tests/test_pdf_writer.c)
target_link_libraries(test_pdf_writer PRIVATE exhaust_export exhaust_text exhaust_platform)
add_test(NAME pdf_writer COMMAND test_pdf_writer ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts)

add_executable(test_pdf_export tests/test_pdf_export.c)
target_link_libraries(test_pdf_export PRIVATE exhaust_export exhaust_text exhaust_platform)
add_test(NAME pdf_export COMMAND test_pdf_export ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/images)

add_executable(test_export_job tests/test_export_job.c)
target_link_libraries(test_export_job PRIVATE exhaust_export exhaust_buffer exhaust_text exhaust_platform SDL3::SDL3)
add_test(NAME export_job COMMAND test_export_job)

add_executable(test_import tests/test_import.c)
target_link_libraries(test_import PRIVATE exhaust_import exhaust_platform)
add_test(NAME importers COMMAND test_import)

add_executable(test_plugins tests/test_plugins.c)
target_link_libraries(test_plugins PRIVATE exhaust_plugins exhaust_settings exhaust_platform SDL3::SDL3-static)
add_test(NAME plugins COMMAND test_plugins)
add_executable(test_plugins_page tests/test_plugins_page.c)
target_link_libraries(test_plugins_page PRIVATE exhaust_ui exhaust_plugins exhaust_settings exhaust_platform)
add_test(NAME plugins_page COMMAND test_plugins_page)
set_tests_properties(plugins_page PROPERTIES TIMEOUT 120)
add_executable(test_stubs tests/test_stubs.c)
target_link_libraries(test_stubs PRIVATE exhaust_ui exhaust_settings exhaust_platform)
add_test(NAME stubs_disabled COMMAND test_stubs ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(test_attach tests/test_attach.c)
target_link_libraries(test_attach PRIVATE exhaust_import exhaust_platform)
add_test(NAME attach COMMAND test_attach)
set_tests_properties(plugins PROPERTIES TIMEOUT 120)

add_executable(test_font_cache tests/test_font_cache.c)
target_link_libraries(test_font_cache PRIVATE exhaust_text)
add_test(NAME font_cache COMMAND test_font_cache ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts)

add_executable(test_renderer_smoke tests/test_renderer_smoke.c)
target_link_libraries(test_renderer_smoke PRIVATE exhaust_render)
add_test(NAME renderer_smoke
  COMMAND test_renderer_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden)
set_tests_properties(renderer_smoke PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")

add_executable(test_render_geometry tests/test_render_geometry.c)
target_link_libraries(test_render_geometry PRIVATE exhaust_render)
add_test(NAME render_geometry COMMAND test_render_geometry)
set_tests_properties(render_geometry PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")

add_executable(test_click tests/test_click.c)
target_link_libraries(test_click PRIVATE exhaust_platform)
add_test(NAME click_count COMMAND test_click)

add_executable(test_text_fit tests/test_text_fit.c)
target_link_libraries(test_text_fit PRIVATE exhaust_render)
add_test(NAME text_fit COMMAND test_text_fit)
set_tests_properties(text_fit PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")

# Timing tests must not compete with other tests for the processor.
set_tests_properties(search_perf ui_not_blocked index_cold frame_budget graph_frame graph_perf graph_data PROPERTIES RUN_SERIAL TRUE)

# Importers (6e-v): Markdown, text, HTML, CSV and Textbundle sources into notes.
add_library(exhaust_import STATIC src/import/attach.c src/import/import.c src/import/csv.c src/import/zip.c src/import/html2md.c src/import/importjob.c)
target_include_directories(exhaust_import PUBLIC include)
target_link_libraries(exhaust_import PUBLIC exhaust_templates exhaust_markdown exhaust_vault exhaust_buffer exhaust_platform zlib_static SDL3::SDL3-static)

# Plugins (8b): Lua 5.4 (the core and the base, table, string, math, utf8 and coroutine libraries: no io, os, package or debug) in a sandbox.
add_library(lua_static STATIC
  third_party/lua/lapi.c third_party/lua/lauxlib.c third_party/lua/lbaselib.c third_party/lua/lcode.c third_party/lua/lcorolib.c third_party/lua/lctype.c
  third_party/lua/ldebug.c third_party/lua/ldo.c third_party/lua/ldump.c third_party/lua/lfunc.c third_party/lua/lgc.c third_party/lua/llex.c
  third_party/lua/lmathlib.c third_party/lua/lmem.c third_party/lua/lobject.c third_party/lua/lopcodes.c third_party/lua/lparser.c third_party/lua/lstate.c
  third_party/lua/lstring.c third_party/lua/lstrlib.c third_party/lua/ltable.c third_party/lua/ltablib.c third_party/lua/ltm.c third_party/lua/lundump.c
  third_party/lua/lutf8lib.c third_party/lua/lvm.c third_party/lua/lzio.c)
target_include_directories(lua_static PUBLIC third_party/lua)
# A plugin state may use 32 MB. With Lua's default stack of 1,000,000 slots, endless recursion used up the memory before Lua could raise
# "stack overflow", and the plugin was stopped instead of getting an error it can catch; 160,000 slots (2.5 MB) raise the error first.
target_compile_definitions(lua_static PUBLIC LUAI_MAXSTACK=160000)
if(NOT MSVC)
  target_compile_options(lua_static PRIVATE -w)
else()
  target_compile_definitions(lua_static PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(lua_static PRIVATE /wd4244 /wd4267 /wd4996 /wd4334)
endif()
add_library(exhaust_plugins STATIC src/plugins/manifest.c src/plugins/plugins.c)
target_include_directories(exhaust_plugins PUBLIC include)
target_link_libraries(exhaust_plugins PUBLIC lua_static exhaust_settings exhaust_ini exhaust_buffer exhaust_platform exhaust_core)

# Bug-hunting tests (tests/hunt): written to find bugs. Off by default; CI builds and runs them on Linux with a tenth of their random work (T3).
option(EXHAUST_HUNT_TESTS "Build the bug-hunting tests in tests/hunt (see tests/hunt/README.md)" OFF)
if(EXHAUST_HUNT_TESTS)
  add_subdirectory(tests/hunt)
endif()
