function(bongo_cat_configure_embedded_cubism_assets)
  set(BONGO_CAT_ASSET_EXTRA_COMMANDS PARENT_SCOPE)
  if(NOT BONGO_CAT_CUBISM_ENABLED)
    return()
  endif()
  file(GLOB_RECURSE shader_inputs CONFIGURE_DEPENDS
    "${CUBISM_FRAMEWORK_PATH}/src/Rendering/OpenGL/Shaders/Standard/*")
  set(extra_commands
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CUBISM_FRAMEWORK_PATH}/src/Rendering/OpenGL/Shaders/Standard"
      "${BONGO_CAT_ASSET_STAGE}/assets/FrameworkShaders")
  set(hyw_default "${CMAKE_CURRENT_SOURCE_DIR}/../public/hyw/hyw_mirror")
  set(hyw_v4 "${CMAKE_CURRENT_SOURCE_DIR}/../public/hyw-v4/hyw_mirror")
  if(EXISTS "${hyw_v4}/hyw_mirror.model3.json" AND EXISTS "${hyw_v4}/hyw_mirror.moc3" AND
      EXISTS "${hyw_v4}/hyw_mirror.4096/texture_00.png" AND
      EXISTS "${hyw_v4}/hyw_mirror.4096/texture_01.png")
    set(hyw_default "${hyw_v4}")
  endif()
  set(BONGO_CAT_HYW_MODEL_DIR "${hyw_default}"
    CACHE PATH "Local hyw mirror model to embed when available")
  if(EXISTS "${BONGO_CAT_HYW_MODEL_DIR}/hyw_mirror.model3.json" AND
      EXISTS "${BONGO_CAT_HYW_MODEL_DIR}/hyw_mirror.moc3" AND
      EXISTS "${BONGO_CAT_HYW_MODEL_DIR}/hyw_mirror.4096/texture_00.png")
    file(GLOB_RECURSE hyw_inputs CONFIGURE_DEPENDS "${BONGO_CAT_HYW_MODEL_DIR}/*")
    list(APPEND shader_inputs ${hyw_inputs})
    list(APPEND extra_commands COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${BONGO_CAT_HYW_MODEL_DIR}" "${BONGO_CAT_ASSET_STAGE}/assets/models/hyw_mirror")
    target_compile_definitions(bongo_cat_core PUBLIC BONGO_CAT_HAS_HYW_DEFAULT=1)
    message(STATUS "Embedding the local hyw mirror model for personal use")
  endif()
  set(BONGO_CAT_ASSET_INPUTS ${BONGO_CAT_ASSET_INPUTS} ${shader_inputs} PARENT_SCOPE)
  set(BONGO_CAT_ASSET_EXTRA_COMMANDS ${extra_commands} PARENT_SCOPE)
endfunction()

function(bongo_cat_stage_cubism_assets target)
  if(APPLE)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E rm -f
      "$<TARGET_FILE_DIR:${target}>/assets/logo-mac.png"
      "$<TARGET_FILE_DIR:${target}>/assets/ui-icons.png"
      "$<TARGET_FILE_DIR:${target}>/assets/ui-symbols-1x.png"
      "$<TARGET_FILE_DIR:${target}>/assets/ui-symbols-4x.png")
  endif()
  if(NOT BONGO_CAT_CUBISM_ENABLED)
    return()
  endif()
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${BONGO_CAT_CUBISM_SDK}/Framework/src/Rendering/OpenGL/Shaders/Standard"
      "$<TARGET_FILE_DIR:${target}>/FrameworkShaders")
  if(UNIX AND NOT APPLE)
    install(DIRECTORY
      "${CUBISM_FRAMEWORK_PATH}/src/Rendering/OpenGL/Shaders/Standard/"
      DESTINATION assets/FrameworkShaders)
  endif()
endfunction()
