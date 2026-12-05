function(storyland_stage_animation_assets target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DSTORYLAND_ANIMATION_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets/animations"
            "-DSTORYLAND_ANIMATION_DESTINATION=$<TARGET_FILE_DIR:${target}>/assets/animations"
            "-DSTORYLAND_ANIMATION_LOCK_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageAnimationAssets.cmake"
        COMMENT "Copying converted animation banks"
        VERBATIM
    )
endfunction()
