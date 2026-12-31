# Check that the zfp command-line utility passes binary data through stdin and
# stdout unchanged (on Windows, they are in text mode unless told otherwise).
# Usage: cmake -DZFPCMD=<path to zfp utility> -DWORKDIR=<scratch directory> -P zfpcmd-stdio.cmake

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

# 256 int32 values whose bytes include carriage returns and Ctrl-Z.  The input
# has no line feeds, as file(WRITE) would turn them into CR LF on Windows.
set(data "")
foreach(i RANGE 1 256)
  math(EXPR a "${i} % 127")
  math(EXPR b "(${i} * 37) % 120 + 1")
  if(a EQUAL 0)
    set(a 1)
  elseif(a EQUAL 10)
    set(a 9)
  endif()
  if(b EQUAL 10)
    set(b 9)
  endif()
  string(ASCII 13 26 ${a} ${b} value)
  string(APPEND data "${value}")
endforeach()
file(WRITE "${WORKDIR}/in.raw" "${data}")

set(args -q -t i32 -1 256 -r 16)

function(run)
  execute_process(COMMAND "${ZFPCMD}" ${args} ${ARGN} WORKING_DIRECTORY "${WORKDIR}" RESULT_VARIABLE result)
  if(result)
    message(FATAL_ERROR "zfp ${ARGN} failed: ${result}")
  endif()
endfunction()

function(compare expected actual)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${WORKDIR}/${expected}" "${WORKDIR}/${actual}" RESULT_VARIABLE result)
  if(result)
    message(FATAL_ERROR "${actual} differs from ${expected}")
  endif()
endfunction()

# make sure the output files contain line feeds, which text mode would alter
# (checked on Windows only, as the bytes depend on the platform's byte order)
function(require_line_feed name)
  if(NOT CMAKE_HOST_WIN32)
    return()
  endif()
  file(READ "${WORKDIR}/${name}" hex HEX)
  if(NOT hex MATCHES "^(..)*0a")
    message(FATAL_ERROR "${name} has no line feed, so this test cannot detect text mode")
  endif()
endfunction()

# reference: compress and decompress from a file to files
run(-i in.raw -z ref.zfp -o ref.raw)
require_line_feed(ref.zfp)
require_line_feed(ref.raw)

# compress from stdin to stdout
run(-i - -z - INPUT_FILE "${WORKDIR}/in.raw" OUTPUT_FILE "${WORKDIR}/stdout.zfp")
compare(ref.zfp stdout.zfp)

# decompress from stdin to stdout
run(-z - -o - INPUT_FILE "${WORKDIR}/ref.zfp" OUTPUT_FILE "${WORKDIR}/stdout.raw")
compare(ref.raw stdout.raw)
