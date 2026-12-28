cmake_minimum_required(VERSION 3.10)

project(NeuralPixel C)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4)
find_package(PNG REQUIRED)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(SDCPP_LIB_DIR "${CMAKE_SOURCE_DIR}/lib/sdcpp" CACHE PATH
    "Directory containing the compiled stable-diffusion shared library")

aux_source_directory(src SOURCES)
add_executable(neural_pixel ${SOURCES})

target_include_directories(neural_pixel PRIVATE ${CMAKE_SOURCE_DIR}/lib/sdcpp/include)
target_compile_definitions(neural_pixel PRIVATE SD_BUILD_SHARED_LIB)

if(WIN32)
    # Locate the runtime DLL (MSVC produces stable-diffusion.dll, MinGW/UCRT64 may produce libstable-diffusion.dll)
    find_file(SDCPP_DLL
        NAMES stable-diffusion.dll libstable-diffusion.dll
        PATHS "${SDCPP_LIB_DIR}"
        NO_DEFAULT_PATH
    )

    # Prefer an import library if present; MinGW/UCRT64 can also link directly against the DLL
    find_file(SDCPP_LINK_LIB
        NAMES stable-diffusion.lib libstable-diffusion.dll.a
        PATHS "${SDCPP_LIB_DIR}"
        NO_DEFAULT_PATH
    )
    if(NOT SDCPP_LINK_LIB AND MINGW AND SDCPP_DLL)
        set(SDCPP_LINK_LIB "${SDCPP_DLL}")
    endif()

    if(NOT SDCPP_DLL OR NOT SDCPP_LINK_LIB)
        message(FATAL_ERROR
            "Could not find stable-diffusion library in ${SDCPP_LIB_DIR}.\n"
            "Build stable-diffusion.cpp (commit 786ac39) with -DSD_BUILD_SHARED_LIBS=ON "
            "and place stable-diffusion.dll (and .lib if using MSVC) in ${SDCPP_LIB_DIR}."
        )
    endif()

    target_link_libraries(neural_pixel PRIVATE PkgConfig::GTK4 PNG::PNG "${SDCPP_LINK_LIB}" ole32 shell32 gdi32 uuid)

    # Windows has no RPATH: copy the DLL next to neural_pixel.exe
    add_custom_command(TARGET neural_pixel POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDCPP_DLL}"
            "$<TARGET_FILE_DIR:neural_pixel>"
    )
else()
    find_library(SDCPP_LIB
        NAMES stable-diffusion
        PATHS "${SDCPP_LIB_DIR}"
        NO_DEFAULT_PATH
    )
    if(NOT SDCPP_LIB)
        message(FATAL_ERROR
            "Could not find libstable-diffusion.so in ${SDCPP_LIB_DIR}.\n"
            "Build stable-diffusion.cpp (commit 786ac39) with -DSD_BUILD_SHARED_LIBS=ON "
            "and place libstable-diffusion.so in ${SDCPP_LIB_DIR}."
        )
    endif()

    target_link_libraries(neural_pixel PRIVATE PkgConfig::GTK4 PNG::PNG "${SDCPP_LIB}")
    set_target_properties(neural_pixel PROPERTIES
        BUILD_RPATH "$ORIGIN;$ORIGIN/lib/sdcpp;${SDCPP_LIB_DIR}"
        INSTALL_RPATH "$ORIGIN;$ORIGIN/lib/sdcpp"
    )
endif()

file(COPY resources/ DESTINATION ${CMAKE_BINARY_DIR}/resources)

