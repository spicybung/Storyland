include_guard(GLOBAL)

function(storyland_stage_halloween_assets target)
    set(directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/halloween")
    set(files "${directory}/pump.mdl" "${directory}/pump.xtx")
    set(zombie_files
        "${directory}/zombie/zombie-1.wav" "${directory}/zombie/zombie-4.wav"
        "${directory}/zombie/zombie-8.wav" "${directory}/zombie/zombie-12.wav"
        "${directory}/zombie/zombie-17.wav" "${directory}/zombie/zombie-18.wav")
    add_custom_target(${target}_halloween_assets
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/halloween"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${files} "$<TARGET_FILE_DIR:${target}>/assets/halloween"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/halloween/zombie"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${zombie_files} "$<TARGET_FILE_DIR:${target}>/assets/halloween/zombie"
        DEPENDS ${files} ${zombie_files}
        COMMENT "Staging the Halloween pumpkin model and textures"
        VERBATIM
    )
    add_dependencies(${target} ${target}_halloween_assets)
    install(FILES ${files} DESTINATION bin/assets/halloween)
    install(FILES ${zombie_files} DESTINATION bin/assets/halloween/zombie)
endfunction()
