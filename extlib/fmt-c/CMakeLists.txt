# fmt-c, a minimal version of fmtlib with only the C11 API.
# Used when we're using the system fmtlib, but it's older than 12.2.0.

# rom-properties: Allow CMake 3.5. (for Debian 8 ppc testing)
#cmake_minimum_required(VERSION 3.8...3.28)
cmake_minimum_required(VERSION 3.5...3.28)
# rom-properties: Disabled - include_guard() was added in CMake 3.10; Ubuntu 16.04 has CMake 3.5.1.
#include_guard(GLOBAL)

# Fallback for using newer policies on CMake <3.12.
if (${CMAKE_VERSION} VERSION_LESS 3.12)
  cmake_policy(VERSION ${CMAKE_MAJOR_VERSION}.${CMAKE_MINOR_VERSION})
endif ()

# Determine if fmt is built as a subproject (using add_subdirectory) or if it is
# the master project.
if (NOT DEFINED FMT_MASTER_PROJECT)
  set(FMT_MASTER_PROJECT OFF)
  # Checking project name is more reliable than checking source directories.
  if (NOT DEFINED PROJECT_NAME)
    set(FMT_MASTER_PROJECT ON)
    message(STATUS "CMake version: ${CMAKE_VERSION}")
  endif ()
endif ()

# Joins arguments and places the results in ${result_var}.
function (join result_var)
  set(result "")
  foreach (arg ${ARGN})
    set(result "${result}${arg}")
  endforeach ()
  set(${result_var}
      "${result}"
      PARENT_SCOPE)
endfunction ()

# Sets a cache variable with a docstring joined from multiple arguments:
#   set_verbose(<variable> <value> CACHE <type> <docstring>...)
# This allows splitting a long docstring for readability.
function (set_verbose variable value _cache type)
  join(doc ${ARGN})
  set(${variable}
      ${value}
      CACHE ${type} ${doc})
endfunction ()

# Set the default CMAKE_BUILD_TYPE to Release.
# This should be done before the project command since the latter can set
# CMAKE_BUILD_TYPE itself (it does so for nmake).
if (FMT_MASTER_PROJECT AND NOT CMAKE_BUILD_TYPE)
  set_verbose(
    CMAKE_BUILD_TYPE Release CACHE STRING
    "Choose the type of build, options are: None(CMAKE_CXX_FLAGS or "
    "CMAKE_C_FLAGS used) Debug Release RelWithDebInfo MinSizeRel.")
endif ()

project(FMT-C CXX)

add_library(fmt-c STATIC src/fmt-c.cc)
target_include_directories(fmt-c
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>/include
  PRIVATE ${Fmt_INCLUDE_DIRS}
  )
# rom-properties: c_std_xx features were added in CMake 3.8.
IF(CMAKE_VERSION VERSION_GREATER 3.7.99)
  target_compile_features(fmt-c INTERFACE c_std_11)
ENDIF(CMAKE_VERSION VERSION_GREATER 3.7.99)
if (MSVC)
  target_compile_options(fmt-c PUBLIC /Zc:preprocessor)
endif ()
target_link_libraries(fmt-c PUBLIC ${Fmt_LIBRARY})
add_library(fmt::fmt-c ALIAS fmt-c)

set_target_properties(fmt-c PROPERTIES PUBLIC_HEADER include/fmt/fmt-c.h)
