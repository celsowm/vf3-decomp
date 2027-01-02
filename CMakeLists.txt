cmake_minimum_required(VERSION 3.20)
project(vf3decomp C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(VF3_NATIVE_PORT "Build the playable native game (vf3port)" OFF)
option(VF3_UPSCALED_HUD "Download larger pictures of the HUD's letters and gauges for vf3port" OFF)
# Always needed: vf3nativeview links SDL3 whatever the options.
find_package(SDL3 3.4 CONFIG QUIET)
if (NOT SDL3_FOUND)
    # No CMake package config: find the headers and the import library
    # directly (MSYS2's ucrt64 SDL3, or a plain install).
    find_path(SDL3_INCLUDE_DIR NAMES SDL3/SDL.h
              HINTS "$ENV{MSYS2_ROOT}/ucrt64/include" "C:/msys64/ucrt64/include")
    find_library(SDL3_LIBRARY NAMES SDL3 SDL3.dll
                 HINTS "$ENV{MSYS2_ROOT}/ucrt64/lib" "C:/msys64/ucrt64/lib")
    if (NOT SDL3_INCLUDE_DIR OR NOT SDL3_LIBRARY)
        message(FATAL_ERROR
                "SDL3 3.4 or newer required. Install it (MSYS2: pacman -S mingw-w64-ucrt-x86_64-sdl3) "
                "or point SDL3_INCLUDE_DIR and SDL3_LIBRARY at it.")
    endif()
    add_library(SDL3::SDL3 UNKNOWN IMPORTED)
    set_target_properties(SDL3::SDL3 PROPERTIES
                          IMPORTED_LOCATION "${SDL3_LIBRARY}"
                          INTERFACE_INCLUDE_DIRECTORIES "${SDL3_INCLUDE_DIR}")
endif()

if (VF3_NATIVE_PORT AND WIN32 AND NOT TARGET SDL3::SDL3-static)
    message(FATAL_ERROR
            "VF3_NATIVE_PORT requires the SDL3 static target so vf3port can run without SDL3.dll")
endif()

if (VF3_NATIVE_PORT AND WIN32)
    # The MSYS2 SDL3 static target currently names `iconv` as a plain library,
    # which resolves to libiconv's DLL import archive. Replace that one
    # dependency with the matching static archive so the release executable
    # does not acquire a hidden libiconv-2.dll runtime requirement.
    get_target_property(VF3_SDL3_STATIC_LINKS SDL3::SDL3-static
                        INTERFACE_LINK_LIBRARIES)
    set(VF3_SDL3_NEEDS_ICONV FALSE)
    foreach(VF3_SDL3_LINK IN LISTS VF3_SDL3_STATIC_LINKS)
        if (VF3_SDL3_LINK STREQUAL "iconv" OR
            VF3_SDL3_LINK STREQUAL "$<LINK_ONLY:iconv>")
            set(VF3_SDL3_NEEDS_ICONV TRUE)
        endif()
    endforeach()
    if (VF3_SDL3_NEEDS_ICONV)
        get_target_property(VF3_SDL3_STATIC_LOCATION SDL3::SDL3-static
                            IMPORTED_LOCATION_RELEASE)
        if (NOT VF3_SDL3_STATIC_LOCATION)
            get_target_property(VF3_SDL3_STATIC_LOCATION SDL3::SDL3-static
                                IMPORTED_LOCATION)
        endif()
        get_filename_component(VF3_SDL3_STATIC_DIR
                               "${VF3_SDL3_STATIC_LOCATION}" DIRECTORY)
        find_file(VF3_ICONV_STATIC_ARCHIVE NAMES libiconv.a
                  PATHS "${VF3_SDL3_STATIC_DIR}"
                        "$ENV{MSYS2_ROOT}/ucrt64/lib"
                        "C:/msys64/ucrt64/lib"
                  NO_DEFAULT_PATH)
        if (NOT VF3_ICONV_STATIC_ARCHIVE)
            message(FATAL_ERROR
                    "The selected SDL3 static library needs iconv, but libiconv.a was not found")
        endif()
        list(REMOVE_ITEM VF3_SDL3_STATIC_LINKS "iconv" "$<LINK_ONLY:iconv>")
        list(APPEND VF3_SDL3_STATIC_LINKS "${VF3_ICONV_STATIC_ARCHIVE}")
        set_property(TARGET SDL3::SDL3-static PROPERTY
                     INTERFACE_LINK_LIBRARIES "${VF3_SDL3_STATIC_LINKS}")
    endif()
endif()

# Asset-only runtime boundary for the source-level decomp port.  This archive
# contains extracted game data, never a guest executable, firmware, boot state,
# or optical-disc image.  The reader depends on nothing else.
add_library(vf3assetpack STATIC src/assets/asset_pack.c)
target_include_directories(vf3assetpack PUBLIC src/assets)
add_executable(vf3assetcheck tests/asset_pack_replay.c)
target_link_libraries(vf3assetcheck PRIVATE vf3assetpack)
# The game's music as WAV, by fighter or stage (tools/vf3music.c).
add_executable(vf3music tools/vf3music.c src/media/stage_music.c src/media/dtpk.c
    src/media/dtpk_player.c src/media/aica_adpcm.c src/sys/aica_mixer.c
    src/sys/aica_model.c src/native/arcade.c)
target_include_directories(vf3music PRIVATE src src/media)
if (NOT WIN32)
    target_link_libraries(vf3music PRIVATE m)
endif()
add_executable(vf3dtpk tests/dtpk_replay.c src/media/dtpk.c)
target_include_directories(vf3dtpk PRIVATE src/media)
target_link_libraries(vf3dtpk PRIVATE vf3assetpack)
add_executable(vf3polassets tests/pol_asset_tables_replay.c src/media/pol.c src/media/pvr_texture.c)
target_include_directories(vf3polassets PRIVATE src/media)
add_executable(vf3polmesh tests/pol_mesh_replay.c src/media/pol.c src/media/pol_mesh.c)
target_include_directories(vf3polmesh PRIVATE src/media)

# The source-level match state is ordinary C with semantic controls.  It does
# not link the guest runtime or the reverse-engineering core.
add_library(vf3nativegame STATIC
    src/native/fight.c
    src/native/fight_combat.c
    src/native/fight_cpu.c
    src/native/fight_input.c
    src/native/fight_movement.c
    src/native/fight_pose.c
    src/native/collision.c
    src/native/matrix.c
    src/native/motion.c
    src/native/motion_vectors.c
    src/native/pose_blend.c
    src/native/pose_data.c
    src/native/voice_sample.c
    src/media/aica_adpcm.c
    src/media/dtpk.c
    src/media/stage_music.c
    src/media/mt.c
    src/media/pol.c
    src/media/pol_mesh.c
    src/media/title_records.c
    src/media/pvr_texture.c)
target_include_directories(vf3nativegame PUBLIC src/native src/media)
add_executable(vf3nativefight tests/native_fight_replay.c)
target_link_libraries(vf3nativefight PRIVATE vf3nativegame SDL3::SDL3)
add_executable(vf3mtasset tests/mt_asset_replay.c)
target_link_libraries(vf3mtasset PRIVATE vf3nativegame vf3assetpack)
add_executable(vf3titledata tests/title_records_replay.c)
target_link_libraries(vf3titledata PRIVATE vf3nativegame vf3assetpack)
add_executable(vf3mtmotiondump tools/mt_motion_dump.c)
target_link_libraries(vf3mtmotiondump PRIVATE vf3nativegame vf3assetpack)
add_executable(vf3nativemotion tests/native_motion_replay.c
    src/native/matrix.c src/native/motion.c src/media/mt.c src/native/mt_play.c)
target_include_directories(vf3nativemotion PRIVATE src/native src/media src/native)
add_executable(vf3nativematrix tests/native_matrix_replay.c src/native/matrix.c)
target_include_directories(vf3nativematrix PRIVATE src/native)
add_library(vf3nativeview STATIC
    src/native/fighter_view.c
    src/native/fighter_raster.c
    src/native/stage_view.c
    src/native/fight_camera.c
    src/native/akira_parts.c
    src/native/wolf_parts.c
    src/native/aim_math.c
    src/native/motion_aim.c
    src/native/motion_pose.c
    src/native/motion_preview_rig.c
    src/native/halfword_frame.c
    src/native/aim_midpoints.c
    src/native/matrix_basis.c
    src/native/facing_update.c
    src/native/seven_pass.c
    src/native/pose_orchestration.c
    src/native/pose_turns.c
    src/native/ring_probe.c
    src/native/rot_pair.c
    src/native/state_rotate.c
    src/native/state_resolve.c
    src/native/wall_band.c
    src/native/steer_flags.c
    src/native/anim_channels.c
    src/native/glyph_quad.c
    src/native/wall_flags.c
    src/native/record_select.c
    src/native/record_sweep.c
    src/native/fighter_refresh.c
    src/native/flush.c
    src/native/joint_chain.c
    src/native/bone_pose.c
    src/native/submit_object.c
    src/native/tri_strip.c
    src/native/display_list.c
    src/native/poly_clip_walk.c
    src/native/triangle_clip_walk.c
    src/native/display_node_m3.c
    src/native/display_node_m2.c
    src/native/point_wrap.c
    src/native/pose_post.c
    src/native/capsule_chain.c
    src/native/body_capsule.c
    src/native/hitbox_overlap.c
    src/native/chain_frames.c
    src/native/glyph_cache.c
    src/native/max_walk.c
    src/native/scene_walk.c
    src/native/slot_claim.c
    src/native/table_probe.c
    src/native/cpu_ai.c
    src/native/cpu_ai_decide.c
    src/native/cpu_ai_level.c
    src/native/cpu_ai_guest.c
    src/native/recovery_frames.c
    src/native/motion_header.c
    src/native/motion_phase.c
    src/native/motion_script.c
    src/native/move_script.c
    src/native/move_task.c
    src/native/motion_install.c
    src/native/motion_advance.c
    src/native/retail_motion.c
    src/native/retail_cpu.c
    src/native/arcade.c
    src/native/settings.c
    src/native/records.c
    src/native/training.c
    src/native/team.c
    src/native/pair_flags.c
    src/native/body_push.c
    src/native/fight_push.c
    src/native/counter_select.c
    src/native/byte_color.c
    src/native/tenpp_fill.c
    src/native/fdiv.c
    src/native/vmu_cmd_name.c
    src/native/midpoint_angles.c
    src/native/bit_alloc.c
    src/native/pack_expand.c
    src/native/mode_index.c
    src/native/table_grow.c
    src/native/byte_decode.c
    src/native/state_advance.c
    src/native/range_init.c
    src/native/clamp_pair.c
    src/native/counter_advance.c
    src/native/record_kind.c
    src/native/record_copy.c
    src/native/status_flags.c
    src/native/entry_copy.c
    src/native/float_table.c
    src/native/state_flag.c
    src/native/range_flag.c
    src/native/pair_verdict.c
    src/native/scale_step.c
    src/native/float_scale.c
    src/native/band_probe.c
    src/native/move_cap.c
    src/native/byte_decode.c
    src/native/node_rotate.c
    src/native/state_ladder.c
    src/native/count_leading.c
    src/native/word_copy.c
    src/native/negate_copy.c
    src/native/strlen.c
    src/native/record_flag40.c
    src/native/scene_clear_flag.c
    src/native/matrix_io.c
    src/native/matrix_copy.c
    src/native/matrix_scale.c
    src/native/matrix_push.c
    src/native/matrix_pop.c
    src/native/matrix_load_wxyz.c
    src/native/mem_fill.c
    src/native/xf_store.c
    src/native/matrix_set_translation.c
    src/native/xmtrx_identity.c
    src/native/xmtrx_transpose.c
    src/native/world_reset.c
    src/native/bone_transforms.c
    src/native/axis_angle_matrix.c
    src/native/edge_probe.c
    src/native/negate_run.c
    src/native/float_to_short.c
    src/native/tri_winding.c
    src/native/terrain_quad_test.c
    src/native/matrix_op_dispatch.c
    src/native/uncached_call.c
    src/native/gd_service_stub.c
    src/native/table_getter.c
    src/native/node_query.c
    src/native/node_handler.c
    src/native/record_match.c
    src/native/record_lookup.c
    src/native/byte_sink.c
    src/native/gate_dispatch.c
    src/native/slot_pass.c
    src/native/id_bytes_submit.c
    src/native/text_cursor.c
    src/native/node_pass.c
    src/native/scene_link.c
    src/native/frame_call.c
    src/native/scene_slot.c
    src/native/handler_list.c
    src/native/timecode_digits.c
    src/native/queue_flush.c
    src/native/record_state_walk.c
    src/native/slot_scan.c
    src/native/call_stack_arg.c
    src/native/trampoline_3ecb0.c
    src/native/trampoline_a7662.c
    src/native/gd_status_wrapper.c
    src/native/loader_check_dispatch.c
    src/native/loader_dispatch_5238.c
    src/native/gd_exec_server_wrapper.c
    src/native/vtable_trampoline.c
    src/native/task_sched.c
    src/native/fight_tick_driver.c
    src/native/motion_state_exec.c
    src/native/vec_shift.c
    src/native/color_pack.c
    src/native/atan_turn.c
    src/native/corner_fan.c
    src/native/atan_table.c
    src/native/sin_cos.c
    src/native/vec_offset.c
    src/native/vec3_sub.c
    src/native/vec_add_pair.c
    src/native/terrain_flat.c
    src/native/terrain_wrap.c
    src/native/scaled_vec_add.c
    src/native/segment_delta.c
    src/native/vec_lerp21.c
    src/native/extent_flip.c
    src/native/extent_list.c
    src/native/record_run.c
    src/native/pass_prep.c
    src/native/matrix_concat_pair.c
    src/native/matrix_premul.c
    src/native/matrix_concat.c
    src/native/matrix_concat_save.c
    src/native/rotation_xmtrx.c
    src/native/xform_vector.c
    src/native/matrix_invert_scaled.c
    src/native/matrix_rotate_sc.c
    src/native/matrix_rotate_x.c
    src/native/matrix_rotate_y.c
    src/native/matrix_rotate_z.c
    src/native/matrix_translate_by.c
    src/native/vertex_classify.c
    src/native/vertex_lit.c
    src/native/strip_vertex_lit.c
    src/native/strip_light.c
    src/native/matrix_invert_rigid.c
    src/native/axis_extract.c
    src/native/project_verts.c
    src/native/cache_wb_stub.c
    src/native/empty_rts.c
    src/native/clip_near_triangle.c
    src/native/clip_edge.c
    src/native/clip_emit_slot.c
    src/native/vertex_emit_ring.c
    src/native/quad_strip.c
    src/native/matrix_frame.c
    src/native/poly_header_sq.c
    src/native/frame_counter_step.c
    src/native/mem_move.c
    src/native/div_helpers.c
    src/native/aim_step.c
    src/native/motion_state_check.c
    src/native/pointer_chase.c
    src/native/clamp_cell.c
    src/native/queue_ops.c
    src/native/pool_alloc.c
    src/native/sprite_rect_a.c
    src/native/sprite_rect_b.c
    src/native/sprite_quad.c
    src/native/tex_cell_load.c
    src/native/push_offset.c
    src/native/float_blend.c
    src/native/format_int.c
    src/native/quad_node.c
    src/native/record_state_get.c
    src/native/vertex_writer.c
    src/native/vertex_emit.c
    src/native/vertex_emit_sq.c
    src/native/color_unpack.c
    src/native/terrain_plane_hit.c
    src/native/terrain_region.c
    src/native/terrain_ext.c
    src/native/terrain_height.c
    src/native/terrain_probe.c
    src/native/xform_point.c
    src/native/matrix_wrappers.c
    src/native/pose_blend_full.c
    src/native/state_checker.c
    src/native/vertex_light.c
    src/native/render_callback_stub.c
    src/native/unit_triple.c
    src/native/sphere.c)
target_include_directories(vf3nativeview PUBLIC src/native src/media PRIVATE src)

if (VF3_NATIVE_PORT AND WIN32)
    target_link_libraries(vf3nativeview PUBLIC vf3nativegame SDL3::SDL3-static)
else()
    target_link_libraries(vf3nativeview PUBLIC vf3nativegame SDL3::SDL3)
endif()
if (WIN32)
    set(vf3_compute_shader "${CMAKE_CURRENT_SOURCE_DIR}/src/native/fighter_raster_d3d11.hlsl")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${vf3_compute_shader}")
    file(READ "${vf3_compute_shader}" vf3_compute_shader_hex HEX)
    string(REGEX REPLACE "(..)" "0x\\1," vf3_compute_shader_bytes "${vf3_compute_shader_hex}")
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/vf3_compute_shader.inc"
        CONTENT "${vf3_compute_shader_bytes}\n")
    target_sources(vf3nativeview PRIVATE src/native/fighter_raster_d3d11.c)
    set_property(SOURCE src/native/fighter_raster_d3d11.c APPEND PROPERTY
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(vf3nativeview PRIVATE d3dcompiler)
endif()
add_executable(vf3nativeviewtest tests/native_view_replay.c tests/native_view_support.c
    tests/native_view_title.c tests/native_view_stage.c tests/native_view_fighter.c
    tests/native_view_motion.c src/host/native_port_hud.c)
target_include_directories(vf3nativeviewtest PRIVATE src/host)
target_link_libraries(vf3nativeviewtest PRIVATE vf3nativeview vf3assetpack)
add_executable(vf3attacktravel tests/attack_travel_replay.c)
target_link_libraries(vf3attacktravel PRIVATE vf3nativeview)
add_executable(vf3nativemotionvectors tests/native_motion_vectors_replay.c)
target_link_libraries(vf3nativemotionvectors PRIVATE vf3nativegame)
add_executable(vf3nativemotionpose tests/native_motion_pose_replay.c)
target_link_libraries(vf3nativemotionpose PRIVATE vf3nativeview)
add_executable(vf3nativemotionrow0 tests/native_motion_row0_replay.c)
target_link_libraries(vf3nativemotionrow0 PRIVATE vf3nativeview)
add_executable(vf3nativemotionaim tests/native_motion_aim_replay.c)
target_link_libraries(vf3nativemotionaim PRIVATE vf3nativeview)

add_executable(vf3nativeposekind tests/native_pose_kind_replay.c)
target_link_libraries(vf3nativeposekind PRIVATE vf3nativeview)

option(VF3_ASSET_BUNDLE "Pack extracted game data for the native C port" ON)
# Emulator captures are never needed to build (AGENTS.md).
option(VF3_TITLE_CAPTURES "Add the opening's hair and cloth tracks from local emulator captures" OFF)
if (VF3_ASSET_BUNDLE)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(VF3_EXTRACTED_ASSETS "${CMAKE_SOURCE_DIR}/extract/gamedata")
    set(VF3_ASSET_ARCHIVE "${CMAKE_BINARY_DIR}/vf3_assets.vfa")
    set(VF3_ASSET_MANIFEST "${CMAKE_BINARY_DIR}/vf3_assets.vfa.json")
    if (Python3_Interpreter_FOUND AND EXISTS "${VF3_EXTRACTED_ASSETS}/ANAUNCE.BIN")
        file(GLOB VF3_ASSET_INPUTS CONFIGURE_DEPENDS "${VF3_EXTRACTED_ASSETS}/*")
        add_custom_command(
            OUTPUT "${VF3_ASSET_ARCHIVE}" "${VF3_ASSET_MANIFEST}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/pack_assets.py"
                    --source "${VF3_EXTRACTED_ASSETS}"
                    --output "${VF3_ASSET_ARCHIVE}"
                    --manifest "${VF3_ASSET_MANIFEST}"
            DEPENDS "${CMAKE_SOURCE_DIR}/tools/pack_assets.py" ${VF3_ASSET_INPUTS}
            COMMENT "Packing extracted VF3 game assets (no executable or disc image)"
            VERBATIM)
        add_custom_target(vf3_asset_bundle DEPENDS "${VF3_ASSET_ARCHIVE}" "${VF3_ASSET_MANIFEST}")
    else()
        message(STATUS "VF3 asset bundle: extracted data unavailable; provide extract/gamedata/ANAUNCE.BIN")
    endif()
endif()

if (TARGET vf3_asset_bundle)
    add_dependencies(vf3nativeviewtest vf3_asset_bundle)
    add_dependencies(vf3mtasset vf3_asset_bundle)
    add_dependencies(vf3dtpk vf3_asset_bundle)
endif()

# Standalone native port.  Its only runtime inputs are SDL and the offline
# asset archive.
if (VF3_NATIVE_PORT)
    add_library(vf3dtpkplayer STATIC src/media/dtpk_player.c
        src/sys/aica_mixer.c src/sys/aica_model.c)
    target_include_directories(vf3dtpkplayer PUBLIC src/media PRIVATE src)
    target_link_libraries(vf3dtpkplayer PRIVATE vf3nativegame)
    add_executable(vf3port src/host/native_port_sdl3.c src/host/native_port_audio.c
        src/host/native_port_sound.c
        src/host/native_port_assets.c src/host/native_port_title_assets.c src/host/native_port_title_scene.c
        src/host/native_port_input.c src/host/native_port_moves.c src/host/native_port_options.c
        src/host/native_port_presentation.c
        src/host/native_port_retail.c src/host/native_port_movelist.c
        src/host/native_port_hud.c src/host/native_port_sprites.c
        src/host/native_port_title_card.c src/host/native_port_menu.c src/host/native_port_select.c
        src/host/native_port_settings.c src/host/native_port_records.c
        src/host/native_port_stage_select.c src/host/native_port_movie.c src/media/adx.c
        src/host/native_port_cells.c src/host/native_port_training.c)
    target_include_directories(vf3port SYSTEM PRIVATE third_party/pl_mpeg)
    target_link_libraries(vf3port PRIVATE vf3retailfight vf3nativeview vf3assetpack vf3dtpkplayer)
    if (VF3_UPSCALED_HUD)
        # Two pages of https://imgur.com/a/e9Q68i3.  The game's own pages stay in
        # use where there is none, and cut these out of their background.
        foreach (picture "messages MmfeSmo 8a57f605752cd6a6c5ccf7415bf57dbcfa55cfef5e141d7db4f5480b4fc88492"
                         "digits MYplCHk 2dc932c9b92a23989bb18f13093e932e9da6257fa48509791c36e95771090279")
            separate_arguments(picture)
            list(GET picture 0 name)
            list(GET picture 1 id)
            list(GET picture 2 hash)
            file(DOWNLOAD "https://i.imgur.com/${id}.png" "${CMAKE_BINARY_DIR}/upscaled_hud/${name}.png"
                 EXPECTED_HASH SHA256=${hash} TLS_VERIFY ON)
        endforeach()
        target_compile_definitions(vf3port PRIVATE VF3_UPSCALED_HUD)
    endif()

    add_executable(vf3motionpairaudit tools/native_motion_pair_audit.c src/host/native_port_assets.c)
    target_include_directories(vf3motionpairaudit PRIVATE src/host)
    target_link_libraries(vf3motionpairaudit PRIVATE vf3nativeview vf3assetpack)
    add_executable(vf3nativeinputtest tests/native_port_input_replay.c src/host/native_port_input.c)
    target_include_directories(vf3nativeinputtest PRIVATE src/host)
    target_link_libraries(vf3nativeinputtest PRIVATE vf3nativeview)
    add_executable(vf3nativeaudiotest tests/native_port_audio_replay.c src/host/native_port_audio.c
        src/host/native_port_sound.c)
    target_include_directories(vf3nativeaudiotest PRIVATE src/host)
    target_link_libraries(vf3nativeaudiotest PRIVATE vf3nativeview vf3assetpack vf3dtpkplayer)
    add_executable(vf3nativeattachmentpreview tools/native_attachment_preview.c)
    add_executable(vf3nativemotionpreview tools/native_motion_preview.c)
    target_link_libraries(vf3nativemotionpreview PRIVATE vf3nativeview vf3assetpack)
    target_link_libraries(vf3nativeattachmentpreview PRIVATE vf3nativeview vf3assetpack)
    if (TARGET vf3_asset_bundle)
        add_dependencies(vf3port vf3_asset_bundle)
        add_dependencies(vf3nativeaudiotest vf3_asset_bundle)
        add_dependencies(vf3nativeattachmentpreview vf3_asset_bundle)
        add_dependencies(vf3nativemotionpreview vf3_asset_bundle)
        file(GLOB VF3_TITLE_HEAD_CAPTURE CONFIGURE_DEPENDS
            "${CMAKE_SOURCE_DIR}/extract/analysis/intro_all_head_parts/reference_title_hair.bin")
        if (VF3_TITLE_CAPTURES AND VF3_TITLE_HEAD_CAPTURE)
            file(GLOB VF3_TITLE_HEAD_ASSETS CONFIGURE_DEPENDS
                "${VF3_EXTRACTED_ASSETS}/MKAO_*.POL" "${VF3_EXTRACTED_ASSETS}/ROB_*.POL")
            set(VF3_TITLE_HEAD_OUTPUTS "${VF3_ASSET_ARCHIVE}.title-head")
            set(VF3_TITLE_CLOTH_ARGUMENTS)
            file(GLOB VF3_TITLE_CLOTH_CAPTURE CONFIGURE_DEPENDS
                "${CMAKE_SOURCE_DIR}/extract/analysis/intro_all_head_parts/reference_title_cloth.bin")
            if (VF3_TITLE_CLOTH_CAPTURE)
                list(APPEND VF3_TITLE_HEAD_OUTPUTS "${VF3_ASSET_ARCHIVE}.title-cloth")
                set(VF3_TITLE_CLOTH_ARGUMENTS --cloth "${VF3_TITLE_CLOTH_CAPTURE}"
                    "${VF3_ASSET_ARCHIVE}.title-cloth")
            endif()
            set(VF3_TITLE_SHADOW_ARGUMENTS)
            file(GLOB VF3_TITLE_SHADOW_CAPTURE CONFIGURE_DEPENDS
                "${CMAKE_SOURCE_DIR}/extract/analysis/intro_all_head_parts/reference_title_shadow.bin")
            if (VF3_TITLE_SHADOW_CAPTURE)
                list(APPEND VF3_TITLE_HEAD_OUTPUTS "${VF3_ASSET_ARCHIVE}.title-shadow")
                set(VF3_TITLE_SHADOW_ARGUMENTS --shadow "${VF3_TITLE_SHADOW_CAPTURE}"
                    "${VF3_ASSET_ARCHIVE}.title-shadow")
            endif()
            add_custom_command(OUTPUT ${VF3_TITLE_HEAD_OUTPUTS}
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/title_head_parts.py"
                    "${VF3_TITLE_HEAD_CAPTURE}" "${VF3_ASSET_ARCHIVE}.title-head"
                    --assets "${VF3_EXTRACTED_ASSETS}" ${VF3_TITLE_CLOTH_ARGUMENTS}
                    ${VF3_TITLE_SHADOW_ARGUMENTS}
                DEPENDS "${VF3_TITLE_HEAD_CAPTURE}" ${VF3_TITLE_CLOTH_CAPTURE}
                    ${VF3_TITLE_SHADOW_CAPTURE} ${VF3_TITLE_HEAD_ASSETS}
                    "${CMAKE_SOURCE_DIR}/tools/title_head_parts.py"
                    "${CMAKE_SOURCE_DIR}/tools/pol_model_inventory.py"
                COMMENT "Building the opening head attachment track"
                VERBATIM)
            add_custom_target(vf3_title_head DEPENDS ${VF3_TITLE_HEAD_OUTPUTS})
            add_dependencies(vf3port vf3_title_head)
        endif()
        set(VF3_TITLE_TRAVEL_CLOCK "${CMAKE_SOURCE_DIR}/extract/analysis/intro_travel_clock/run.log")
        set(VF3_TITLE_TRAVEL_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_travel_actor0/run.log")
        set(VF3_TITLE_TRAVEL_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_travel_actor1/run.log")
        set(VF3_TITLE_TRAVEL_IMAGE "${VF3_EXTRACTED_ASSETS}/1ST_READ.BIN")
        set(VF3_TITLE_EYES_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_eyes_trace/run.log")
        set(VF3_TITLE_EYES_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_eyes_right/run.log")
        set(VF3_TITLE_YAW_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_yaw_akira_pair1/run.log")
        set(VF3_TITLE_YAW_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_yaw_wolf_pair1/run.log")
        set(VF3_TITLE_POSE_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_pose_actor0/run.log")
        set(VF3_TITLE_POSE_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_pose_actor1/run.log")
        set(VF3_TITLE_CHANNELS_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_channels_actor0/run.log")
        set(VF3_TITLE_CHANNELS_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_channels_actor1/run.log")
        set(VF3_TITLE_AIM_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_aim_actor0/run.log")
        set(VF3_TITLE_AIM_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_first_pair_aim_actor1/run.log")
        set(VF3_TITLE_ALL_POSES "${CMAKE_SOURCE_DIR}/extract/analysis/intro_all_body_poses/reference_title_poses.bin")
        set(VF3_TITLE_POSE_CONTEXT "${CMAKE_SOURCE_DIR}/extract/analysis/intro_all_body_poses/reference_title_pose_context.bin")
        file(GLOB VF3_TITLE_POSE_CAPTURES CONFIGURE_DEPENDS
            "${VF3_TITLE_ALL_POSES}" "${VF3_TITLE_POSE_CONTEXT}")
        if (EXISTS "${VF3_TITLE_TRAVEL_CLOCK}" AND EXISTS "${VF3_TITLE_TRAVEL_A}"
            AND EXISTS "${VF3_TITLE_TRAVEL_B}" AND EXISTS "${VF3_TITLE_TRAVEL_IMAGE}")
            set(VF3_TITLE_TRAVEL_ARGS)
            set(VF3_TITLE_TRAVEL_INPUTS)
            if (EXISTS "${VF3_TITLE_EYES_A}" AND EXISTS "${VF3_TITLE_EYES_B}")
                list(APPEND VF3_TITLE_TRAVEL_ARGS --eyes "${VF3_TITLE_EYES_A}" "${VF3_TITLE_EYES_B}")
                list(APPEND VF3_TITLE_TRAVEL_INPUTS "${VF3_TITLE_EYES_A}" "${VF3_TITLE_EYES_B}")
            endif()
            if (EXISTS "${VF3_TITLE_YAW_A}" AND EXISTS "${VF3_TITLE_YAW_B}")
                list(APPEND VF3_TITLE_TRAVEL_ARGS --yaw "${VF3_TITLE_YAW_A}" "${VF3_TITLE_YAW_B}")
                list(APPEND VF3_TITLE_TRAVEL_INPUTS "${VF3_TITLE_YAW_A}" "${VF3_TITLE_YAW_B}")
                if (EXISTS "${VF3_TITLE_POSE_A}" AND EXISTS "${VF3_TITLE_POSE_B}"
                    AND EXISTS "${VF3_TITLE_CHANNELS_A}" AND EXISTS "${VF3_TITLE_CHANNELS_B}"
                    AND EXISTS "${VF3_TITLE_AIM_A}" AND EXISTS "${VF3_TITLE_AIM_B}")
                    set(VF3_TITLE_POSE_INPUTS "${VF3_TITLE_POSE_A}" "${VF3_TITLE_POSE_B}"
                        "${VF3_TITLE_CHANNELS_A}" "${VF3_TITLE_CHANNELS_B}"
                        "${VF3_TITLE_AIM_A}" "${VF3_TITLE_AIM_B}")
                    list(APPEND VF3_TITLE_TRAVEL_ARGS --pose ${VF3_TITLE_POSE_INPUTS})
                    list(APPEND VF3_TITLE_TRAVEL_INPUTS ${VF3_TITLE_POSE_INPUTS})
                endif()
            endif()
            if (VF3_TITLE_ALL_POSES IN_LIST VF3_TITLE_POSE_CAPTURES)
                list(APPEND VF3_TITLE_TRAVEL_ARGS --pose-capture "${VF3_TITLE_ALL_POSES}")
                list(APPEND VF3_TITLE_TRAVEL_INPUTS "${VF3_TITLE_ALL_POSES}")
                if (VF3_TITLE_POSE_CONTEXT IN_LIST VF3_TITLE_POSE_CAPTURES)
                    list(APPEND VF3_TITLE_TRAVEL_ARGS --pose-context "${VF3_TITLE_POSE_CONTEXT}")
                    list(APPEND VF3_TITLE_TRAVEL_INPUTS "${VF3_TITLE_POSE_CONTEXT}")
                endif()
            endif()
            add_custom_command(
                OUTPUT "${VF3_ASSET_ARCHIVE}.title-travel"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/title_travel.py"
                        --image "${VF3_TITLE_TRAVEL_IMAGE}" --clock "${VF3_TITLE_TRAVEL_CLOCK}"
                        --actor0 "${VF3_TITLE_TRAVEL_A}" --actor1 "${VF3_TITLE_TRAVEL_B}"
                        ${VF3_TITLE_TRAVEL_ARGS} --output "${VF3_ASSET_ARCHIVE}.title-travel"
                DEPENDS "${VF3_TITLE_TRAVEL_CLOCK}" "${VF3_TITLE_TRAVEL_A}"
                        "${VF3_TITLE_TRAVEL_B}" "${VF3_TITLE_TRAVEL_IMAGE}" ${VF3_TITLE_TRAVEL_INPUTS}
                        "${CMAKE_SOURCE_DIR}/tools/title_travel.py"
                        "${CMAKE_SOURCE_DIR}/tools/state_ram.py"
                        "${CMAKE_SOURCE_DIR}/tools/pack_assets.py"
                COMMENT "Building the opening actor tracks"
                VERBATIM)
            add_custom_target(vf3_title_travel DEPENDS "${VF3_ASSET_ARCHIVE}.title-travel")
            add_dependencies(vf3port vf3_title_travel)
        endif()
        set(VF3_TITLE_FACE_A "${CMAKE_SOURCE_DIR}/extract/analysis/intro_face_selector0/run.log")
        set(VF3_TITLE_FACE_B "${CMAKE_SOURCE_DIR}/extract/analysis/intro_face_selector1/run.log")
        set(VF3_TITLE_FACE_DRAWS "${CMAKE_SOURCE_DIR}/extract/analysis/intro_face_draw_boundaries/reference_draws.txt")
        set(VF3_TITLE_FACE_STATES "${CMAKE_SOURCE_DIR}/extract/analysis/st01_oracle_view_v1/data")
        file(GLOB VF3_TITLE_FACE_STATES_FOUND CONFIGURE_DEPENDS
            "${VF3_TITLE_FACE_STATES}/vf3_5.state" "${VF3_TITLE_FACE_STATES}/vf3_10.state"
            "${VF3_TITLE_FACE_STATES}/vf3_12.state" "${VF3_TITLE_FACE_STATES}/vf3_15.state"
            "${VF3_TITLE_FACE_STATES}/vf3_18.state" "${VF3_TITLE_FACE_STATES}/vf3_22.state")
        list(LENGTH VF3_TITLE_FACE_STATES_FOUND VF3_TITLE_FACE_STATE_COUNT)
        if (VF3_TITLE_FACE_STATE_COUNT EQUAL 6 AND EXISTS "${VF3_TITLE_TRAVEL_CLOCK}"
            AND EXISTS "${VF3_TITLE_FACE_A}" AND EXISTS "${VF3_TITLE_FACE_B}"
            AND EXISTS "${VF3_TITLE_FACE_DRAWS}" AND EXISTS "${VF3_TITLE_TRAVEL_IMAGE}")
            file(GLOB VF3_TITLE_FACE_MODELS CONFIGURE_DEPENDS "${VF3_EXTRACTED_ASSETS}/MKAO_*.POL")
            add_custom_command(
                OUTPUT "${VF3_ASSET_ARCHIVE}.title-face"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/title_faces.py"
                        --clock "${VF3_TITLE_TRAVEL_CLOCK}" --actors "${VF3_TITLE_FACE_A}" "${VF3_TITLE_FACE_B}"
                        --savestates "${VF3_TITLE_FACE_STATES}" --draws "${VF3_TITLE_FACE_DRAWS}"
                        --game-data "${VF3_EXTRACTED_ASSETS}" --output "${VF3_ASSET_ARCHIVE}.title-face"
                DEPENDS "${VF3_TITLE_TRAVEL_CLOCK}" "${VF3_TITLE_TRAVEL_IMAGE}"
                        "${VF3_TITLE_FACE_A}" "${VF3_TITLE_FACE_B}" "${VF3_TITLE_FACE_DRAWS}"
                        ${VF3_TITLE_FACE_STATES_FOUND} ${VF3_TITLE_FACE_MODELS}
                        "${CMAKE_SOURCE_DIR}/tools/title_faces.py"
                        "${CMAKE_SOURCE_DIR}/tools/title_travel.py"
                        "${CMAKE_SOURCE_DIR}/tools/title_head_parts.py"
                        "${CMAKE_SOURCE_DIR}/tools/flycast_ram.py"
                COMMENT "Building the opening facial animation track"
                VERBATIM)
            add_custom_target(vf3_title_face DEPENDS "${VF3_ASSET_ARCHIVE}.title-face")
            add_dependencies(vf3port vf3_title_face)
        endif()
        set(VF3_TITLE_SPRITE_CAPTURE "${CMAKE_SOURCE_DIR}/extract/analysis/intro_portraits_ref")
        set(VF3_TITLE_SPRITE_TA "${VF3_TITLE_SPRITE_CAPTURE}/reference_ta.bin")
        set(VF3_TITLE_SPRITE_ARGS)
        set(VF3_TITLE_SPRITE_INPUTS "${VF3_TITLE_SPRITE_TA}")
        set(VF3_TITLE_SPRITE_READY TRUE)
        foreach (marker 265 1150 1810 2525 3220)
            set(snapshot "${VF3_TITLE_SPRITE_CAPTURE}/reference_pvr.bin.${marker}")
            list(APPEND VF3_TITLE_SPRITE_ARGS --snapshot "${snapshot}")
            list(APPEND VF3_TITLE_SPRITE_INPUTS "${snapshot}")
        endforeach()
        foreach (input IN LISTS VF3_TITLE_SPRITE_INPUTS)
            if (NOT EXISTS "${input}")
                set(VF3_TITLE_SPRITE_READY FALSE)
            endif()
        endforeach()
        if (VF3_TITLE_SPRITE_READY)
            set(VF3_TITLE_SPRITE_C "${CMAKE_CURRENT_BINARY_DIR}/title_sprite_track.c")
            file(GLOB VF3_TITLE_PORTRAIT_INPUTS CONFIGURE_DEPENDS "${VF3_EXTRACTED_ASSETS}/CP_M_*.BIN")
            add_custom_command(
                OUTPUT "${VF3_TITLE_SPRITE_C}" "${VF3_ASSET_ARCHIVE}.title-sprites"
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/title_sprites.py"
                        "${VF3_TITLE_SPRITE_TA}"
                        "${VF3_ASSET_ARCHIVE}.title-sprites" --last 4584
                        --c-output "${VF3_TITLE_SPRITE_C}"
                        --assets "${VF3_EXTRACTED_ASSETS}" ${VF3_TITLE_SPRITE_ARGS}
                DEPENDS ${VF3_TITLE_SPRITE_INPUTS} ${VF3_TITLE_PORTRAIT_INPUTS}
                        "${CMAKE_SOURCE_DIR}/tools/title_sprites.py"
                        "${CMAKE_SOURCE_DIR}/tools/pvr2_scanout.py"
                        "${CMAKE_SOURCE_DIR}/tools/ta_split.py"
                COMMENT "Building the opening sprite track from the local reference capture"
                VERBATIM)
            target_sources(vf3port PRIVATE "${VF3_TITLE_SPRITE_C}")
            target_compile_definitions(vf3port PRIVATE VF3_EMBED_TITLE_SPRITES)
        endif()
    endif()
endif()

add_executable(vf3test tests/mt_oracle.c)

add_executable(vf3vm tests/mt_vm_interp.c src/native/mt_play.c)
target_include_directories(vf3vm PRIVATE src/native)

# The readable fight, on a block of memory laid out as the console's.
file(GLOB VF3_RETAIL_SOURCES CONFIGURE_DEPENDS src/native/retail/*.c)
add_library(vf3retailfight STATIC ${VF3_RETAIL_SOURCES})
target_include_directories(vf3retailfight PUBLIC src/native src/native/retail)
target_link_libraries(vf3retailfight PUBLIC vf3nativeview vf3nativegame)

add_executable(settings_test tests/settings_test.c)
target_include_directories(settings_test PRIVATE src/native)
target_link_libraries(settings_test PRIVATE vf3nativeview)

add_executable(records_test tests/records_test.c)
target_include_directories(records_test PRIVATE src/native)
target_link_libraries(records_test PRIVATE vf3nativeview)

add_executable(training_test tests/training_test.c)
target_link_libraries(training_test PRIVATE vf3retailfight)

add_executable(team_test tests/team_test.c)
target_link_libraries(team_test PRIVATE vf3retailfight)

# The disc's move list and the names kept for it: move_list_test extract/gamedata
add_executable(move_list_test tests/move_list_test.c)
target_link_libraries(move_list_test PRIVATE vf3retailfight)

# The readable fight code against the original program, run from the user's own
# disc files: retail_fight_test extract/gamedata
add_executable(retail_fight_test
    tests/retail_fight_test.c tests/retail_shadow.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_fight_test PRIVATE tests src/native src)
target_link_libraries(retail_fight_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_fight_test PRIVATE m)
endif()

# Hair, sashes, hats and the rest that hangs, for every costume, against the
# original program: retail_hair_test extract/gamedata
add_executable(retail_hair_test
    tests/retail_hair_test.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_hair_test PRIVATE tests src/native src)
target_link_libraries(retail_hair_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_hair_test PRIVATE m)
endif()

# No part that the disc has for a fighter is forgotten:
# fighter_parts_test extract/gamedata [all]
add_executable(fighter_parts_test tests/fighter_parts_test.c src/media/pol.c)
target_include_directories(fighter_parts_test PRIVATE src/native src/media)
target_link_libraries(fighter_parts_test PRIVATE vf3retailfight)

# The hat or mask that a blow knocks off, against the original program:
# retail_hat_test extract/gamedata
add_executable(retail_hat_test
    tests/retail_hat_test.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_hat_test PRIVATE tests src/native src)
target_link_libraries(retail_hat_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_hat_test PRIVATE m)
endif()

# Skirts, tails and sleeves of every costume, against the original program:
# retail_cloth_test extract/gamedata
add_executable(retail_cloth_test
    tests/retail_cloth_test.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_cloth_test PRIVATE tests src/native src)
target_link_libraries(retail_cloth_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_cloth_test PRIVATE m)
endif()

# Every attack and throw of every fighter with the pad, then compared in both:
# retail_moves_test extract/gamedata [FIGHTER|all [OPPONENT|all [TRIES [check]]]]
add_executable(retail_moves_test
    tests/retail_moves_test.c tests/retail_bench.c tests/retail_shadow.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_moves_test PRIVATE tests src/native src)
target_link_libraries(retail_moves_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_moves_test PRIVATE m)
endif()

# Finds combos with the game's own rules and plays them on the original:
# vf3combos extract/gamedata [FIGHTER|all [OUTPUT.inc]]
add_executable(vf3combos
    tools/vf3combos.c tests/retail_bench.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(vf3combos PRIVATE tests src/native src)
target_link_libraries(vf3combos PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(vf3combos PRIVATE m)
endif()

# Whole fights by each of the two, with the same pads.
add_executable(retail_whole_fight_test
    tests/retail_whole_fight_test.c tests/retail_shadow.c tests/retail_rig.c tests/sh4_runner.c)
target_include_directories(retail_whole_fight_test PRIVATE tests src/native src)
target_link_libraries(retail_whole_fight_test PRIVATE vf3retailfight)
if(NOT MSVC)
    target_link_libraries(retail_whole_fight_test PRIVATE m)
endif()
