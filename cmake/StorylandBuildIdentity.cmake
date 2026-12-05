include_guard(GLOBAL)

function(storyland_collect_build_inputs source_root output_variable)
    file(GLOB_RECURSE inputs LIST_DIRECTORIES false RELATIVE "${source_root}"
        "${source_root}/src/*"
        "${source_root}/cmake/*"
        "${source_root}/assets/*"
        "${source_root}/data/*"
        "${source_root}/vendors/*"
        "${source_root}/android/*")
    file(GLOB launchers LIST_DIRECTORIES false RELATIVE "${source_root}"
        "${source_root}/build*.bat" "${source_root}/build*.ps1" "${source_root}/build*.sh"
        "${source_root}/setup*.bat" "${source_root}/setup*.ps1" "${source_root}/setup*.sh")
    list(APPEND inputs ${launchers})
    foreach(metadata IN ITEMS CMakeLists.txt STORYLAND_VERSION.txt BUILD_INFO.json
            vcpkg.json vcpkg-configuration.json)
        if(EXISTS "${source_root}/${metadata}")
            list(APPEND inputs "${metadata}")
        endif()
    endforeach()
    list(FILTER inputs EXCLUDE REGEX "(^|/)(\\.git|__pycache__|\\.pytest_cache|\\.mypy_cache|build|build-[^/]*|venv|\\.venv)/|\\.(pyc|pyo)$")
    list(REMOVE_DUPLICATES inputs)
    list(SORT inputs)
    set(${output_variable} "${inputs}" PARENT_SCOPE)
endfunction()

function(storyland_hash_build_inputs source_root output_id output_count)
    storyland_collect_build_inputs("${source_root}" inputs)
    set(contents "")
    foreach(relative_path IN LISTS inputs)
        file(SHA256 "${source_root}/${relative_path}" input_hash)
        string(APPEND contents "${relative_path}\t${input_hash}\n")
    endforeach()
    string(SHA256 source_id "${contents}")
    list(LENGTH inputs input_count)
    set(${output_id} "${source_id}" PARENT_SCOPE)
    set(${output_count} "${input_count}" PARENT_SCOPE)
endfunction()

function(storyland_initialize_build_identity)
    storyland_hash_build_inputs("${CMAKE_CURRENT_SOURCE_DIR}" source_id input_count)
    string(SUBSTRING "${source_id}" 0 12 short_id)
    set(STORYLAND_SOURCE_ID "${source_id}" PARENT_SCOPE)
    set(STORYLAND_SOURCE_ID_SHORT "${short_id}" PARENT_SCOPE)
    set(STORYLAND_BUILD_INPUT_COUNT "${input_count}" PARENT_SCOPE)
    message(STATUS "Storyland source: ${short_id} (${input_count} build input files)")
endfunction()

function(storyland_track_dependency_content target source_root)
    if(NOT TARGET ${target})
        return()
    endif()
    file(GLOB_RECURSE inputs LIST_DIRECTORIES false
        "${source_root}/*.c" "${source_root}/*.cc" "${source_root}/*.cpp" "${source_root}/*.cxx"
        "${source_root}/*.h" "${source_root}/*.hpp" "${source_root}/*.hxx"
        "${source_root}/*.inl" "${source_root}/*.inc" "${source_root}/*.cmake")
    list(APPEND inputs ${ARGN})
    list(REMOVE_DUPLICATES inputs)
    list(SORT inputs)
    set(contents "")
    foreach(input IN LISTS inputs)
        file(RELATIVE_PATH relative_path "${CMAKE_CURRENT_SOURCE_DIR}" "${input}")
        file(SHA256 "${input}" input_hash)
        string(APPEND contents "${relative_path}\t${input_hash}\n")
    endforeach()
    string(SHA256 dependency_id "${contents}")
    target_compile_definitions(${target} PRIVATE
        "STORYLAND_DEPENDENCY_INPUT_SHA256=\"${dependency_id}\"")
endfunction()

function(storyland_finalize_build_identity)
    # A changed compiler command invalidates MSBuild's tracked inputs even
    # when files extracted over an existing checkout have older timestamps.
    foreach(target IN ITEMS Storyland main storyland-voice-render storyland_subdivision_bridge storyland_compile_hlsl)
        if(TARGET ${target})
            target_compile_definitions(${target} PRIVATE
                "STORYLAND_BUILD_INPUT_SHA256=\"${STORYLAND_SOURCE_ID}\"")
        endif()
    endforeach()
    if(DEFINED STORYLAND_LUA_ROOT)
        storyland_track_dependency_content(storyland_lua "${STORYLAND_LUA_ROOT}/src")
    endif()
    if(DEFINED STORYLAND_OPENSUBDIV_ROOT)
        storyland_track_dependency_content(storyland_subdiv "${STORYLAND_OPENSUBDIV_ROOT}/opensubdiv")
    endif()
    storyland_track_dependency_content(storyland_imgui "${CMAKE_CURRENT_SOURCE_DIR}/vendors/imgui"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendors/storyland_imgui_config.h")

    if(TARGET Storyland)
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/storyland-build-$<CONFIG>.json"
            CONTENT "{\n  \"version\": \"${STORYLAND_APPLICATION_VERSION}\",\n  \"source_id\": \"${STORYLAND_SOURCE_ID}\",\n  \"source_id_short\": \"${STORYLAND_SOURCE_ID_SHORT}\",\n  \"build_input_count\": ${STORYLAND_BUILD_INPUT_COUNT},\n  \"configuration\": \"$<CONFIG>\"\n}\n")
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/storyland-executable-$<CONFIG>.txt"
            CONTENT "$<TARGET_FILE:Storyland>\n")
    endif()
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    if(NOT DEFINED STORYLAND_SOURCE_ROOT OR NOT IS_DIRECTORY "${STORYLAND_SOURCE_ROOT}")
        message(FATAL_ERROR "Set STORYLAND_SOURCE_ROOT to the extracted Storyland source folder.")
    endif()
    storyland_hash_build_inputs("${STORYLAND_SOURCE_ROOT}" source_id input_count)
    if(DEFINED STORYLAND_EXPECTED_SOURCE_ID AND NOT source_id STREQUAL STORYLAND_EXPECTED_SOURCE_ID)
        message(FATAL_ERROR "Source files changed during the build. Run build_msvc.bat again before using this executable.")
    endif()
    message(STATUS "Source content verified: ${source_id} (${input_count} build input files)")
endif()
