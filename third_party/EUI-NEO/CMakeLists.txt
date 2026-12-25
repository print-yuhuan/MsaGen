# MsaGen desktop dependencies for Windows x64. Sources are bundled in this directory.
add_library(eui_zlib STATIC
  3rd/zlib-1.3.1/adler32.c 3rd/zlib-1.3.1/compress.c 3rd/zlib-1.3.1/crc32.c 3rd/zlib-1.3.1/deflate.c
  3rd/zlib-1.3.1/gzclose.c 3rd/zlib-1.3.1/gzlib.c 3rd/zlib-1.3.1/gzread.c 3rd/zlib-1.3.1/gzwrite.c
  3rd/zlib-1.3.1/inflate.c 3rd/zlib-1.3.1/infback.c 3rd/zlib-1.3.1/inftrees.c
  3rd/zlib-1.3.1/inffast.c 3rd/zlib-1.3.1/trees.c 3rd/zlib-1.3.1/uncompr.c 3rd/zlib-1.3.1/zutil.c)
target_include_directories(eui_zlib PUBLIC 3rd/zlib-1.3.1)
target_compile_definitions(eui_zlib PRIVATE _CRT_SECURE_NO_WARNINGS)

configure_file(3rd/libpng-1.6.43/scripts/pnglibconf.h.prebuilt pnglibconf.h COPYONLY)
add_library(png_static STATIC
  3rd/libpng-1.6.43/png.c 3rd/libpng-1.6.43/pngerror.c 3rd/libpng-1.6.43/pngget.c
  3rd/libpng-1.6.43/pngmem.c 3rd/libpng-1.6.43/pngpread.c 3rd/libpng-1.6.43/pngread.c
  3rd/libpng-1.6.43/pngrio.c 3rd/libpng-1.6.43/pngrtran.c 3rd/libpng-1.6.43/pngrutil.c
  3rd/libpng-1.6.43/pngset.c 3rd/libpng-1.6.43/pngtrans.c 3rd/libpng-1.6.43/pngwio.c
  3rd/libpng-1.6.43/pngwrite.c 3rd/libpng-1.6.43/pngwtran.c 3rd/libpng-1.6.43/pngwutil.c)
target_include_directories(png_static PUBLIC "${CMAKE_CURRENT_BINARY_DIR}" 3rd/libpng-1.6.43)
target_compile_definitions(png_static PRIVATE PNG_INTEL_SSE_OPT=0 _CRT_NONSTDC_NO_DEPRECATE
  _CRT_SECURE_NO_DEPRECATE)
target_link_libraries(png_static PRIVATE eui_zlib)

add_library(freetype STATIC
  3rd/freetype/src/autofit/autofit.c 3rd/freetype/src/base/ftbase.c 3rd/freetype/src/base/ftbbox.c
  3rd/freetype/src/base/ftbdf.c 3rd/freetype/src/base/ftbitmap.c 3rd/freetype/src/base/ftcid.c
  3rd/freetype/src/base/ftfstype.c 3rd/freetype/src/base/ftgasp.c 3rd/freetype/src/base/ftglyph.c
  3rd/freetype/src/base/ftgxval.c 3rd/freetype/src/base/ftinit.c 3rd/freetype/src/base/ftmm.c
  3rd/freetype/src/base/ftotval.c 3rd/freetype/src/base/ftpatent.c 3rd/freetype/src/base/ftpfr.c
  3rd/freetype/src/base/ftstroke.c 3rd/freetype/src/base/ftsynth.c 3rd/freetype/src/base/fttype1.c
  3rd/freetype/src/base/ftwinfnt.c 3rd/freetype/src/bdf/bdf.c 3rd/freetype/src/bzip2/ftbzip2.c
  3rd/freetype/src/cache/ftcache.c 3rd/freetype/src/cff/cff.c 3rd/freetype/src/cid/type1cid.c
  3rd/freetype/src/gzip/ftgzip.c 3rd/freetype/src/lzw/ftlzw.c 3rd/freetype/src/pcf/pcf.c
  3rd/freetype/src/pfr/pfr.c 3rd/freetype/src/psaux/psaux.c 3rd/freetype/src/pshinter/pshinter.c
  3rd/freetype/src/psnames/psnames.c 3rd/freetype/src/raster/raster.c 3rd/freetype/src/sdf/sdf.c
  3rd/freetype/src/sfnt/sfnt.c 3rd/freetype/src/smooth/smooth.c 3rd/freetype/src/svg/svg.c
  3rd/freetype/src/truetype/truetype.c 3rd/freetype/src/type1/type1.c
  3rd/freetype/src/type42/type42.c 3rd/freetype/src/winfonts/winfnt.c
  3rd/freetype/builds/windows/ftsystem.c 3rd/freetype/builds/windows/ftdebug.c)
