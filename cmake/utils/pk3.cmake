include_guard(GLOBAL)

if(NOT DEFINED PK3_ARCHIVE)
  if(WIN32)
    set(PK3_ARCHIVE ${CMAKE_SOURCE_DIR}/tools/7za.exe a -tzip)
  elseif(UNIX OR LINUX OR APPLE)
    set(PK3_ARCHIVE 7z a -tzip)
  else()
    message(FATAL_ERROR
      "ZIP compression program was not found for current system. Consider passing -DPK3_ARCHIVE to the Cmake with appropriate command to create .zip file."
    )
  endif()
endif()

message(STATUS
  "Using zip command: ${PK3_ARCHIVE} <args>."
)

function(add_pk3)
  cmake_parse_arguments(ARG "" "" "ASSETS_DIR;VM_DIR;VM_TARGETS;OUTPUT_DIRECTORY;PAK_NAME" ${ARGV})

  set(PK3_OUTPUT_DIR ${CMAKE_BINARY_DIR}/$<CONFIG>)

  if(ARG_OUTPUT_DIRECTORY)
    set(PK3_OUTPUT_DIR ${PK3_OUTPUT_DIR}/${ARG_OUTPUT_DIRECTORY})
  endif()

  add_custom_command(
    OUTPUT ${PK3_OUTPUT_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PK3_OUTPUT_DIR}
  )

  set(PK3_OUTPUT_FILE ${PK3_OUTPUT_DIR}/${ARG_PAK_NAME})

  if(ARG_VM_DIR)
    set(PK3_FILES_TO_PACK ${ARG_ASSETS_DIR}/* ./vm/)

    # files made by the build that go into folders of the assets (hud/): 7z takes no two
    # folders of one name in one call, so they are added by a second call from their own dir
    set(PK3_GEN_DIR ${CMAKE_BINARY_DIR}/pk3gen)
    set(PK3_GENERATE
      COMMAND ${CMAKE_COMMAND} -DHUD_DIR=${ARG_ASSETS_DIR}/hud -DOUT=${PK3_GEN_DIR}/hud/be_builtin.lst
              -P ${CMAKE_SOURCE_DIR}/cmake/utils/hud_list.cmake)
    set(PK3_ADD_GENERATED
      COMMAND ${CMAKE_COMMAND} -E chdir ${PK3_GEN_DIR} ${PK3_ARCHIVE} ${PK3_OUTPUT_FILE} hud/be_builtin.lst)

    set(PK3_DEPENDS
      ${ARG_VM_DIR}/vm/cgame.qvm
      ${ARG_VM_DIR}/vm/ui.qvm
      ${ARG_VM_TARGETS}
      qvm_tools)
  else()
    set(PK3_FILES_TO_PACK ${ARG_ASSETS_DIR}/*)
    set(PK3_GENERATE "")
    set(PK3_ADD_GENERATED "")

    set(PK3_DEPENDS "")
  endif()

  # We really want to ensure that pk3 always gets latest version of assets. As CMake
  # is unable to track folder contents change, we have to make pk3 every build.
  set(DUMMY_DEPENDENCY ${PK3_OUTPUT_DIR}/dummy.txt)

  add_custom_command(
    OUTPUT ${PK3_OUTPUT_FILE} ${DUMMY_DEPENDENCY}
    ${PK3_GENERATE}
    # a new pk3 each time: 7z only adds to an old one, so files gone from the assets would stay
    COMMAND ${CMAKE_COMMAND} -E rm -f ${PK3_OUTPUT_FILE}
    COMMAND
      ${PK3_ARCHIVE} ${PK3_OUTPUT_FILE} ${PK3_FILES_TO_PACK}
    ${PK3_ADD_GENERATED}
    COMMENT "Packing ${PK3_OUTPUT_FILE}"
    DEPENDS ${PK3_DEPENDS}
    WORKING_DIRECTORY ${ARG_VM_DIR}
  )

  add_custom_target(${ARG_PAK_NAME} ALL DEPENDS ${PK3_OUTPUT_FILE} ${DUMMY_DEPENDENCY})

  install(FILES ${PK3_OUTPUT_FILE} DESTINATION ${PK3_OUTPUT_DIR})
endfunction()