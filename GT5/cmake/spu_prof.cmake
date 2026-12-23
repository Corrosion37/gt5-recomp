# The busiest SPU jobs compiled with the counts of how often each of their branches runs (GT5_SPU_PROFILE, on;
# src/native/spu_prof.py says what the counts are and where they come from). Used by the Windows and Linux builds, after
# the lifted job files have their compile options and before the natives and the direct branches copy those:
#
#   gt5_spu_profile(<GT5 folder> <the lifted job files>...)
#
# adds -fprofile-instr-use=<build folder>/spu_prof/<image>.<contents>.profdata to the options of the images
# src/native/spu_prof.txt has counts for. The results are the same with and without; only the order and the copying of
# code differ. A compiler that does not take such a file (tried here) builds as before.
# -DGT5_SPU_PROFILE=OFF: no counts.
option(GT5_SPU_PROFILE "compile the busiest SPU jobs with recorded branch counts (src/native/spu_prof.txt)" ON)

function(gt5_spu_profile gt5dir)
    set(_py "${gt5dir}/src/native/spu_prof.py")
    set(_txt "${gt5dir}/src/native/spu_prof.txt")
    if(NOT GT5_SPU_PROFILE OR NOT ARGN OR NOT CMAKE_C_COMPILER_ID MATCHES "Clang" OR NOT EXISTS "${_py}" OR NOT EXISTS "${_txt}")
        message(STATUS "SPU profile:     off")
        return()
    endif()
    # python first: a Windows venv has no python3.exe, and the python3 Windows puts on the PATH only opens the Store
    find_program(GT5_PYTHON NAMES python python3
                 HINTS "${gt5dir}/../venv/Scripts" "${gt5dir}/../venv/bin")
    if(NOT GT5_PYTHON)
        message(STATUS "SPU profile:     off (no Python found)")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_py}" "${_txt}")
    set(_dir "${CMAKE_BINARY_DIR}/spu_prof")
    set(_imgs "")
    foreach(_in ${ARGN})
        get_filename_component(_d "${_in}" DIRECTORY)
        get_filename_component(_img "${_d}" NAME)
        list(APPEND _imgs ${_img})
        set(_src_${_img} "${_in}")
    endforeach()
    execute_process(COMMAND "${GT5_PYTHON}" "${_py}" "${_txt}" "${_dir}" ${_imgs}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _made ERROR_VARIABLE _err OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 120)
    if(NOT _rc STREQUAL "0" OR NOT _made)
        message(STATUS "SPU profile:     off (spu_prof.py: ${_rc})")
        return()
    endif()
    # does this compiler take it?
    list(GET _made 0 _first)
    file(WRITE "${_dir}/try.c" "int gt5_spu_prof_try(int a) { return a ? 3 : 4; }\n")
    execute_process(COMMAND "${CMAKE_C_COMPILER}" "-fprofile-instr-use=${_dir}/${_first}" -c "${_dir}/try.c" -o "${_dir}/try.obj"
        RESULT_VARIABLE _rc OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
    if(NOT _rc STREQUAL "0")
        message(STATUS "SPU profile:     off (this compiler does not read it)")
        return()
    endif()
    set(_n "")
    foreach(_f ${_made})
        string(REGEX REPLACE "\\..*" "" _img "${_f}")
        # the contents are in the file's name, so a changed profile is a changed command: it compiles again
        set_property(SOURCE "${_src_${_img}}" APPEND PROPERTY COMPILE_OPTIONS "-fprofile-instr-use=${_dir}/${_f}")
        list(APPEND _n ${_img})
    endforeach()
    string(REPLACE ";" " " _n "${_n}")
    message(STATUS "SPU profile:     ${_n}")
endfunction()
