if(NOT DEFINED STORYLAND_ANIMATION_SOURCE OR NOT DEFINED STORYLAND_ANIMATION_DESTINATION OR
   NOT DEFINED STORYLAND_ANIMATION_LOCK_DIR)
    message(FATAL_ERROR "Animation asset staging requires source, destination, and lock directory.")
endif()

# The editor and standalone targets can share an output directory and finish
# linking in parallel. Serialize copies to the same destination.
string(SHA256 destination_hash "${STORYLAND_ANIMATION_DESTINATION}")
file(LOCK "${STORYLAND_ANIMATION_LOCK_DIR}/storyland-animations-${destination_hash}.lock"
    GUARD PROCESS TIMEOUT 120 RESULT_VARIABLE lock_result)
if(NOT lock_result STREQUAL "0")
    message(FATAL_ERROR "Could not lock animation asset staging: ${lock_result}")
endif()

execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${STORYLAND_ANIMATION_SOURCE}" "${STORYLAND_ANIMATION_DESTINATION}"
    RESULT_VARIABLE copy_result)
if(NOT copy_result EQUAL 0)
    message(FATAL_ERROR "Could not stage animation assets: ${copy_result}")
endif()
