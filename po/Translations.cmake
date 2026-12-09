find_program(MSGFMT_EXECUTABLE msgfmt REQUIRED)
find_program(MSGMERGE_EXECUTABLE msgmerge REQUIRED)
find_program(XGETTEXT_EXECUTABLE xgettext REQUIRED)

set(VIDEAM_TRANSLATION_LANGUAGES en es)

file(GLOB_RECURSE VIDEAM_TRANSLATABLE_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/include/*.h"
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
)

set(VIDEAM_TRANSLATION_OUTPUTS)
set(VIDEAM_TRANSLATION_RESOURCE_ENTRIES)
foreach(language IN LISTS VIDEAM_TRANSLATION_LANGUAGES)
    set(translationFile "${PROJECT_SOURCE_DIR}/po/${language}.po")
    set(compiledTranslation "${PROJECT_BINARY_DIR}/locale/${language}/LC_MESSAGES/videam.mo")

    if(WIN32)
        file(TO_CMAKE_PATH "${compiledTranslation}" translationResourcePath)
        string(APPEND VIDEAM_TRANSLATION_RESOURCE_ENTRIES
            "videam_${language} MOFILE \"${translationResourcePath}\"\n"
        )
    else()
        install(FILES "${compiledTranslation}" DESTINATION "${CMAKE_INSTALL_BINDIR}/locale/${language}/LC_MESSAGES")
    endif()

    add_custom_command(
        OUTPUT "${compiledTranslation}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${PROJECT_BINARY_DIR}/locale/${language}/LC_MESSAGES"
        COMMAND "${MSGFMT_EXECUTABLE}" --check "--output-file=${compiledTranslation}" "${translationFile}"
        DEPENDS "${translationFile}"
        VERBATIM
    )

    list(APPEND VIDEAM_TRANSLATION_OUTPUTS "${compiledTranslation}")
endforeach()

add_custom_target(VideamTranslations
    ALL DEPENDS ${VIDEAM_TRANSLATION_OUTPUTS}
)

add_custom_target(UpdateTranslations
    COMMAND "${XGETTEXT_EXECUTABLE}"
        --from-code=UTF-8
        --language=C++
        --keyword=_
        --keyword=wxPLURAL:1,2
        "--output=${PROJECT_SOURCE_DIR}/po/videam.pot"
        ${VIDEAM_TRANSLATABLE_FILES}
    COMMAND "${MSGMERGE_EXECUTABLE}" --update --backup=none
        "${PROJECT_SOURCE_DIR}/po/en.po"
        "${PROJECT_SOURCE_DIR}/po/videam.pot"
    COMMAND "${MSGMERGE_EXECUTABLE}" --update --backup=none
        "${PROJECT_SOURCE_DIR}/po/es.po"
        "${PROJECT_SOURCE_DIR}/po/videam.pot"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    VERBATIM
)