target_include_directories(freetype PUBLIC 3rd/freetype/include)
target_compile_definitions(freetype PUBLIC FT_CONFIG_OPTION_USE_PNG
  PRIVATE FT2_BUILD_LIBRARY _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
target_link_libraries(freetype PRIVATE png_static)

add_library(glfw STATIC
  3rd/glfw/src/context.c 3rd/glfw/src/init.c 3rd/glfw/src/input.c 3rd/glfw/src/monitor.c
  3rd/glfw/src/platform.c 3rd/glfw/src/vulkan.c 3rd/glfw/src/window.c 3rd/glfw/src/egl_context.c
  3rd/glfw/src/osmesa_context.c 3rd/glfw/src/null_init.c 3rd/glfw/src/null_monitor.c
  3rd/glfw/src/null_window.c 3rd/glfw/src/null_joystick.c 3rd/glfw/src/win32_module.c
  3rd/glfw/src/win32_time.c 3rd/glfw/src/win32_thread.c 3rd/glfw/src/win32_init.c
  3rd/glfw/src/win32_joystick.c 3rd/glfw/src/win32_monitor.c 3rd/glfw/src/win32_window.c
  3rd/glfw/src/wgl_context.c)
target_include_directories(glfw PUBLIC 3rd/glfw/include PRIVATE 3rd/glfw/src)
target_compile_definitions(glfw PRIVATE _GLFW_WIN32 UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)

add_library(glad STATIC
  3rd/glad/src/glad.c)
target_include_directories(glad PUBLIC 3rd/glad/include)

add_library(eui_neo STATIC
  core/platform/async.cpp
  core/platform/native_bridge.c core/platform/performance_stats.cpp core/platform/platform.cpp
  core/render/image.cpp core/render/image_stream.cpp core/render/image_facade.cpp
  core/render/image_source.cpp core/render/primitive.cpp core/render/render_backend.cpp
  core/render/shadertoy.cpp core/render/shadertoy_primitive.cpp
  core/render/stb_image_impl.cpp core/render/text.cpp core/platform/tray_bridge.c
  core/window/window_backend.cpp core/window/window_input_backend.cpp
  core/render/opengl/opengl_backend.cpp core/render/opengl/opengl_image.cpp
  core/render/opengl/opengl_primitives.cpp core/render/opengl/opengl_shadertoy.cpp
  core/render/opengl/opengl_text.cpp core/platform/gesture_bridge.c core/platform/ime_bridge.c
 )
target_include_directories(eui_neo PUBLIC include . PRIVATE 3rd)
target_compile_definitions(eui_neo PUBLIC EUI_RENDER_BACKEND_OPENGL=1 NOMINMAX)
target_link_libraries(eui_neo PUBLIC glfw glad freetype opengl32 Threads::Threads
  PRIVATE winmm user32 imm32 pdh comdlg32)

foreach(target eui_zlib png_static freetype glfw glad eui_neo)
  target_compile_options(${target} PRIVATE /utf-8 /W0)
endforeach()
