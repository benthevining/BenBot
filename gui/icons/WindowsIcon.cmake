# ======================================================================================
#
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
#
# ======================================================================================

include_guard (GLOBAL)

if (NOT WIN32)
    return ()
endif ()

include (SVGtoPNG)

find_program (IMAGEMAGICK_PROGRAM magick DOC "ImageMagick executable, used for creating .ico files")

add_feature_info (
    benbot_win_app_icon "IMAGEMAGICK_PROGRAM;INKSCAPE_PROGRAM"
    "Generating app icon for Windows (requires ImageMagick & inkscape)"
)

if (NOT (IMAGEMAGICK_PROGRAM AND INKSCAPE_PROGRAM))
    return ()
endif ()

# ImageMagick's own SVG reader on Windows delegates to inkscape in a way that fails, so we render
# the SVG to a PNG with inkscape first & then convert that to .ico
set (png_output "${CMAKE_CURRENT_BINARY_DIR}/icon_256.png")
set (ico_output "${CMAKE_CURRENT_BINARY_DIR}/icon.ico")
set (rc_output "${CMAKE_CURRENT_BINARY_DIR}/icon.rc")

# cmake-format: off
add_svg_to_png_command (
        INPUT  "${BENBOT_APP_ICON_SVG}"
        OUTPUT "${png_output}"
        OUT_WIDTH  256
        OUT_HEIGHT 256
        COMMENT "Generating PNG for Windows .ico file..."
)
# cmake-format: on

add_custom_command (
    OUTPUT "${ico_output}"
    COMMAND "${IMAGEMAGICK_PROGRAM}" "${png_output}" -define icon:auto-resize=256,128,64,48,32,16
            "${ico_output}"
    DEPENDS "${png_output}"
    COMMENT "Generating Windows .ico file..."
    VERBATIM USES_TERMINAL
)

# the .rc file references the .ico by absolute path, because resource compilers (e.g. llvm-rc) only
# search the .rc file's own directory for it
file (CONFIGURE OUTPUT "${rc_output}" CONTENT [[IDI_ICON1 ICON DISCARDABLE "@ico_output@"
]] @ONLY
)

set_source_files_properties ("${rc_output}" PROPERTIES OBJECT_DEPENDS "${ico_output}")

target_sources (benbot_gui PRIVATE "${rc_output}" "${ico_output}")
