include_guard(GLOBAL)

function(storyland_stage_manuals target)
    set(manual_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/manuals")
    foreach(game IN ITEMS lcs vcs)
        foreach(page RANGE 1 24)
            if(page LESS 10)
                set(page_name "page_00${page}.png")
            else()
                set(page_name "page_0${page}.png")
            endif()
            if(NOT EXISTS "${manual_directory}/${game}/${page_name}")
                message(FATAL_ERROR "Required ${game} manual page is missing: ${page_name}")
            endif()
        endforeach()
    endforeach()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${manual_directory}" "$<TARGET_FILE_DIR:${target}>/assets/manuals"
        COMMENT "Copying the complete LCS and VCS manuals"
        VERBATIM
    )
    install(DIRECTORY "${manual_directory}" DESTINATION bin/assets)
endfunction()
