set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_SYSTEM_VERSION 10.0)

find_program(HADM_ZIG_EXECUTABLE NAMES zig REQUIRED)
find_program(HADM_LLVM_AR_EXECUTABLE NAMES llvm-ar REQUIRED)
find_program(HADM_LLVM_RANLIB_EXECUTABLE NAMES llvm-ranlib REQUIRED)
find_program(HADM_LLVM_WINDRES_EXECUTABLE NAMES llvm-windres REQUIRED)

get_filename_component(HADM_ZIG_BIN_DIR "${HADM_ZIG_EXECUTABLE}" DIRECTORY)
get_filename_component(HADM_ZIG_ROOT "${HADM_ZIG_BIN_DIR}" DIRECTORY)
set(HADM_ZIG_WINDOWS_HEADERS
    "${HADM_ZIG_ROOT}/lib/zig/libc/include/any-windows-any")
set(HADM_ZIG_WINDOWS_HEADER_ALIASES "${CMAKE_BINARY_DIR}/zig-windows-header-aliases")
file(MAKE_DIRECTORY "${HADM_ZIG_WINDOWS_HEADER_ALIASES}")

# Windows filesystems ignore case; Zig's bundled MinGW headers live on Linux.
foreach(header Windows.h Dxgi.h UIAutomation.h)
  string(TOLOWER "${header}" lowercase_header)
  if(EXISTS "${HADM_ZIG_WINDOWS_HEADERS}/${lowercase_header}"
     AND NOT EXISTS "${HADM_ZIG_WINDOWS_HEADER_ALIASES}/${header}")
    file(CREATE_LINK
      "${HADM_ZIG_WINDOWS_HEADERS}/${lowercase_header}"
      "${HADM_ZIG_WINDOWS_HEADER_ALIASES}/${header}"
      SYMBOLIC
    )
  endif()
endforeach()

set(HADM_ZIG_C_WRAPPER "${CMAKE_BINARY_DIR}/zig-cc")
file(WRITE "${HADM_ZIG_C_WRAPPER}"
  "#!/usr/bin/env bash\n"
  "args=()\n"
  "for arg in \"$@\"; do [[ \"$arg\" == \"--\" || \"$arg\" == \"-no-preprocess\" ]] || args+=(\"$arg\"); done\n"
  "exec \"${HADM_ZIG_EXECUTABLE}\" cc \"\${args[@]}\"\n"
)
file(CHMOD "${HADM_ZIG_C_WRAPPER}"
  PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

set(CMAKE_C_COMPILER "${HADM_ZIG_C_WRAPPER}")
set(CMAKE_C_COMPILER_TARGET "x86_64-windows-gnu")
set(CMAKE_CXX_COMPILER "${HADM_ZIG_EXECUTABLE}")
set(CMAKE_CXX_COMPILER_ARG1 "c++")
set(CMAKE_CXX_COMPILER_TARGET "x86_64-windows-gnu")
set(CMAKE_C_FLAGS_INIT "-I${HADM_ZIG_WINDOWS_HEADER_ALIASES}")
set(CMAKE_CXX_FLAGS_INIT "-I${HADM_ZIG_WINDOWS_HEADER_ALIASES} -Wno-error=date-time")
set(CMAKE_RC_COMPILER "${HADM_LLVM_WINDRES_EXECUTABLE}")
set(CMAKE_RC_FLAGS_INIT
    "--target=pe-x86-64 --preprocessor=${HADM_ZIG_EXECUTABLE} --preprocessor-arg=cc --preprocessor-arg=-target --preprocessor-arg=x86_64-windows-gnu --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED")
set(CMAKE_AR "${HADM_LLVM_AR_EXECUTABLE}")
set(CMAKE_RANLIB "${HADM_LLVM_RANLIB_EXECUTABLE}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

find_program(HADM_WINE64_EXECUTABLE NAMES wine64)
if(HADM_WINE64_EXECUTABLE)
  set(CMAKE_CROSSCOMPILING_EMULATOR "${HADM_WINE64_EXECUTABLE}" CACHE FILEPATH
      "Run Windows test executables under Wine")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
