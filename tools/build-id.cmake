# The build ID: what About shows in parentheses after the version. As in Calc-U (its tools/build-id.cmake), and from the
# local git only: no release has to exist on GitHub.
#
#   <hash>        the commit is a release: it has the tag v<version>, or the version's CHANGELOG entry is dated
#                 (ReleaseIt sets the tag only after the build)
#   pre-<hash>    any other commit
#   <...>-dirty   with changes that are not committed
#   unknown       without git or outside a repository
#
#   cmake -DSOURCE=<repository> -DVERSION=<version> [-DHEADER=<file>] -P tools/build-id.cmake
#
# HEADER gets APP_BUILD_ID; it is written only when it changes, so that nothing is compiled in vain. Without it the ID is
# printed.
set(id unknown)
find_program(GIT git)
if(GIT)
  execute_process(COMMAND ${GIT} -C ${SOURCE} rev-parse --short HEAD
                  OUTPUT_VARIABLE hash OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE result ERROR_QUIET)
  if(result EQUAL 0)
    set(id ${hash})
    execute_process(COMMAND ${GIT} -C ${SOURCE} tag --points-at HEAD --list v${VERSION}
                    OUTPUT_VARIABLE tag OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    string(REPLACE "." "\\." version "${VERSION}")
    file(STRINGS ${SOURCE}/CHANGELOG.md dated REGEX "^## \\[${version}\\].*[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]")
    if(NOT tag AND NOT dated)
      set(id pre-${id})
    endif()
    execute_process(COMMAND ${GIT} -C ${SOURCE} diff --quiet HEAD RESULT_VARIABLE changed ERROR_QUIET)
    if(NOT changed EQUAL 0)
      set(id ${id}-dirty)
    endif()
  endif()
endif()

if(NOT HEADER)
  execute_process(COMMAND ${CMAKE_COMMAND} -E echo ${id})
  return()
endif()
set(text "// Made by tools/build-id.cmake at each build\n#define APP_BUILD_ID \"${id}\"\n")
set(old "")
if(EXISTS ${HEADER})
  file(READ ${HEADER} old)
endif()
if(NOT old STREQUAL text)
  file(WRITE ${HEADER} "${text}")
endif()
