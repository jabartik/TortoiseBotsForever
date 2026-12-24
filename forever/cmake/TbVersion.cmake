# Writes TbVersionData.h: the module's release (VERSION.txt, written by the release job) and, in a git checkout, the commit it is
# built from. CMakeLists.txt runs it at configure and at every build:
#   cmake -DTB_SOURCE_DIR=<module folder> -DTB_OUTPUT=<header> -P TbVersion.cmake
# It never fails for want of git, of a checkout or of the network: what it cannot know stays empty.
cmake_minimum_required(VERSION 3.16)

set(TB_RELEASE "")
if(EXISTS "${TB_SOURCE_DIR}/VERSION.txt")
  file(STRINGS "${TB_SOURCE_DIR}/VERSION.txt" _tb_line LIMIT_COUNT 1)
  string(REGEX MATCH "[0-9A-Za-z._+-]+" TB_RELEASE "${_tb_line}")
  string(REGEX REPLACE "^v" "" TB_RELEASE "${TB_RELEASE}")
endif()

set(TB_COMMIT "")
set(TB_TAGGED 0)
set(TB_MODIFIED 0)
# Only a checkout of the module itself (.git is a folder in a clone, a file in a worktree or submodule). Without this git would
# answer for a repository above a source archive, such as the core's.
if(EXISTS "${TB_SOURCE_DIR}/.git")
  find_program(TB_GIT NAMES git)
  if(TB_GIT)
    execute_process(COMMAND "${TB_GIT}" -C "${TB_SOURCE_DIR}" rev-parse --short=10 HEAD
      RESULT_VARIABLE _tb_result OUTPUT_VARIABLE _tb_out OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_tb_result EQUAL 0 AND _tb_out MATCHES "^[0-9a-f]+$")
      set(TB_COMMIT "${_tb_out}")
      # A build from a release tag is one whose HEAD carries the tag of VERSION.txt.
      execute_process(COMMAND "${TB_GIT}" -C "${TB_SOURCE_DIR}" tag --points-at HEAD
        RESULT_VARIABLE _tb_result OUTPUT_VARIABLE _tb_out OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
      if(_tb_result EQUAL 0)
        string(REPLACE "\n" ";" _tb_tags "${_tb_out}")
        list(FIND _tb_tags "v${TB_RELEASE}" _tb_found)
        if(NOT _tb_found EQUAL -1)
          set(TB_TAGGED 1)
        endif()
      endif()
      # --no-optional-locks: a build never writes into the checkout it reads.
      execute_process(COMMAND "${TB_GIT}" --no-optional-locks -C "${TB_SOURCE_DIR}" status --porcelain --untracked-files=no
        RESULT_VARIABLE _tb_result OUTPUT_VARIABLE _tb_out OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
      if(_tb_result EQUAL 0 AND NOT _tb_out STREQUAL "")
        set(TB_MODIFIED 1)
      endif()
    endif()
  endif()
endif()

# configure_file rewrites the header only when its content changes, so an unchanged commit recompiles nothing.
configure_file("${CMAKE_CURRENT_LIST_DIR}/TbVersionData.h.in" "${TB_OUTPUT}" @ONLY)
