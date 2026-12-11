cmake_minimum_required(VERSION 3.25)

project("Videam"
    VERSION "0.1"
    DESCRIPTION "Multimedia stream composer"
    HOMEPAGE_URL "https://github.com/javidess/Videam"
    LANGUAGES CXX
)

include(GNUInstallDirs)

include(po/Translations.cmake)

find_package(FFMPEG REQUIRED)
find_package(wxWidgets REQUIRED COMPONENTS core base)

add_executable(Videam
    src/main.cpp
    src/app.cpp
    src/ui/main.cpp
    src/ui/helpers.cpp
    src/ui/binds.cpp
    src/ui/actions.cpp
    src/ui/view.cpp
    src/ui/project.cpp
    src/media/library.cpp
    src/media/composition.cpp
    src/media/lib/composer.cpp
    src/media/lib/probe.cpp
    src/document/fileconfig.cpp
)

if(WIN32)
    set_target_properties(Videam PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

add_dependencies(Videam VideamTranslations)
install(TARGETS Videam RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/generated")
configure_file(
    "${PROJECT_SOURCE_DIR}/include/build_info.h.in"
    "${PROJECT_BINARY_DIR}/generated/build_info.h"
    @ONLY
)

if(WIN32)
    configure_file(
        "${PROJECT_SOURCE_DIR}/resources/Translations.rc.in"
        "${PROJECT_BINARY_DIR}/generated/VideamTranslations.rc"
        @ONLY
    )
    target_sources(Videam PRIVATE
        resources/Videam.rc
        "${PROJECT_BINARY_DIR}/generated/VideamTranslations.rc"
    )
endif()

target_include_directories(Videam
    PRIVATE
        include
        "${PROJECT_BINARY_DIR}/generated"
        ${FFMPEG_INCLUDE_DIRS}
        ${wxWidgets_INCLUDE_DIRS}
)

target_link_libraries(Videam
    PRIVATE
        ${FFMPEG_LIBRARIES}
        ${wxWidgets_LIBRARIES}
)

target_compile_features(Videam PRIVATE cxx_std_20)

if(MINGW)
    target_compile_options(Videam PRIVATE
        -O3
        -finput-charset=UTF-8
        -fexec-charset=UTF-8
    )

    target_link_options(Videam PRIVATE
        -s
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()
