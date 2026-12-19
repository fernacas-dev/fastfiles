cmake_minimum_required(VERSION 3.22)
project(FastFiles VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(FF_SANITIZERS "Enable ASan+UBSan" OFF)

# libfast (ventana/entrada X11 y fuentes FreeType, sin SDL). Por defecto se usa la
# copia del monorepo OSDEV; si está en otra carpeta, pase -DFF_LIBFAST_DIR=/ruta/libfast.
set(FF_LIBFAST_DIR "$ENV{HOME}/OSDEV/libfast" CACHE PATH
    "Carpeta de libfast (contiene su CMakeLists.txt)")
if(NOT TARGET fast-x11)
    if(NOT EXISTS "${FF_LIBFAST_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "No encuentro libfast en ${FF_LIBFAST_DIR}. Use -DFF_LIBFAST_DIR=/ruta/a/libfast")
    endif()
    get_filename_component(FF_MONOREPO "${FF_LIBFAST_DIR}/.." ABSOLUTE)
    if(EXISTS "${FF_MONOREPO}/cmake/FastDefaults.cmake")
        include("${FF_MONOREPO}/cmake/FastDefaults.cmake")
    endif()
    add_subdirectory("${FF_LIBFAST_DIR}" "${CMAKE_BINARY_DIR}/libfast")
endif()

set(FF_LIB_SOURCES
    src/app.c
    src/fs.c
    src/ui.c
    src/input.c
    src/config.c
    src/font.c
    src/gfx.c
    src/icons.c
)

add_executable(fastfiles src/main.c ${FF_LIB_SOURCES})

target_include_directories(fastfiles PRIVATE src)
target_compile_definitions(fastfiles PRIVATE _POSIX_C_SOURCE=200809L _DEFAULT_SOURCE)
target_link_libraries(fastfiles PRIVATE fast-x11 fast m)

target_compile_options(fastfiles PRIVATE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wformat=2 -Werror
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(fastfiles PRIVATE -O0 -g -fno-omit-frame-pointer)
else()
    target_compile_options(fastfiles PRIVATE -O2)
endif()

if(FF_SANITIZERS)
    target_compile_options(fastfiles PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(fastfiles PRIVATE -fsanitize=address,undefined)
endif()

# Tests
enable_testing()
add_executable(test_fs tests/test_fs.c src/fs.c src/config.c)
target_include_directories(test_fs PRIVATE src)
target_compile_definitions(test_fs PRIVATE _POSIX_C_SOURCE=200809L _DEFAULT_SOURCE)
target_compile_options(test_fs PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wformat=2 -Werror -O0 -g)
if(FF_SANITIZERS)
    target_compile_options(test_fs PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fs PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME fs_tests COMMAND test_fs)

# Prueba de la capa de aplicación: necesita una pantalla X11 (DISPLAY). Sin ella se omite.
add_executable(test_app tests/test_app.c ${FF_LIB_SOURCES})
target_include_directories(test_app PRIVATE src)
target_compile_definitions(test_app PRIVATE _POSIX_C_SOURCE=200809L _DEFAULT_SOURCE)
target_link_libraries(test_app PRIVATE fast-x11 fast m)
target_compile_options(test_app PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wformat=2 -Werror -O0 -g)
if(FF_SANITIZERS)
    target_compile_options(test_app PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_app PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME app_tests COMMAND test_app)

install(TARGETS fastfiles DESTINATION bin)
install(FILES fastfiles.desktop DESTINATION share/applications)
