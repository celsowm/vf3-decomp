cmake_minimum_required(VERSION 3.20)
project(vf3decomp C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(vf3core STATIC
    src/fight/frame.c
    src/fight/frameseq.c
    src/fight/mt_play.c
    src/fight/mt_mount.c
    src/fight/orient2.c
    src/fight/poly_classify.c
    src/fight/mesh_node.c
    src/fight/d0fa.c
    src/fight/c788.c
    src/fight/fvecadd.c
    src/fight/fvecmix.c
    src/fight/fvecmix2.c
    src/fight/fvecnorm070x.c
    src/fight/fvecnorm070a84.c
    src/fight/fvecnorm070120.c
    src/fight/fvecnorm07030c.c
    src/fight/fvecnorm070cf0.c
    src/fight/fvecmix0706c4.c
    src/fight/fvecmix070852.c
    src/fight/fvecmix070832.c
    src/fight/fdivker.c
    src/fight/fpucb.c
    src/fight/af734.c
    src/fight/afb76.c
    src/fight/fminmax.c
    src/fight/tailpath.c
    src/fight/g78044.c
    src/fight/g77e4e.c
    src/fight/f076c00.c
    src/fight/c678e.c
    src/fight/g782ea.c
    src/fight/fvectail.c
    src/fight/fcmpsel.c
    src/fight/scaler3.c
    src/fight/scalemap.c
    src/fight/maplookup.c
    src/fight/tailcall.c
    src/fight/vecpush.c
    src/fight/cntup.c
    src/fight/cbefc.c
    src/fight/f040f1e.c
    src/fight/f0747d8.c
    src/fight/f096258.c
    src/fight/d9ec.c
    src/fight/sh4_matrix.c
    src/fight/sh4_fpu.c
    src/fight/matrix_family.c
    src/fight/matrix_family_memory.c
    src/fight/readable.c
    src/fight/task_sched.c
    src/fight/geom_readable.c
    src/fight/sprite_readable.c
    src/fight/display_list.c
    src/fight/tri_strip.c
    src/fight/vertex_writers.c
    src/fight/mem_fill.c
    src/fight/sprite_uv.c
    src/fight/glyph_quad.c
    src/fight/glyph_cache.c
    src/fight/project_verts.c
    src/fight/format_int.c
    src/fight/leaf_math.c
    src/fight/axis_extract.c
    src/fight/matrix_extra.c
    src/fight/anim_channels.c
    src/fight/terrain_height.c
    src/fight/printf_core.c
    src/fight/bone_pose.c
    src/fight/capsule_chain.c
    src/fight/body_capsule.c
    src/fight/chain_frames.c
    src/fight/hitbox_overlap.c
    src/fight/negate_copy.c
    src/fight/word_copy.c
    src/fight/div_signed.c
    src/fight/extent_flip.c
    src/fight/frame_counter_step.c
    src/fight/extent_list.c
    src/fight/text_cursor.c
    src/fight/terrain_probe.c
    src/fight/terrain_probe_flip.c
    src/fight/terrain_quad_test.c
    src/fight/terrain_plane_hit.c
    src/fight/sphere_segment.c
    src/fight/byte_sink.c
    src/fight/pass_prep.c
    src/fight/matrix_concat_pair.c
    src/fight/atan_table.c
    src/fight/unit_triple.c
    src/fight/count_leading.c
    src/fight/scene_link.c
    src/fight/slot_pass.c
    src/fight/node_pass.c
    src/fight/aim_step.c
    src/fight/point_contact.c
    src/fight/vec_shift.c
    src/fight/poly_clip_walk.c
    src/fight/aim_frame.c
    src/fight/aim_frame_b.c
    src/fight/id_bytes_submit.c
    src/fight/vertex_classify.c
    src/fight/vertex_lit.c
    src/fight/poly_header_sq.c
    src/fight/fight_tick_driver.c
    src/fight/submit_object.c
    src/fight/clip_near_triangle.c
    src/fight/strip_vertex_lit.c
    src/fight/joint_chain.c
    src/fight/color_unpack.c
    src/fight/facing_update.c
    src/fight/wall_flags.c
    src/fight/fighter_refresh.c
    src/fight/loader_check_dispatch.c
    src/fight/steer_flags.c
    src/fight/record_sweep.c
    src/fight/segment_delta.c
    src/fight/point_wrap.c
    src/fight/pose_post.c
    src/fight/float_scale.c
    src/fight/matrix_basis.c
    src/fight/axis_angle_matrix.c
    src/fight/vec_lerp21.c
    src/fight/vec_add_pair.c
    src/fight/gate_dispatch.c
    src/fight/call_seq_da1e.c
    src/fight/atan_turn.c
    src/fight/timecode_digits.c
    src/fight/scaled_vec_add.c
    src/fight/gd_status_wrapper.c
    src/fight/cache_wb_stub.c
    src/fight/loader_dispatch_5238.c
    src/fight/vtable_trampoline.c
    src/fight/gd_syscall_stub.c
    src/fight/ring_probe.c
    src/fight/call_sequences.c
    src/fight/vec_offset3.c
    src/fight/vec_offset.c
    src/fight/misc_wrappers.c
    src/fight/small_leaves.c
    src/fight/trampolines.c
    src/fight/pose_blend.c
    src/fight/queue_flush.c
    src/fight/seven_pass.c
    src/fight/slot_scan.c
    src/fight/edge_probe.c
    src/fight/chain_readable.c
    src/fight/math_readable.c
    src/fight/vertex_light.c
    src/fight/vertex_emit.c
    src/fight/vertex_clip.c
    src/fight/matrix_lib.c
    src/fight/matrix_op_dispatch.c
    src/fight/record_match.c
    src/fight/record_lookup.c
    src/fight/table_getter.c
    src/fight/node_query.c
    src/fight/node_handler.c
    src/fight/halfword_frame.c
    src/fight/boot_thunks.c
    src/fight/status_flags.c
    src/fight/table_grow.c
    src/fight/range_flag.c
    src/fight/counter_advance.c
    src/fight/byte_decode.c
    src/fight/node_rotate.c
    src/fight/scale_step.c
    src/fight/record_copy.c
    src/fight/float_blend.c
    src/fight/float_table.c
    src/fight/mode_index.c
    src/fight/range_init.c
    src/fight/entry_copy.c
    src/fight/clamp_pair.c
    src/fight/move_cap.c
    src/fight/band_probe.c
    src/fight/pair_verdict.c
    src/fight/state_advance.c
    src/fight/state_ladder.c
    src/fight/state_resolve.c
    src/fight/state_rotate.c
    src/fight/uncached_call.c
    src/fight/pointer_chase.c
    src/fight/state_checker.c
    src/fight/motion_state_check.c
    src/fight/motion_state_exec.c
    src/fight/queue_ops.c
    src/fight/pack_expand.c
    src/fight/state_flag.c
    src/fight/bit_alloc.c
    src/fight/readable/vmu_cmd_name.c
    src/fight/readable/fdiv.c
    src/fight/readable/table_probe.c
    src/fight/readable/tenpp_fill.c
    src/fight/readable/counter_select.c
    src/fight/readable/byte_color.c
    src/fight/readable/max_walk.c
    src/fight/readable/scene_walk.c
    src/fight/readable/slot_claim.c
    src/fight/readable/root_orientation.c
    src/fight/readable/aim_midpoints.c
    src/fight/readable/midpoint_angles.c
    src/fight/readable/pose_orchestration.c
    src/fight/record_kind.c
    src/fight/strip_light.c
    src/fight/quad_strip.c
    src/fight/native_tick.c
    src/fight/native_frame.c
    src/fight/native_aica.c
    src/fight/native_tick_trace.c
    src/sys/asic_irq.c
    src/sys/sh4_irq.c
    src/sys/sh4_sr.c
    src/sys/guest_bus.c
    src/sys/irq_route.c
    src/sys/gdrom_hle.c
    src/sys/native_assets.c
    src/sys/bios_syscall.c
    src/sys/maple_hle.c
    src/sys/aica_model.c
    src/sys/aica_mixer.c
    src/sys/arm7.c
    src/sys/arm7_timing.c
    src/sys/arm7_trace.c
    src/sys/aica_arm.c
    src/fight/call_targets.c
    src/fight/actor_table_apply.c
    src/fight/actor_table_family.c
    src/fight/actor_table_literal.c
    src/fight/small_ram_callbacks.c
    src/fight/matrix_adapters.c
    src/fight/display_clip_recovery_adapter.c
    src/fight/display_light_recovery_adapter.c
    src/fight/fight_adapters.c
    src/fight/fight_adapters_0.c
    src/fight/fight_adapters_1.c
    src/fight/fight_adapters_2.c
    src/fight/fight_adapters_3.c
    src/fight/fight_helpers.c
    src/fight/motion_adapters.c
    src/fight/motion_helpers.c
    src/fight/motion_adapters_0.c
    src/fight/motion_adapters_1.c
    src/fight/motion_adapters_2.c
    src/fight/motion_adapters_3.c
    src/fight/next_adapters.c
    src/fight/next_adapters_0.c
    src/fight/next_adapters_1.c
    src/fight/next_adapters_2.c
    src/fight/next_adapters_3.c
    src/fight/device_adapters.c
    src/fight/device_adapters_0.c
    src/fight/device_adapters_1.c
    src/fight/fifth_adapters.c
    src/fight/sixth_loader_adapters.c
    src/fight/seventh_adapters.c
    src/fight/seventh_c_adapters.c
    src/fight/seventh_c3_adapters.c
    src/fight/seventh_c4_adapters.c
    src/fight/seventh_c5_adapters.c
    src/fight/seventh_c6_adapters.c
    src/fight/seventh_c7_adapters.c
    src/fight/seventh_c8_adapters.c
    src/fight/seventh_c9_adapters.c
    src/fight/seventh_c10_adapters.c
    src/fight/seventh_c11_adapters.c
    src/fight/seventh_c12_adapters.c
    src/fight/seventh_c13_adapters.c
    src/fight/seventh_c14_adapters.c
    src/fight/eighth_adapters.c
    src/fight/vf3_motion_final_adapter.c
    src/fight/vf3_fifth_leaf_unowned_adapter.c
    src/fight/vf3_motion_unowned_extra_adapter.c
    src/fight/vf3_fifth_leaf_extra_adapter.c
    src/fight/vf3_ultimate_adapter.c
    src/fight/tickgap_adapters.c
    src/fight/tenpp_asset_adapters.c
    src/fight/tenpp_complex_adapters.c
    src/fight/tenpp_expanded_adapters.c
    src/fight/vf3_sweep_adapters.c
    src/fight/vf3_sweep_adapters_0.c
    src/fight/vf3_sweep_adapters_1.c
    src/fight/vf3_sweep_adapters_2.c
    src/fight/advance_closure_adapters.c
    src/fight/advance_worker_adapters.c
    src/fight/advance_dynamic_06129c.c
    src/fight/advance_resource_descriptor.c
    src/fight/advance_scene_commands.c
    src/fight/advance_static_helpers.c
    src/fight/advance_controller_adapters.c
    src/fight/advance_render_helpers.c
    src/fight/advance_vector_adapters.c
    src/fight/advance_record_render.c
    src/fight/advance_config_editors.c
    src/fight/advance_client_wrappers.c
    src/fight/advance_state_helpers.c
    src/fight/record_state_walk.c
    src/fight/record_state_field.c
    src/fight/continuation_input_controls.c
    src/fight/command_encoders.c
    src/fight/audio_channels.c
    src/fight/audio_submission.c
    src/fight/audio_actor_clear.c
    src/fight/audio_encoder.c
    src/fight/audio_request.c
    src/fight/audio_input.c
    src/fight/audio_fight.c
    src/fight/audio_fight_scene.c
    src/fight/audio_fight_render.c
    src/fight/motion_frame.c
    src/fight/controller_merge.c
    src/fight/controller_port.c
    src/fight/controller_secondary.c
    src/fight/geometry_angles.c
    src/fight/angle_wrap.c
    src/fight/packed_direction.c
    src/fight/clipped_vertices.c
    src/fight/project_point.c
    src/fight/polygon_hit.c
    src/fight/vector_sum.c
    src/fight/ring_bound.c
    src/fight/radial_bound.c
    src/fight/radial_wrapper.c
    src/fight/aggregate_frame.c
    src/fight/contact_frame.c
    src/fight/contact_init.c
    src/fight/contact_history.c
    src/fight/round_score.c
    src/fight/round_transition.c
    src/fight/settings_menu.c
    src/fight/render_lanes.c
    src/fight/replay_history.c
    src/fight/history_scan.c
    src/fight/replay_callback.c
    src/fight/replay_setup.c
    src/fight/clip_triangle.c
    src/fight/clip_attributes.c
    src/fight/clip_strip.c
    src/fight/clip_strip_writers.c
    src/fight/selection_unlock.c
    src/fight/scene_input_transition.c
    src/fight/scene_replay_transition.c
    src/fight/replay_pair_reset.c
    src/fight/replay_action_reset.c
    src/fight/scene_round_decision.c
    src/fight/result_statistics.c
    src/fight/result_record_entry.c
    src/fight/scene_replay_flow.c
    src/fight/scene_event_dispatch.c
    src/fight/scene_object_dispatch.c
    src/fight/scene_object_current_set.c
    src/fight/scene_object_method_enumerate.c
    src/fight/scene_object_flag_value.c
    src/fight/scene_object_transfer.c
    src/fight/scene_sr_tail.c
    src/fight/object_vtbl_dispatch.c
    src/fight/scene_clear.c
    src/fight/matrix_op_jump.c
    src/fight/scene_validate.c
    src/fight/scene_box_grow.c
    src/fight/scene_object_buffer_prepare.c
    src/fight/scene_dispatch_vector.c
    src/fight/scene_event_object_callback.c
    src/fight/cache_line_invalidate.c
    src/fight/cache_range_maintenance.c
    src/fight/scene_object_enumerate.c
    src/fight/scene_object_string_match.c
    src/fight/scene_object_string_hash.c
    src/fight/scene_object_initialize.c
    src/fight/scene_replay_status.c
    src/fight/timed_boundary_effect.c
    src/fight/list_interpolation.c
    src/fight/geometry_callback.c
    src/fight/replay_record.c
    src/fight/history_record.c
    src/fight/scene_insert.c
    src/fight/task_driver.c
    src/fight/task_callback_selectors.c
    src/fight/resource_ranges.c
    src/fight/motion_flag_command.c
    src/fight/task_text_commands.c
    src/fight/resource_index_reset.c
    src/fight/texture_storage.c
    src/fight/model_render_fields.c
    src/fight/vertex_weight_curve.c
    src/fight/record_pool_adapters.c
    src/fight/indexed_vertex_adapters.c
    src/fight/object_pool_adapters.c
    src/fight/motion_model_selection.c
    src/fight/script_scale_commands.c
    src/fight/script_position_command.c
    src/fight/motion_descriptor_command.c
    src/fight/random_fraction.c
    src/fight/scene_indicator.c
    src/fight/percentage_family_adapters.c
    src/fight/percentage_aux_adapters.c
    src/fight/motion_group_adapters.c
    src/fight/motion_initialize_adapters.c
    src/fight/motion_style_adapters.c
    src/fight/target_family_adapters.c
    src/fight/target_extra_adapters.c
    src/fight/target_broad_adapters.c
    src/fight/target_extended_adapters.c
    src/fight/target_closure_adapters.c
    src/fight/target_scene_adapters.c
    src/fight/target_remaining_adapters.c
    src/fight/target_retained_scene_adapters.c
    src/fight/target_dependency_adapters.c
    src/fight/target_record_adapters.c
    src/fight/target_configuration_adapters.c
    src/fight/target_action_selector_adapters.c
    src/fight/continuation_allocator_helpers.c
    src/fight/continuation_matrix_adapters.c
    src/fight/advance_small_tail_adapters.c
    src/fight/advance_medium_adapters.c
    src/fight/advance_client_helper_adapters.c
    src/fight/advance_branch_adapters.c
    src/fight/advance_leaf_ranked_more_adapters.c
    src/fight/advance_leaf_041b94_adapters.c
    src/fight/vf3_9970a_adapter.c
    src/fight/vf3_09b_adapter.c
    src/fight/vf3_0a67_adapter.c
    src/fight/vf3_03ae_adapter.c
    src/fight/vf3_0c4d_adapter.c
    src/fight/vf3_0898_adapter.c
    src/fight/vf3_c80_adapter.c
    src/fight/vf3_c81_adapter.c
    src/fight/vf3_c82_adapter.c
    src/fight/vf3_c90_adapter.c
    src/fight/vf3_c90b_adapter.c
    src/fight/camera_dispatch_recovery_adapter.c
    src/fight/camera_mode23_recovery_adapter.c
    src/fight/vf3_c90d_adapter.c
    src/fight/vf3_c90e_adapter.c
    src/fight/vf3_c90f_adapter.c
    src/fight/vf3_c91_adapter.c
    src/fight/vf3_c92_adapter.c
    src/fight/vf3_c93_adapter.c
    src/fight/vf3_c94_adapter.c
    src/fight/vf3_c95_adapter.c
  src/fight/vf3_c96_adapter.c
    src/fight/vf3_c97_adapter.c
    src/fight/vf3_c98_adapter.c
    src/fight/vf3_c99_adapter.c
    src/fight/vf3_c101_adapter.c
    src/fight/vf3_c102_adapter.c
  src/fight/vf3_c103_adapter.c
  src/fight/vf3_c105_adapter.c
    src/fight/vf3_gap_b01_adapter.c
    src/fight/vf3_gap_b02_adapter.c
    src/fight/vf3_gap_b03_adapter.c
    src/fight/vf3_gap_b04_adapter.c
    src/fight/vf3_gap_b05_adapter.c
    src/fight/vf3_gap_b06_adapter.c
    src/fight/vf3_gap_b07_adapter.c
    src/fight/vf3_gap_b08_adapter.c
    src/fight/vf3_ai_rise_adapter.c
    src/fight/vf3_offinv_adapter.c
    src/fight/vf3_offinv_b02_adapter.c
    src/fight/vf3_offinv_b03_adapter.c
    src/fight/vf3_offinv_b04_adapter.c
            src/fight/vf3_away_batch100_adapter.c
    src/fight/vf3_away_batch100_adapter_0.c
    src/fight/vf3_away_batch100_adapter_1.c
    src/fight/vf3_away_batch100_adapter_10.c
    src/fight/vf3_away_batch100_adapter_11.c
    src/fight/vf3_away_batch100_adapter_12.c
    src/fight/vf3_away_batch100_adapter_13.c
    src/fight/vf3_away_batch100_adapter_14.c
    src/fight/vf3_away_batch100_adapter_15.c
    src/fight/vf3_away_batch100_adapter_16.c
    src/fight/vf3_away_batch100_adapter_17.c
    src/fight/vf3_away_batch100_adapter_18.c
    src/fight/vf3_away_batch100_adapter_19.c
    src/fight/vf3_away_batch100_adapter_2.c
    src/fight/vf3_away_batch100_adapter_20.c
    src/fight/vf3_away_batch100_adapter_21.c
    src/fight/vf3_away_batch100_adapter_22.c
    src/fight/vf3_away_batch100_adapter_23.c
    src/fight/vf3_away_batch100_adapter_24.c
    src/fight/vf3_away_batch100_adapter_25.c
    src/fight/vf3_away_batch100_adapter_26.c
    src/fight/vf3_away_batch100_adapter_27.c
    src/fight/vf3_away_batch100_adapter_28.c
    src/fight/vf3_away_batch100_adapter_29.c
    src/fight/vf3_away_batch100_adapter_3.c
    src/fight/vf3_away_batch100_adapter_4.c
    src/fight/vf3_away_batch100_adapter_5.c
    src/fight/vf3_away_batch100_adapter_6.c
    src/fight/vf3_away_batch100_adapter_7.c
    src/fight/vf3_away_batch100_adapter_8.c
    src/fight/vf3_away_batch100_adapter_9.c
    src/fight/vf3_away_batch101_adapter.c
    src/fight/vf3_away_batch101_adapter_0.c
    src/fight/vf3_away_batch101_adapter_1.c
    src/fight/vf3_away_batch101_adapter_2.c
    src/fight/vf3_away_batch101_adapter_3.c
    src/fight/vf3_away_batch101_adapter_4.c
    src/fight/vf3_away_batch101_adapter_5.c
    src/fight/vf3_away_batch101_adapter_6.c
    src/fight/vf3_away_batch101_adapter_7.c
    src/fight/vf3_away_batch101_adapter_8.c
    src/fight/vf3_away_batch101_adapter_9.c
    src/fight/vf3_away_batch102_adapter.c
    src/fight/vf3_away_batch102_adapter_0.c
    src/fight/vf3_away_batch102_adapter_1.c
    src/fight/vf3_away_batch102_adapter_2.c
    src/fight/vf3_away_batch103_adapter.c
    src/fight/vf3_away_batch103_adapter_0.c
    src/fight/vf3_away_batch103_adapter_1.c
    src/fight/vf3_away_batch103_adapter_2.c
    src/fight/vf3_away_batch103_adapter_3.c
    src/fight/vf3_away_batch104_adapter.c
    src/fight/vf3_away_batch104_adapter_0.c
    src/fight/vf3_away_batch104_adapter_1.c
    src/fight/vf3_away_batch105_adapter.c
    src/fight/vf3_away_batch105_adapter_0.c
    src/fight/vf3_away_batch105_adapter_1.c
    src/fight/vf3_away_batch105_adapter_2.c
    src/fight/vf3_away_batch105_adapter_3.c
    src/fight/vf3_away_batch105_adapter_4.c
    src/fight/vf3_away_batch105_adapter_5.c
    src/fight/vf3_away_batch106_adapter.c
    src/fight/vf3_away_batch106_adapter_0.c
    src/fight/vf3_away_batch106_adapter_1.c
    src/fight/vf3_away_batch106_adapter_2.c
    src/fight/vf3_away_batch106_adapter_3.c
    src/fight/vf3_away_batch106_adapter_4.c
    src/fight/vf3_away_batch106_adapter_5.c
    src/fight/vf3_away_batch106_adapter_6.c
    src/fight/vf3_away_batch107_adapter.c
    src/fight/vf3_away_batch107_adapter_0.c
    src/fight/vf3_away_batch107_adapter_1.c
    src/fight/vf3_away_batch108_adapter.c
    src/fight/vf3_away_batch108_adapter_0.c
    src/fight/vf3_away_batch108_adapter_1.c
    src/fight/vf3_away_batch108_adapter_2.c
    src/fight/vf3_away_batch108_adapter_3.c
    src/fight/vf3_away_batch108_adapter_4.c
    src/fight/vf3_away_batch108_adapter_5.c
    src/fight/vf3_away_batch108_adapter_6.c
    src/fight/vf3_away_batch109_adapter.c
    src/fight/vf3_away_batch109_adapter_0.c
    src/fight/vf3_away_batch109_adapter_1.c
    src/fight/vf3_away_batch109_adapter_2.c
    src/fight/vf3_away_batch109_adapter_3.c
    src/fight/vf3_away_batch10_adapter.c
    src/fight/vf3_away_batch10_adapter_0.c
    src/fight/vf3_away_batch10_adapter_1.c
    src/fight/vf3_away_batch10_adapter_10.c
    src/fight/vf3_away_batch10_adapter_11.c
    src/fight/vf3_away_batch10_adapter_12.c
    src/fight/vf3_away_batch10_adapter_13.c
    src/fight/vf3_away_batch10_adapter_14.c
    src/fight/vf3_away_batch10_adapter_15.c
    src/fight/vf3_away_batch10_adapter_16.c
    src/fight/vf3_away_batch10_adapter_17.c
    src/fight/vf3_away_batch10_adapter_18.c
    src/fight/vf3_away_batch10_adapter_19.c
    src/fight/vf3_away_batch10_adapter_2.c
    src/fight/vf3_away_batch10_adapter_20.c
    src/fight/vf3_away_batch10_adapter_21.c
    src/fight/vf3_away_batch10_adapter_22.c
    src/fight/vf3_away_batch10_adapter_23.c
    src/fight/vf3_away_batch10_adapter_24.c
    src/fight/vf3_away_batch10_adapter_25.c
    src/fight/vf3_away_batch10_adapter_26.c
    src/fight/vf3_away_batch10_adapter_27.c
    src/fight/vf3_away_batch10_adapter_28.c
    src/fight/vf3_away_batch10_adapter_29.c
    src/fight/vf3_away_batch10_adapter_3.c
    src/fight/vf3_away_batch10_adapter_30.c
    src/fight/vf3_away_batch10_adapter_31.c
    src/fight/vf3_away_batch10_adapter_32.c
    src/fight/vf3_away_batch10_adapter_33.c
    src/fight/vf3_away_batch10_adapter_34.c
    src/fight/vf3_away_batch10_adapter_35.c
    src/fight/vf3_away_batch10_adapter_36.c
    src/fight/vf3_away_batch10_adapter_37.c
    src/fight/vf3_away_batch10_adapter_4.c
    src/fight/vf3_away_batch10_adapter_5.c
    src/fight/vf3_away_batch10_adapter_6.c
    src/fight/vf3_away_batch10_adapter_7.c
    src/fight/vf3_away_batch10_adapter_8.c
    src/fight/vf3_away_batch10_adapter_9.c
    src/fight/vf3_away_batch110_adapter.c
    src/fight/vf3_away_batch110_adapter_0.c
    src/fight/vf3_away_batch110_adapter_1.c
    src/fight/vf3_away_batch110_adapter_2.c
    src/fight/vf3_away_batch111_adapter.c
    src/fight/vf3_away_batch111_adapter_0.c
    src/fight/vf3_away_batch111_adapter_1.c
    src/fight/vf3_away_batch111_adapter_2.c
    src/fight/vf3_away_batch111_adapter_3.c
    src/fight/vf3_away_batch111_adapter_4.c
    src/fight/vf3_away_batch112_adapter.c
    src/fight/vf3_away_batch112_adapter_0.c
    src/fight/vf3_away_batch112_adapter_1.c
    src/fight/vf3_away_batch113_adapter.c
    src/fight/vf3_away_batch113_adapter_0.c
    src/fight/vf3_away_batch113_adapter_1.c
    src/fight/vf3_away_batch113_adapter_2.c
    src/fight/vf3_away_batch113_adapter_3.c
    src/fight/vf3_away_batch113_adapter_4.c
    src/fight/vf3_away_batch114_adapter.c
    src/fight/vf3_away_batch114_adapter_0.c
    src/fight/vf3_away_batch114_adapter_1.c
    src/fight/vf3_away_batch114_adapter_2.c
    src/fight/vf3_away_batch114_adapter_3.c
    src/fight/vf3_away_batch114_adapter_4.c
    src/fight/vf3_away_batch114_adapter_5.c
    src/fight/vf3_away_batch114_adapter_6.c
    src/fight/vf3_away_batch114_adapter_7.c
    src/fight/vf3_away_batch114_adapter_8.c
    src/fight/vf3_away_batch115_adapter.c
    src/fight/vf3_away_batch115_adapter_0.c
    src/fight/vf3_away_batch115_adapter_1.c
    src/fight/vf3_away_batch115_adapter_10.c
    src/fight/vf3_away_batch115_adapter_11.c
    src/fight/vf3_away_batch115_adapter_12.c
    src/fight/vf3_away_batch115_adapter_13.c
    src/fight/vf3_away_batch115_adapter_14.c
    src/fight/vf3_away_batch115_adapter_15.c
    src/fight/vf3_away_batch115_adapter_16.c
    src/fight/vf3_away_batch115_adapter_17.c
    src/fight/vf3_away_batch115_adapter_18.c
    src/fight/vf3_away_batch115_adapter_19.c
    src/fight/vf3_away_batch115_adapter_2.c
    src/fight/vf3_away_batch115_adapter_3.c
    src/fight/vf3_away_batch115_adapter_4.c
    src/fight/vf3_away_batch115_adapter_5.c
    src/fight/vf3_away_batch115_adapter_6.c
    src/fight/vf3_away_batch115_adapter_7.c
    src/fight/vf3_away_batch115_adapter_8.c
    src/fight/vf3_away_batch115_adapter_9.c
    src/fight/vf3_away_batch116_adapter.c
    src/fight/vf3_away_batch116_adapter_0.c
    src/fight/vf3_away_batch116_adapter_1.c
    src/fight/vf3_away_batch116_adapter_10.c
    src/fight/vf3_away_batch116_adapter_11.c
    src/fight/vf3_away_batch116_adapter_12.c
    src/fight/vf3_away_batch116_adapter_13.c
    src/fight/vf3_away_batch116_adapter_14.c
    src/fight/vf3_away_batch116_adapter_15.c
    src/fight/vf3_away_batch116_adapter_16.c
    src/fight/vf3_away_batch116_adapter_17.c
    src/fight/vf3_away_batch116_adapter_18.c
    src/fight/vf3_away_batch116_adapter_19.c
    src/fight/vf3_away_batch116_adapter_2.c
    src/fight/vf3_away_batch116_adapter_20.c
    src/fight/vf3_away_batch116_adapter_21.c
    src/fight/vf3_away_batch116_adapter_22.c
    src/fight/vf3_away_batch116_adapter_23.c
    src/fight/vf3_away_batch116_adapter_24.c
    src/fight/vf3_away_batch116_adapter_25.c
    src/fight/vf3_away_batch116_adapter_26.c
    src/fight/vf3_away_batch116_adapter_27.c
    src/fight/vf3_away_batch116_adapter_28.c
    src/fight/vf3_away_batch116_adapter_29.c
    src/fight/vf3_away_batch116_adapter_3.c
    src/fight/vf3_away_batch116_adapter_30.c
    src/fight/vf3_away_batch116_adapter_31.c
    src/fight/vf3_away_batch116_adapter_32.c
    src/fight/vf3_away_batch116_adapter_4.c
    src/fight/vf3_away_batch116_adapter_5.c
    src/fight/vf3_away_batch116_adapter_6.c
    src/fight/vf3_away_batch116_adapter_7.c
    src/fight/vf3_away_batch116_adapter_8.c
    src/fight/vf3_away_batch116_adapter_9.c
    src/fight/vf3_away_batch117_adapter.c
    src/fight/vf3_away_batch117_adapter_0.c
    src/fight/vf3_away_batch117_adapter_1.c
    src/fight/vf3_away_batch117_adapter_10.c
    src/fight/vf3_away_batch117_adapter_11.c
    src/fight/vf3_away_batch117_adapter_12.c
    src/fight/vf3_away_batch117_adapter_13.c
    src/fight/vf3_away_batch117_adapter_14.c
    src/fight/vf3_away_batch117_adapter_15.c
    src/fight/vf3_away_batch117_adapter_16.c
    src/fight/vf3_away_batch117_adapter_17.c
    src/fight/vf3_away_batch117_adapter_18.c
    src/fight/vf3_away_batch117_adapter_19.c
    src/fight/vf3_away_batch117_adapter_2.c
    src/fight/vf3_away_batch117_adapter_20.c
    src/fight/vf3_away_batch117_adapter_21.c
    src/fight/vf3_away_batch117_adapter_22.c
    src/fight/vf3_away_batch117_adapter_23.c
    src/fight/vf3_away_batch117_adapter_24.c
    src/fight/vf3_away_batch117_adapter_25.c
    src/fight/vf3_away_batch117_adapter_26.c
    src/fight/vf3_away_batch117_adapter_27.c
    src/fight/vf3_away_batch117_adapter_28.c
    src/fight/vf3_away_batch117_adapter_29.c
    src/fight/vf3_away_batch117_adapter_3.c
    src/fight/vf3_away_batch117_adapter_30.c
    src/fight/vf3_away_batch117_adapter_31.c
    src/fight/vf3_away_batch117_adapter_32.c
    src/fight/vf3_away_batch117_adapter_33.c
    src/fight/vf3_away_batch117_adapter_34.c
    src/fight/vf3_away_batch117_adapter_35.c
    src/fight/vf3_away_batch117_adapter_36.c
    src/fight/vf3_away_batch117_adapter_4.c
    src/fight/vf3_away_batch117_adapter_5.c
    src/fight/vf3_away_batch117_adapter_6.c
    src/fight/vf3_away_batch117_adapter_7.c
    src/fight/vf3_away_batch117_adapter_8.c
    src/fight/vf3_away_batch117_adapter_9.c
    src/fight/vf3_away_batch118_adapter.c
    src/fight/vf3_away_batch118_adapter_0.c
    src/fight/vf3_away_batch118_adapter_1.c
    src/fight/vf3_away_batch118_adapter_10.c
    src/fight/vf3_away_batch118_adapter_11.c
    src/fight/vf3_away_batch118_adapter_12.c
    src/fight/vf3_away_batch118_adapter_13.c
    src/fight/vf3_away_batch118_adapter_14.c
    src/fight/vf3_away_batch118_adapter_15.c
    src/fight/vf3_away_batch118_adapter_16.c
    src/fight/vf3_away_batch118_adapter_17.c
    src/fight/vf3_away_batch118_adapter_18.c
    src/fight/vf3_away_batch118_adapter_19.c
    src/fight/vf3_away_batch118_adapter_2.c
    src/fight/vf3_away_batch118_adapter_20.c
    src/fight/vf3_away_batch118_adapter_21.c
    src/fight/vf3_away_batch118_adapter_22.c
    src/fight/vf3_away_batch118_adapter_23.c
    src/fight/vf3_away_batch118_adapter_24.c
    src/fight/vf3_away_batch118_adapter_25.c
    src/fight/vf3_away_batch118_adapter_26.c
    src/fight/vf3_away_batch118_adapter_27.c
    src/fight/vf3_away_batch118_adapter_3.c
    src/fight/vf3_away_batch118_adapter_4.c
    src/fight/vf3_away_batch118_adapter_5.c
    src/fight/vf3_away_batch118_adapter_6.c
    src/fight/vf3_away_batch118_adapter_7.c
    src/fight/vf3_away_batch118_adapter_8.c
    src/fight/vf3_away_batch118_adapter_9.c
    src/fight/vf3_away_batch119_adapter.c
    src/fight/vf3_away_batch119_adapter_0.c
    src/fight/vf3_away_batch119_adapter_1.c
    src/fight/vf3_away_batch119_adapter_2.c
    src/fight/vf3_away_batch119_adapter_3.c
    src/fight/vf3_away_batch119_adapter_4.c
    src/fight/vf3_away_batch119_adapter_5.c
    src/fight/vf3_away_batch119_adapter_6.c
    src/fight/vf3_away_batch119_adapter_7.c
    src/fight/vf3_away_batch11_adapter.c
    src/fight/vf3_away_batch11_adapter_0.c
    src/fight/vf3_away_batch11_adapter_1.c
    src/fight/vf3_away_batch11_adapter_10.c
    src/fight/vf3_away_batch11_adapter_11.c
    src/fight/vf3_away_batch11_adapter_12.c
    src/fight/vf3_away_batch11_adapter_13.c
    src/fight/vf3_away_batch11_adapter_14.c
    src/fight/vf3_away_batch11_adapter_15.c
    src/fight/vf3_away_batch11_adapter_16.c
    src/fight/vf3_away_batch11_adapter_17.c
    src/fight/vf3_away_batch11_adapter_18.c
    src/fight/vf3_away_batch11_adapter_19.c
    src/fight/vf3_away_batch11_adapter_2.c
    src/fight/vf3_away_batch11_adapter_20.c
    src/fight/vf3_away_batch11_adapter_21.c
    src/fight/vf3_away_batch11_adapter_22.c
    src/fight/vf3_away_batch11_adapter_23.c
    src/fight/vf3_away_batch11_adapter_24.c
    src/fight/vf3_away_batch11_adapter_25.c
    src/fight/vf3_away_batch11_adapter_26.c
    src/fight/vf3_away_batch11_adapter_27.c
    src/fight/vf3_away_batch11_adapter_28.c
    src/fight/vf3_away_batch11_adapter_29.c
    src/fight/vf3_away_batch11_adapter_3.c
    src/fight/vf3_away_batch11_adapter_30.c
    src/fight/vf3_away_batch11_adapter_31.c
    src/fight/vf3_away_batch11_adapter_32.c
    src/fight/vf3_away_batch11_adapter_33.c
    src/fight/vf3_away_batch11_adapter_34.c
    src/fight/vf3_away_batch11_adapter_35.c
    src/fight/vf3_away_batch11_adapter_36.c
    src/fight/vf3_away_batch11_adapter_37.c
    src/fight/vf3_away_batch11_adapter_38.c
    src/fight/vf3_away_batch11_adapter_39.c
    src/fight/vf3_away_batch11_adapter_4.c
    src/fight/vf3_away_batch11_adapter_40.c
    src/fight/vf3_away_batch11_adapter_41.c
    src/fight/vf3_away_batch11_adapter_42.c
    src/fight/vf3_away_batch11_adapter_43.c
    src/fight/vf3_away_batch11_adapter_44.c
    src/fight/vf3_away_batch11_adapter_45.c
    src/fight/vf3_away_batch11_adapter_46.c
    src/fight/vf3_away_batch11_adapter_47.c
    src/fight/vf3_away_batch11_adapter_48.c
    src/fight/vf3_away_batch11_adapter_49.c
    src/fight/vf3_away_batch11_adapter_5.c
    src/fight/vf3_away_batch11_adapter_50.c
    src/fight/vf3_away_batch11_adapter_51.c
    src/fight/vf3_away_batch11_adapter_52.c
    src/fight/vf3_away_batch11_adapter_53.c
    src/fight/vf3_away_batch11_adapter_54.c
    src/fight/vf3_away_batch11_adapter_55.c
    src/fight/vf3_away_batch11_adapter_56.c
    src/fight/vf3_away_batch11_adapter_57.c
    src/fight/vf3_away_batch11_adapter_58.c
    src/fight/vf3_away_batch11_adapter_59.c
    src/fight/vf3_away_batch11_adapter_6.c
    src/fight/vf3_away_batch11_adapter_60.c
    src/fight/vf3_away_batch11_adapter_61.c
    src/fight/vf3_away_batch11_adapter_62.c
    src/fight/vf3_away_batch11_adapter_7.c
    src/fight/vf3_away_batch11_adapter_8.c
    src/fight/vf3_away_batch11_adapter_9.c
    src/fight/vf3_away_batch120_adapter.c
    src/fight/vf3_away_batch120_adapter_0.c
    src/fight/vf3_away_batch120_adapter_1.c
    src/fight/vf3_away_batch120_adapter_10.c
    src/fight/vf3_away_batch120_adapter_11.c
    src/fight/vf3_away_batch120_adapter_12.c
    src/fight/vf3_away_batch120_adapter_13.c
    src/fight/vf3_away_batch120_adapter_14.c
    src/fight/vf3_away_batch120_adapter_15.c
    src/fight/vf3_away_batch120_adapter_16.c
    src/fight/vf3_away_batch120_adapter_17.c
    src/fight/vf3_away_batch120_adapter_18.c
    src/fight/vf3_away_batch120_adapter_19.c
    src/fight/vf3_away_batch120_adapter_2.c
    src/fight/vf3_away_batch120_adapter_20.c
    src/fight/vf3_away_batch120_adapter_21.c
    src/fight/vf3_away_batch120_adapter_22.c
    src/fight/vf3_away_batch120_adapter_23.c
    src/fight/vf3_away_batch120_adapter_24.c
    src/fight/vf3_away_batch120_adapter_25.c
    src/fight/vf3_away_batch120_adapter_26.c
    src/fight/vf3_away_batch120_adapter_27.c
    src/fight/vf3_away_batch120_adapter_28.c
    src/fight/vf3_away_batch120_adapter_29.c
    src/fight/vf3_away_batch120_adapter_3.c
    src/fight/vf3_away_batch120_adapter_30.c
    src/fight/vf3_away_batch120_adapter_31.c
    src/fight/vf3_away_batch120_adapter_32.c
    src/fight/vf3_away_batch120_adapter_33.c
    src/fight/vf3_away_batch120_adapter_34.c
    src/fight/vf3_away_batch120_adapter_35.c
    src/fight/vf3_away_batch120_adapter_4.c
    src/fight/vf3_away_batch120_adapter_5.c
    src/fight/vf3_away_batch120_adapter_6.c
    src/fight/vf3_away_batch120_adapter_7.c
    src/fight/vf3_away_batch120_adapter_8.c
    src/fight/vf3_away_batch120_adapter_9.c
    src/fight/vf3_away_batch121_adapter.c
    src/fight/vf3_away_batch121_adapter_0.c
    src/fight/vf3_away_batch121_adapter_1.c
    src/fight/vf3_away_batch121_adapter_10.c
    src/fight/vf3_away_batch121_adapter_11.c
    src/fight/vf3_away_batch121_adapter_12.c
    src/fight/vf3_away_batch121_adapter_13.c
    src/fight/vf3_away_batch121_adapter_14.c
    src/fight/vf3_away_batch121_adapter_15.c
    src/fight/vf3_away_batch121_adapter_16.c
    src/fight/vf3_away_batch121_adapter_17.c
    src/fight/vf3_away_batch121_adapter_18.c
    src/fight/vf3_away_batch121_adapter_19.c
    src/fight/vf3_away_batch121_adapter_2.c
    src/fight/vf3_away_batch121_adapter_20.c
    src/fight/vf3_away_batch121_adapter_21.c
    src/fight/vf3_away_batch121_adapter_22.c
    src/fight/vf3_away_batch121_adapter_3.c
    src/fight/vf3_away_batch121_adapter_4.c
    src/fight/vf3_away_batch121_adapter_5.c
    src/fight/vf3_away_batch121_adapter_6.c
    src/fight/vf3_away_batch121_adapter_7.c
    src/fight/vf3_away_batch121_adapter_8.c
    src/fight/vf3_away_batch121_adapter_9.c
    src/fight/vf3_away_batch122_adapter.c
    src/fight/vf3_away_batch122_adapter_0.c
    src/fight/vf3_away_batch122_adapter_1.c
    src/fight/vf3_away_batch122_adapter_2.c
    src/fight/vf3_away_batch122_adapter_3.c
    src/fight/vf3_away_batch122_adapter_4.c
    src/fight/vf3_away_batch123_adapter.c
    src/fight/vf3_away_batch123_adapter_0.c
    src/fight/vf3_away_batch123_adapter_1.c
    src/fight/vf3_away_batch124_adapter.c
    src/fight/vf3_away_batch124_adapter_0.c
    src/fight/vf3_away_batch124_adapter_1.c
    src/fight/vf3_away_batch124_adapter_2.c
    src/fight/vf3_away_batch124_adapter_3.c
    src/fight/vf3_away_batch124_adapter_4.c
    src/fight/vf3_away_batch124_adapter_5.c
    src/fight/vf3_away_batch124_adapter_6.c
    src/fight/vf3_away_batch124_adapter_7.c
    src/fight/vf3_away_batch124_adapter_8.c
    src/fight/vf3_away_batch125_adapter.c
    src/fight/vf3_away_batch125_adapter_0.c
    src/fight/vf3_away_batch125_adapter_1.c
    src/fight/vf3_away_batch126_adapter.c
    src/fight/vf3_away_batch126_adapter_0.c
    src/fight/vf3_away_batch126_adapter_1.c
    src/fight/vf3_away_batch126_adapter_2.c
    src/fight/vf3_away_batch126_adapter_3.c
    src/fight/vf3_away_batch126_adapter_4.c
    src/fight/vf3_away_batch126_adapter_5.c
    src/fight/vf3_away_batch127_adapter.c
    src/fight/vf3_away_batch127_adapter_0.c
    src/fight/vf3_away_batch127_adapter_1.c
    src/fight/vf3_away_batch127_adapter_10.c
    src/fight/vf3_away_batch127_adapter_11.c
    src/fight/vf3_away_batch127_adapter_2.c
    src/fight/vf3_away_batch127_adapter_3.c
    src/fight/vf3_away_batch127_adapter_4.c
    src/fight/vf3_away_batch127_adapter_5.c
    src/fight/vf3_away_batch127_adapter_6.c
    src/fight/vf3_away_batch127_adapter_7.c
    src/fight/vf3_away_batch127_adapter_8.c
    src/fight/vf3_away_batch127_adapter_9.c
    src/fight/vf3_away_batch128_adapter.c
    src/fight/vf3_away_batch128_adapter_0.c
    src/fight/vf3_away_batch128_adapter_1.c
    src/fight/vf3_away_batch128_adapter_2.c
    src/fight/vf3_away_batch128_adapter_3.c
    src/fight/vf3_away_batch128_adapter_4.c
    src/fight/vf3_away_batch129_adapter.c
    src/fight/vf3_away_batch129_adapter_0.c
    src/fight/vf3_away_batch129_adapter_1.c
    src/fight/vf3_away_batch129_adapter_2.c
    src/fight/vf3_away_batch129_adapter_3.c
    src/fight/vf3_away_batch129_adapter_4.c
    src/fight/vf3_away_batch129_adapter_5.c
    src/fight/vf3_away_batch129_adapter_6.c
    src/fight/vf3_away_batch129_adapter_7.c
    src/fight/vf3_away_batch129_adapter_8.c
    src/fight/vf3_away_batch12_adapter.c
    src/fight/vf3_away_batch12_adapter_0.c
    src/fight/vf3_away_batch12_adapter_1.c
    src/fight/vf3_away_batch12_adapter_10.c
    src/fight/vf3_away_batch12_adapter_11.c
    src/fight/vf3_away_batch12_adapter_12.c
    src/fight/vf3_away_batch12_adapter_13.c
    src/fight/vf3_away_batch12_adapter_14.c
    src/fight/vf3_away_batch12_adapter_15.c
    src/fight/vf3_away_batch12_adapter_16.c
    src/fight/vf3_away_batch12_adapter_17.c
    src/fight/vf3_away_batch12_adapter_18.c
    src/fight/vf3_away_batch12_adapter_19.c
    src/fight/vf3_away_batch12_adapter_2.c
    src/fight/vf3_away_batch12_adapter_20.c
    src/fight/vf3_away_batch12_adapter_21.c
    src/fight/vf3_away_batch12_adapter_3.c
    src/fight/vf3_away_batch12_adapter_4.c
    src/fight/vf3_away_batch12_adapter_5.c
    src/fight/vf3_away_batch12_adapter_6.c
    src/fight/vf3_away_batch12_adapter_7.c
    src/fight/vf3_away_batch12_adapter_8.c
    src/fight/vf3_away_batch12_adapter_9.c
    src/fight/vf3_away_batch130_adapter.c
    src/fight/vf3_away_batch130_adapter_0.c
    src/fight/vf3_away_batch130_adapter_1.c
    src/fight/vf3_away_batch130_adapter_2.c
    src/fight/vf3_away_batch130_adapter_3.c
    src/fight/vf3_away_batch130_adapter_4.c
    src/fight/vf3_away_batch130_adapter_5.c
    src/fight/vf3_away_batch130_adapter_6.c
    src/fight/vf3_away_batch130_adapter_7.c
    src/fight/vf3_away_batch130_adapter_8.c
    src/fight/vf3_away_batch130_adapter_9.c
    src/fight/vf3_away_batch131_adapter.c
    src/fight/vf3_away_batch131_adapter_0.c
    src/fight/vf3_away_batch131_adapter_1.c
    src/fight/vf3_away_batch131_adapter_2.c
    src/fight/vf3_away_batch132_adapter.c
    src/fight/vf3_away_batch132_adapter_0.c
    src/fight/vf3_away_batch132_adapter_1.c
    src/fight/vf3_away_batch132_adapter_2.c
    src/fight/vf3_away_batch133_adapter.c
    src/fight/vf3_away_batch133_adapter_0.c
    src/fight/vf3_away_batch133_adapter_1.c
    src/fight/vf3_away_batch133_adapter_10.c
    src/fight/vf3_away_batch133_adapter_11.c
    src/fight/vf3_away_batch133_adapter_12.c
    src/fight/vf3_away_batch133_adapter_13.c
    src/fight/vf3_away_batch133_adapter_14.c
    src/fight/vf3_away_batch133_adapter_15.c
    src/fight/vf3_away_batch133_adapter_16.c
    src/fight/vf3_away_batch133_adapter_17.c
    src/fight/vf3_away_batch133_adapter_18.c
    src/fight/vf3_away_batch133_adapter_2.c
    src/fight/vf3_away_batch133_adapter_3.c
    src/fight/vf3_away_batch133_adapter_4.c
    src/fight/vf3_away_batch133_adapter_5.c
    src/fight/vf3_away_batch133_adapter_6.c
    src/fight/vf3_away_batch133_adapter_7.c
    src/fight/vf3_away_batch133_adapter_8.c
    src/fight/vf3_away_batch133_adapter_9.c
    src/fight/vf3_away_batch134_adapter.c
    src/fight/vf3_away_batch134_adapter_0.c
    src/fight/vf3_away_batch134_adapter_1.c
    src/fight/vf3_away_batch134_adapter_10.c
    src/fight/vf3_away_batch134_adapter_11.c
    src/fight/vf3_away_batch134_adapter_12.c
    src/fight/vf3_away_batch134_adapter_13.c
    src/fight/vf3_away_batch134_adapter_14.c
    src/fight/vf3_away_batch134_adapter_15.c
    src/fight/vf3_away_batch134_adapter_16.c
    src/fight/vf3_away_batch134_adapter_17.c
    src/fight/vf3_away_batch134_adapter_18.c
    src/fight/vf3_away_batch134_adapter_19.c
    src/fight/vf3_away_batch134_adapter_2.c
    src/fight/vf3_away_batch134_adapter_20.c
    src/fight/vf3_away_batch134_adapter_21.c
    src/fight/vf3_away_batch134_adapter_22.c
    src/fight/vf3_away_batch134_adapter_23.c
    src/fight/vf3_away_batch134_adapter_24.c
    src/fight/vf3_away_batch134_adapter_25.c
    src/fight/vf3_away_batch134_adapter_26.c
    src/fight/vf3_away_batch134_adapter_27.c
    src/fight/vf3_away_batch134_adapter_3.c
    src/fight/vf3_away_batch134_adapter_4.c
    src/fight/vf3_away_batch134_adapter_5.c
    src/fight/vf3_away_batch134_adapter_6.c
    src/fight/vf3_away_batch134_adapter_7.c
    src/fight/vf3_away_batch134_adapter_8.c
    src/fight/vf3_away_batch134_adapter_9.c
    src/fight/vf3_away_batch135_adapter.c
    src/fight/vf3_away_batch135_adapter_0.c
    src/fight/vf3_away_batch135_adapter_1.c
    src/fight/vf3_away_batch135_adapter_2.c
    src/fight/vf3_away_batch135_adapter_3.c
    src/fight/vf3_away_batch135_adapter_4.c
    src/fight/vf3_away_batch135_adapter_5.c
    src/fight/vf3_away_batch135_adapter_6.c
    src/fight/vf3_away_batch135_adapter_7.c
    src/fight/vf3_away_batch136_adapter.c
    src/fight/vf3_away_batch136_adapter_0.c
    src/fight/vf3_away_batch136_adapter_1.c
    src/fight/vf3_away_batch136_adapter_2.c
    src/fight/vf3_away_batch136_adapter_3.c
    src/fight/vf3_away_batch137_adapter.c
    src/fight/vf3_away_batch137_adapter_0.c
    src/fight/vf3_away_batch137_adapter_1.c
    src/fight/vf3_away_batch137_adapter_2.c
    src/fight/vf3_away_batch137_adapter_3.c
    src/fight/vf3_away_batch137_adapter_4.c
    src/fight/vf3_away_batch137_adapter_5.c
    src/fight/vf3_away_batch138_adapter.c
    src/fight/vf3_away_batch138_adapter_0.c
    src/fight/vf3_away_batch138_adapter_1.c
    src/fight/vf3_away_batch138_adapter_2.c
    src/fight/vf3_away_batch138_adapter_3.c
    src/fight/vf3_away_batch138_adapter_4.c
    src/fight/vf3_away_batch138_adapter_5.c
    src/fight/vf3_away_batch138_adapter_6.c
    src/fight/vf3_away_batch138_adapter_7.c
    src/fight/vf3_away_batch138_adapter_8.c
    src/fight/vf3_away_batch139_adapter.c
    src/fight/vf3_away_batch139_adapter_0.c
    src/fight/vf3_away_batch139_adapter_1.c
    src/fight/vf3_away_batch139_adapter_2.c
    src/fight/vf3_away_batch139_adapter_3.c
    src/fight/vf3_away_batch139_adapter_4.c
    src/fight/vf3_away_batch139_adapter_5.c
    src/fight/vf3_away_batch139_adapter_6.c
    src/fight/vf3_away_batch139_adapter_7.c
    src/fight/vf3_away_batch139_adapter_8.c
    src/fight/vf3_away_batch139_adapter_9.c
    src/fight/vf3_away_batch13_adapter.c
    src/fight/vf3_away_batch13_adapter_0.c
    src/fight/vf3_away_batch13_adapter_1.c
    src/fight/vf3_away_batch13_adapter_10.c
    src/fight/vf3_away_batch13_adapter_11.c
    src/fight/vf3_away_batch13_adapter_12.c
    src/fight/vf3_away_batch13_adapter_13.c
    src/fight/vf3_away_batch13_adapter_14.c
    src/fight/vf3_away_batch13_adapter_15.c
    src/fight/vf3_away_batch13_adapter_16.c
    src/fight/vf3_away_batch13_adapter_17.c
    src/fight/vf3_away_batch13_adapter_18.c
    src/fight/vf3_away_batch13_adapter_19.c
    src/fight/vf3_away_batch13_adapter_2.c
    src/fight/vf3_away_batch13_adapter_20.c
    src/fight/vf3_away_batch13_adapter_3.c
    src/fight/vf3_away_batch13_adapter_4.c
    src/fight/vf3_away_batch13_adapter_5.c
    src/fight/vf3_away_batch13_adapter_6.c
    src/fight/vf3_away_batch13_adapter_7.c
    src/fight/vf3_away_batch13_adapter_8.c
    src/fight/vf3_away_batch13_adapter_9.c
    src/fight/vf3_away_batch140_adapter.c
    src/fight/vf3_away_batch140_adapter_0.c
    src/fight/vf3_away_batch140_adapter_1.c
    src/fight/vf3_away_batch140_adapter_2.c
    src/fight/vf3_away_batch140_adapter_3.c
    src/fight/vf3_away_batch140_adapter_4.c
    src/fight/vf3_away_batch140_adapter_5.c
    src/fight/vf3_away_batch140_adapter_6.c
    src/fight/vf3_away_batch140_adapter_7.c
    src/fight/vf3_away_batch141_adapter.c
    src/fight/vf3_away_batch141_adapter_0.c
    src/fight/vf3_away_batch141_adapter_1.c
    src/fight/vf3_away_batch141_adapter_2.c
    src/fight/vf3_away_batch141_adapter_3.c
    src/fight/vf3_away_batch142_adapter.c
    src/fight/vf3_away_batch142_adapter_0.c
    src/fight/vf3_away_batch142_adapter_1.c
    src/fight/vf3_away_batch142_adapter_2.c
    src/fight/vf3_away_batch143_adapter.c
    src/fight/vf3_away_batch143_adapter_0.c
    src/fight/vf3_away_batch143_adapter_1.c
    src/fight/vf3_away_batch144_adapter.c
    src/fight/vf3_away_batch144_adapter_0.c
    src/fight/vf3_away_batch144_adapter_1.c
    src/fight/vf3_away_batch145_adapter.c
    src/fight/vf3_away_batch145_adapter_0.c
    src/fight/vf3_away_batch145_adapter_1.c
    src/fight/vf3_away_batch145_adapter_2.c
    src/fight/vf3_away_batch145_adapter_3.c
    src/fight/vf3_away_batch146_adapter.c
    src/fight/vf3_away_batch146_adapter_0.c
    src/fight/vf3_away_batch146_adapter_1.c
    src/fight/vf3_away_batch147_adapter.c
    src/fight/vf3_away_batch147_adapter_0.c
    src/fight/vf3_away_batch147_adapter_1.c
    src/fight/vf3_away_batch147_adapter_2.c
    src/fight/vf3_away_batch148_adapter.c
    src/fight/vf3_away_batch148_adapter_0.c
    src/fight/vf3_away_batch148_adapter_1.c
    src/fight/vf3_away_batch148_adapter_2.c
    src/fight/vf3_away_batch148_adapter_3.c
    src/fight/vf3_away_batch148_adapter_4.c
    src/fight/vf3_away_batch148_adapter_5.c
    src/fight/vf3_away_batch148_adapter_6.c
    src/fight/vf3_away_batch148_adapter_7.c
    src/fight/vf3_away_batch149_adapter.c
    src/fight/vf3_away_batch149_adapter_0.c
    src/fight/vf3_away_batch149_adapter_1.c
    src/fight/vf3_away_batch149_adapter_2.c
    src/fight/vf3_away_batch14_adapter.c
    src/fight/vf3_away_batch14_adapter_0.c
    src/fight/vf3_away_batch14_adapter_1.c
    src/fight/vf3_away_batch14_adapter_10.c
    src/fight/vf3_away_batch14_adapter_11.c
    src/fight/vf3_away_batch14_adapter_12.c
    src/fight/vf3_away_batch14_adapter_13.c
    src/fight/vf3_away_batch14_adapter_14.c
    src/fight/vf3_away_batch14_adapter_15.c
    src/fight/vf3_away_batch14_adapter_16.c
    src/fight/vf3_away_batch14_adapter_17.c
    src/fight/vf3_away_batch14_adapter_18.c
    src/fight/vf3_away_batch14_adapter_19.c
    src/fight/vf3_away_batch14_adapter_2.c
    src/fight/vf3_away_batch14_adapter_20.c
    src/fight/vf3_away_batch14_adapter_21.c
    src/fight/vf3_away_batch14_adapter_22.c
    src/fight/vf3_away_batch14_adapter_23.c
    src/fight/vf3_away_batch14_adapter_24.c
    src/fight/vf3_away_batch14_adapter_25.c
    src/fight/vf3_away_batch14_adapter_26.c
    src/fight/vf3_away_batch14_adapter_3.c
    src/fight/vf3_away_batch14_adapter_4.c
    src/fight/vf3_away_batch14_adapter_5.c
    src/fight/vf3_away_batch14_adapter_6.c
    src/fight/vf3_away_batch14_adapter_7.c
    src/fight/vf3_away_batch14_adapter_8.c
    src/fight/vf3_away_batch14_adapter_9.c
    src/fight/vf3_away_batch150_adapter.c
    src/fight/vf3_away_batch150_adapter_0.c
    src/fight/vf3_away_batch150_adapter_1.c
    src/fight/vf3_away_batch150_adapter_2.c
    src/fight/vf3_away_batch151_adapter.c
    src/fight/vf3_away_batch151_adapter_0.c
    src/fight/vf3_away_batch151_adapter_1.c
    src/fight/vf3_away_batch151_adapter_2.c
    src/fight/vf3_away_batch152_adapter.c
    src/fight/vf3_away_batch152_adapter_0.c
    src/fight/vf3_away_batch152_adapter_1.c
    src/fight/vf3_away_batch152_adapter_2.c
    src/fight/vf3_away_batch153_adapter.c
    src/fight/vf3_away_batch153_adapter_0.c
    src/fight/vf3_away_batch153_adapter_1.c
    src/fight/vf3_away_batch153_adapter_2.c
    src/fight/vf3_away_batch154_adapter.c
    src/fight/vf3_away_batch154_adapter_0.c
    src/fight/vf3_away_batch154_adapter_1.c
    src/fight/vf3_away_batch154_adapter_2.c
    src/fight/vf3_away_batch155_adapter.c
    src/fight/vf3_away_batch155_adapter_0.c
    src/fight/vf3_away_batch155_adapter_1.c
    src/fight/vf3_away_batch155_adapter_2.c
    src/fight/vf3_away_batch156_adapter.c
    src/fight/vf3_away_batch156_adapter_0.c
    src/fight/vf3_away_batch156_adapter_1.c
    src/fight/vf3_away_batch156_adapter_2.c
    src/fight/vf3_away_batch157_adapter.c
    src/fight/vf3_away_batch157_adapter_0.c
    src/fight/vf3_away_batch157_adapter_1.c
    src/fight/vf3_away_batch157_adapter_2.c
    src/fight/vf3_away_batch158_adapter.c
    src/fight/vf3_away_batch158_adapter_0.c
    src/fight/vf3_away_batch158_adapter_1.c
    src/fight/vf3_away_batch158_adapter_2.c
    src/fight/vf3_away_batch158_adapter_3.c
    src/fight/vf3_away_batch158_adapter_4.c
    src/fight/vf3_away_batch158_adapter_5.c
    src/fight/vf3_away_batch158_adapter_6.c
    src/fight/vf3_away_batch158_adapter_7.c
    src/fight/vf3_away_batch158_adapter_8.c
    src/fight/vf3_away_batch158_adapter_9.c
    src/fight/vf3_away_batch159_adapter.c
    src/fight/vf3_away_batch159_adapter_0.c
    src/fight/vf3_away_batch159_adapter_1.c
    src/fight/vf3_away_batch159_adapter_2.c
    src/fight/vf3_away_batch159_adapter_3.c
    src/fight/vf3_away_batch159_adapter_4.c
    src/fight/vf3_away_batch159_adapter_5.c
    src/fight/vf3_away_batch15_adapter.c
    src/fight/vf3_away_batch15_adapter_0.c
    src/fight/vf3_away_batch15_adapter_1.c
    src/fight/vf3_away_batch15_adapter_10.c
    src/fight/vf3_away_batch15_adapter_11.c
    src/fight/vf3_away_batch15_adapter_12.c
    src/fight/vf3_away_batch15_adapter_2.c
    src/fight/vf3_away_batch15_adapter_3.c
    src/fight/vf3_away_batch15_adapter_4.c
    src/fight/vf3_away_batch15_adapter_5.c
    src/fight/vf3_away_batch15_adapter_6.c
    src/fight/vf3_away_batch15_adapter_7.c
    src/fight/vf3_away_batch15_adapter_8.c
    src/fight/vf3_away_batch15_adapter_9.c
    src/fight/vf3_away_batch160_adapter.c
    src/fight/vf3_away_batch160_adapter_0.c
    src/fight/vf3_away_batch160_adapter_1.c
    src/fight/vf3_away_batch161_adapter.c
    src/fight/vf3_away_batch161_adapter_0.c
    src/fight/vf3_away_batch161_adapter_1.c
    src/fight/vf3_away_batch161_adapter_2.c
    src/fight/vf3_away_batch161_adapter_3.c
    src/fight/vf3_away_batch162_adapter.c
    src/fight/vf3_away_batch162_adapter_0.c
    src/fight/vf3_away_batch162_adapter_1.c
    src/fight/vf3_away_batch162_adapter_2.c
    src/fight/vf3_away_batch162_adapter_3.c
    src/fight/vf3_away_batch163_adapter.c
    src/fight/vf3_away_batch163_adapter_0.c
    src/fight/vf3_away_batch163_adapter_1.c
    src/fight/vf3_away_batch163_adapter_10.c
    src/fight/vf3_away_batch163_adapter_11.c
    src/fight/vf3_away_batch163_adapter_12.c
    src/fight/vf3_away_batch163_adapter_2.c
    src/fight/vf3_away_batch163_adapter_3.c
    src/fight/vf3_away_batch163_adapter_4.c
    src/fight/vf3_away_batch163_adapter_5.c
    src/fight/vf3_away_batch163_adapter_6.c
    src/fight/vf3_away_batch163_adapter_7.c
    src/fight/vf3_away_batch163_adapter_8.c
    src/fight/vf3_away_batch163_adapter_9.c
    src/fight/vf3_away_batch164_adapter.c
    src/fight/vf3_away_batch164_adapter_0.c
    src/fight/vf3_away_batch164_adapter_1.c
    src/fight/vf3_away_batch164_adapter_2.c
    src/fight/vf3_away_batch164_adapter_3.c
    src/fight/vf3_away_batch164_adapter_4.c
    src/fight/vf3_away_batch165_adapter.c
    src/fight/vf3_away_batch165_adapter_0.c
    src/fight/vf3_away_batch165_adapter_1.c
    src/fight/vf3_away_batch165_adapter_2.c
    src/fight/vf3_away_batch165_adapter_3.c
    src/fight/vf3_away_batch165_adapter_4.c
    src/fight/vf3_away_batch165_adapter_5.c
    src/fight/vf3_away_batch166_adapter.c
    src/fight/vf3_away_batch166_adapter_0.c
    src/fight/vf3_away_batch166_adapter_1.c
    src/fight/vf3_away_batch166_adapter_10.c
    src/fight/vf3_away_batch166_adapter_11.c
    src/fight/vf3_away_batch166_adapter_2.c
    src/fight/vf3_away_batch166_adapter_3.c
    src/fight/vf3_away_batch166_adapter_4.c
    src/fight/vf3_away_batch166_adapter_5.c
    src/fight/vf3_away_batch166_adapter_6.c
    src/fight/vf3_away_batch166_adapter_7.c
    src/fight/vf3_away_batch166_adapter_8.c
    src/fight/vf3_away_batch166_adapter_9.c
    src/fight/vf3_away_batch167_adapter.c
    src/fight/vf3_away_batch167_adapter_0.c
    src/fight/vf3_away_batch167_adapter_1.c
    src/fight/vf3_away_batch167_adapter_10.c
    src/fight/vf3_away_batch167_adapter_11.c
    src/fight/vf3_away_batch167_adapter_12.c
    src/fight/vf3_away_batch167_adapter_13.c
    src/fight/vf3_away_batch167_adapter_14.c
    src/fight/vf3_away_batch167_adapter_15.c
    src/fight/vf3_away_batch167_adapter_16.c
    src/fight/vf3_away_batch167_adapter_17.c
    src/fight/vf3_away_batch167_adapter_18.c
    src/fight/vf3_away_batch167_adapter_19.c
    src/fight/vf3_away_batch167_adapter_2.c
    src/fight/vf3_away_batch167_adapter_20.c
    src/fight/vf3_away_batch167_adapter_21.c
    src/fight/vf3_away_batch167_adapter_22.c
    src/fight/vf3_away_batch167_adapter_23.c
    src/fight/vf3_away_batch167_adapter_24.c
    src/fight/vf3_away_batch167_adapter_25.c
    src/fight/vf3_away_batch167_adapter_26.c
    src/fight/vf3_away_batch167_adapter_27.c
    src/fight/vf3_away_batch167_adapter_28.c
    src/fight/vf3_away_batch167_adapter_29.c
    src/fight/vf3_away_batch167_adapter_3.c
    src/fight/vf3_away_batch167_adapter_30.c
    src/fight/vf3_away_batch167_adapter_31.c
    src/fight/vf3_away_batch167_adapter_4.c
    src/fight/vf3_away_batch167_adapter_5.c
    src/fight/vf3_away_batch167_adapter_6.c
    src/fight/vf3_away_batch167_adapter_7.c
    src/fight/vf3_away_batch167_adapter_8.c
    src/fight/vf3_away_batch167_adapter_9.c
    src/fight/vf3_away_batch168_adapter.c
    src/fight/vf3_away_batch168_adapter_0.c
    src/fight/vf3_away_batch168_adapter_1.c
    src/fight/vf3_away_batch168_adapter_2.c
    src/fight/vf3_away_batch168_adapter_3.c
    src/fight/vf3_away_batch168_adapter_4.c
    src/fight/vf3_away_batch168_adapter_5.c
    src/fight/vf3_away_batch168_adapter_6.c
    src/fight/vf3_away_batch169_adapter.c
    src/fight/vf3_away_batch169_adapter_0.c
    src/fight/vf3_away_batch16_adapter.c
    src/fight/vf3_away_batch16_adapter_0.c
    src/fight/vf3_away_batch16_adapter_1.c
    src/fight/vf3_away_batch16_adapter_10.c
    src/fight/vf3_away_batch16_adapter_11.c
    src/fight/vf3_away_batch16_adapter_12.c
    src/fight/vf3_away_batch16_adapter_13.c
    src/fight/vf3_away_batch16_adapter_14.c
    src/fight/vf3_away_batch16_adapter_15.c
    src/fight/vf3_away_batch16_adapter_16.c
    src/fight/vf3_away_batch16_adapter_17.c
    src/fight/vf3_away_batch16_adapter_18.c
    src/fight/vf3_away_batch16_adapter_19.c
    src/fight/vf3_away_batch16_adapter_2.c
    src/fight/vf3_away_batch16_adapter_20.c
    src/fight/vf3_away_batch16_adapter_21.c
    src/fight/vf3_away_batch16_adapter_22.c
    src/fight/vf3_away_batch16_adapter_23.c
    src/fight/vf3_away_batch16_adapter_3.c
    src/fight/vf3_away_batch16_adapter_4.c
    src/fight/vf3_away_batch16_adapter_5.c
    src/fight/vf3_away_batch16_adapter_6.c
    src/fight/vf3_away_batch16_adapter_7.c
    src/fight/vf3_away_batch16_adapter_8.c
    src/fight/vf3_away_batch16_adapter_9.c
    src/fight/vf3_away_batch170_adapter.c
    src/fight/vf3_away_batch170_adapter_0.c
    src/fight/vf3_away_batch170_adapter_1.c
    src/fight/vf3_away_batch170_adapter_2.c
    src/fight/vf3_away_batch171_adapter.c
    src/fight/vf3_away_batch171_adapter_0.c
    src/fight/vf3_away_batch171_adapter_1.c
    src/fight/vf3_away_batch172_adapter.c
    src/fight/vf3_away_batch172_adapter_0.c
    src/fight/vf3_away_batch172_adapter_1.c
    src/fight/vf3_away_batch172_adapter_2.c
    src/fight/vf3_away_batch172_adapter_3.c
    src/fight/vf3_away_batch173_adapter.c
    src/fight/vf3_away_batch173_adapter_0.c
    src/fight/vf3_away_batch174_adapter.c
    src/fight/vf3_away_batch174_adapter_0.c
    src/fight/vf3_away_batch174_adapter_1.c
    src/fight/vf3_away_batch174_adapter_10.c
    src/fight/vf3_away_batch174_adapter_11.c
    src/fight/vf3_away_batch174_adapter_12.c
    src/fight/vf3_away_batch174_adapter_13.c
    src/fight/vf3_away_batch174_adapter_14.c
    src/fight/vf3_away_batch174_adapter_15.c
    src/fight/vf3_away_batch174_adapter_16.c
    src/fight/vf3_away_batch174_adapter_17.c
    src/fight/vf3_away_batch174_adapter_18.c
    src/fight/vf3_away_batch174_adapter_19.c
    src/fight/vf3_away_batch174_adapter_2.c
    src/fight/vf3_away_batch174_adapter_20.c
    src/fight/vf3_away_batch174_adapter_21.c
    src/fight/vf3_away_batch174_adapter_22.c
    src/fight/vf3_away_batch174_adapter_23.c
    src/fight/vf3_away_batch174_adapter_24.c
    src/fight/vf3_away_batch174_adapter_25.c
    src/fight/vf3_away_batch174_adapter_26.c
    src/fight/vf3_away_batch174_adapter_27.c
    src/fight/vf3_away_batch174_adapter_3.c
    src/fight/vf3_away_batch174_adapter_4.c
    src/fight/vf3_away_batch174_adapter_5.c
    src/fight/vf3_away_batch174_adapter_6.c
    src/fight/vf3_away_batch174_adapter_7.c
    src/fight/vf3_away_batch174_adapter_8.c
    src/fight/vf3_away_batch174_adapter_9.c
    src/fight/vf3_away_batch175_adapter.c
    src/fight/vf3_away_batch175_adapter_0.c
    src/fight/vf3_away_batch175_adapter_1.c
    src/fight/vf3_away_batch175_adapter_10.c
    src/fight/vf3_away_batch175_adapter_11.c
    src/fight/vf3_away_batch175_adapter_12.c
    src/fight/vf3_away_batch175_adapter_13.c
    src/fight/vf3_away_batch175_adapter_14.c
    src/fight/vf3_away_batch175_adapter_15.c
    src/fight/vf3_away_batch175_adapter_16.c
    src/fight/vf3_away_batch175_adapter_17.c
    src/fight/vf3_away_batch175_adapter_18.c
    src/fight/vf3_away_batch175_adapter_19.c
    src/fight/vf3_away_batch175_adapter_2.c
    src/fight/vf3_away_batch175_adapter_20.c
    src/fight/vf3_away_batch175_adapter_21.c
    src/fight/vf3_away_batch175_adapter_22.c
    src/fight/vf3_away_batch175_adapter_23.c
    src/fight/vf3_away_batch175_adapter_24.c
    src/fight/vf3_away_batch175_adapter_25.c
    src/fight/vf3_away_batch175_adapter_26.c
    src/fight/vf3_away_batch175_adapter_27.c
    src/fight/vf3_away_batch175_adapter_28.c
    src/fight/vf3_away_batch175_adapter_29.c
    src/fight/vf3_away_batch175_adapter_3.c
    src/fight/vf3_away_batch175_adapter_30.c
    src/fight/vf3_away_batch175_adapter_31.c
    src/fight/vf3_away_batch175_adapter_32.c
    src/fight/vf3_away_batch175_adapter_33.c
    src/fight/vf3_away_batch175_adapter_34.c
    src/fight/vf3_away_batch175_adapter_35.c
    src/fight/vf3_away_batch175_adapter_36.c
    src/fight/vf3_away_batch175_adapter_4.c
    src/fight/vf3_away_batch175_adapter_5.c
    src/fight/vf3_away_batch175_adapter_6.c
    src/fight/vf3_away_batch175_adapter_7.c
    src/fight/vf3_away_batch175_adapter_8.c
    src/fight/vf3_away_batch175_adapter_9.c
    src/fight/vf3_away_batch176_adapter.c
    src/fight/vf3_away_batch176_adapter_0.c
    src/fight/vf3_away_batch176_adapter_1.c
    src/fight/vf3_away_batch176_adapter_10.c
    src/fight/vf3_away_batch176_adapter_11.c
    src/fight/vf3_away_batch176_adapter_12.c
    src/fight/vf3_away_batch176_adapter_13.c
    src/fight/vf3_away_batch176_adapter_14.c
    src/fight/vf3_away_batch176_adapter_15.c
    src/fight/vf3_away_batch176_adapter_16.c
    src/fight/vf3_away_batch176_adapter_17.c
    src/fight/vf3_away_batch176_adapter_18.c
    src/fight/vf3_away_batch176_adapter_19.c
    src/fight/vf3_away_batch176_adapter_2.c
    src/fight/vf3_away_batch176_adapter_20.c
    src/fight/vf3_away_batch176_adapter_21.c
    src/fight/vf3_away_batch176_adapter_22.c
    src/fight/vf3_away_batch176_adapter_23.c
    src/fight/vf3_away_batch176_adapter_24.c
    src/fight/vf3_away_batch176_adapter_25.c
    src/fight/vf3_away_batch176_adapter_26.c
    src/fight/vf3_away_batch176_adapter_27.c
    src/fight/vf3_away_batch176_adapter_28.c
    src/fight/vf3_away_batch176_adapter_29.c
    src/fight/vf3_away_batch176_adapter_3.c
    src/fight/vf3_away_batch176_adapter_30.c
    src/fight/vf3_away_batch176_adapter_31.c
    src/fight/vf3_away_batch176_adapter_32.c
    src/fight/vf3_away_batch176_adapter_33.c
    src/fight/vf3_away_batch176_adapter_34.c
    src/fight/vf3_away_batch176_adapter_35.c
    src/fight/vf3_away_batch176_adapter_36.c
    src/fight/vf3_away_batch176_adapter_4.c
    src/fight/vf3_away_batch176_adapter_5.c
    src/fight/vf3_away_batch176_adapter_6.c
    src/fight/vf3_away_batch176_adapter_7.c
    src/fight/vf3_away_batch176_adapter_8.c
    src/fight/vf3_away_batch176_adapter_9.c
    src/fight/vf3_away_batch177_adapter.c
    src/fight/vf3_away_batch177_adapter_0.c
    src/fight/vf3_away_batch177_adapter_1.c
    src/fight/vf3_away_batch177_adapter_10.c
    src/fight/vf3_away_batch177_adapter_11.c
    src/fight/vf3_away_batch177_adapter_12.c
    src/fight/vf3_away_batch177_adapter_13.c
    src/fight/vf3_away_batch177_adapter_14.c
    src/fight/vf3_away_batch177_adapter_15.c
    src/fight/vf3_away_batch177_adapter_2.c
    src/fight/vf3_away_batch177_adapter_3.c
    src/fight/vf3_away_batch177_adapter_4.c
    src/fight/vf3_away_batch177_adapter_5.c
    src/fight/vf3_away_batch177_adapter_6.c
    src/fight/vf3_away_batch177_adapter_7.c
    src/fight/vf3_away_batch177_adapter_8.c
    src/fight/vf3_away_batch177_adapter_9.c
    src/fight/vf3_away_batch178_adapter.c
    src/fight/vf3_away_batch178_adapter_0.c
    src/fight/vf3_away_batch178_adapter_1.c
    src/fight/vf3_away_batch178_adapter_2.c
    src/fight/vf3_away_batch178_adapter_3.c
    src/fight/vf3_away_batch178_adapter_4.c
    src/fight/vf3_away_batch178_adapter_5.c
    src/fight/vf3_away_batch178_adapter_6.c
    src/fight/vf3_away_batch178_adapter_7.c
    src/fight/vf3_away_batch179_adapter.c
    src/fight/vf3_away_batch179_adapter_0.c
    src/fight/vf3_away_batch179_adapter_1.c
    src/fight/vf3_away_batch179_adapter_10.c
    src/fight/vf3_away_batch179_adapter_11.c
    src/fight/vf3_away_batch179_adapter_12.c
    src/fight/vf3_away_batch179_adapter_13.c
    src/fight/vf3_away_batch179_adapter_14.c
    src/fight/vf3_away_batch179_adapter_15.c
    src/fight/vf3_away_batch179_adapter_16.c
    src/fight/vf3_away_batch179_adapter_17.c
    src/fight/vf3_away_batch179_adapter_18.c
    src/fight/vf3_away_batch179_adapter_2.c
    src/fight/vf3_away_batch179_adapter_3.c
    src/fight/vf3_away_batch179_adapter_4.c
    src/fight/vf3_away_batch179_adapter_5.c
    src/fight/vf3_away_batch179_adapter_6.c
    src/fight/vf3_away_batch179_adapter_7.c
    src/fight/vf3_away_batch179_adapter_8.c
    src/fight/vf3_away_batch179_adapter_9.c
    src/fight/vf3_away_batch17_adapter.c
    src/fight/vf3_away_batch17_adapter_0.c
    src/fight/vf3_away_batch17_adapter_1.c
    src/fight/vf3_away_batch17_adapter_10.c
    src/fight/vf3_away_batch17_adapter_11.c
    src/fight/vf3_away_batch17_adapter_12.c
    src/fight/vf3_away_batch17_adapter_13.c
    src/fight/vf3_away_batch17_adapter_14.c
    src/fight/vf3_away_batch17_adapter_15.c
    src/fight/vf3_away_batch17_adapter_16.c
    src/fight/vf3_away_batch17_adapter_17.c
    src/fight/vf3_away_batch17_adapter_2.c
    src/fight/vf3_away_batch17_adapter_3.c
    src/fight/vf3_away_batch17_adapter_4.c
    src/fight/vf3_away_batch17_adapter_5.c
    src/fight/vf3_away_batch17_adapter_6.c
    src/fight/vf3_away_batch17_adapter_7.c
    src/fight/vf3_away_batch17_adapter_8.c
    src/fight/vf3_away_batch17_adapter_9.c
    src/fight/vf3_away_batch180_adapter.c
    src/fight/vf3_away_batch180_adapter_0.c
    src/fight/vf3_away_batch180_adapter_1.c
    src/fight/vf3_away_batch180_adapter_10.c
    src/fight/vf3_away_batch180_adapter_11.c
    src/fight/vf3_away_batch180_adapter_12.c
    src/fight/vf3_away_batch180_adapter_13.c
    src/fight/vf3_away_batch180_adapter_14.c
    src/fight/vf3_away_batch180_adapter_15.c
    src/fight/vf3_away_batch180_adapter_16.c
    src/fight/vf3_away_batch180_adapter_17.c
    src/fight/vf3_away_batch180_adapter_18.c
    src/fight/vf3_away_batch180_adapter_19.c
    src/fight/vf3_away_batch180_adapter_2.c
    src/fight/vf3_away_batch180_adapter_20.c
    src/fight/vf3_away_batch180_adapter_21.c
    src/fight/vf3_away_batch180_adapter_22.c
    src/fight/vf3_away_batch180_adapter_23.c
    src/fight/vf3_away_batch180_adapter_24.c
    src/fight/vf3_away_batch180_adapter_25.c
    src/fight/vf3_away_batch180_adapter_26.c
    src/fight/vf3_away_batch180_adapter_27.c
    src/fight/vf3_away_batch180_adapter_28.c
    src/fight/vf3_away_batch180_adapter_29.c
    src/fight/vf3_away_batch180_adapter_3.c
    src/fight/vf3_away_batch180_adapter_30.c
    src/fight/vf3_away_batch180_adapter_31.c
    src/fight/vf3_away_batch180_adapter_4.c
    src/fight/vf3_away_batch180_adapter_5.c
    src/fight/vf3_away_batch180_adapter_6.c
    src/fight/vf3_away_batch180_adapter_7.c
    src/fight/vf3_away_batch180_adapter_8.c
    src/fight/vf3_away_batch180_adapter_9.c
    src/fight/vf3_away_batch181_adapter.c
    src/fight/vf3_away_batch181_adapter_0.c
    src/fight/vf3_away_batch181_adapter_1.c
    src/fight/vf3_away_batch181_adapter_10.c
    src/fight/vf3_away_batch181_adapter_11.c
    src/fight/vf3_away_batch181_adapter_12.c
    src/fight/vf3_away_batch181_adapter_13.c
    src/fight/vf3_away_batch181_adapter_14.c
    src/fight/vf3_away_batch181_adapter_15.c
    src/fight/vf3_away_batch181_adapter_16.c
    src/fight/vf3_away_batch181_adapter_17.c
    src/fight/vf3_away_batch181_adapter_18.c
    src/fight/vf3_away_batch181_adapter_19.c
    src/fight/vf3_away_batch181_adapter_2.c
    src/fight/vf3_away_batch181_adapter_20.c
    src/fight/vf3_away_batch181_adapter_21.c
    src/fight/vf3_away_batch181_adapter_3.c
    src/fight/vf3_away_batch181_adapter_4.c
    src/fight/vf3_away_batch181_adapter_5.c
    src/fight/vf3_away_batch181_adapter_6.c
    src/fight/vf3_away_batch181_adapter_7.c
    src/fight/vf3_away_batch181_adapter_8.c
    src/fight/vf3_away_batch181_adapter_9.c
    src/fight/vf3_away_batch182_adapter.c
    src/fight/vf3_away_batch182_adapter_0.c
    src/fight/vf3_away_batch182_adapter_1.c
    src/fight/vf3_away_batch182_adapter_2.c
    src/fight/vf3_away_batch182_adapter_3.c
    src/fight/vf3_away_batch183_adapter.c
    src/fight/vf3_away_batch183_adapter_0.c
    src/fight/vf3_away_batch183_adapter_1.c
    src/fight/vf3_away_batch183_adapter_2.c
    src/fight/vf3_away_batch183_adapter_3.c
    src/fight/vf3_away_batch183_adapter_4.c
    src/fight/vf3_away_batch184_adapter.c
    src/fight/vf3_away_batch184_adapter_0.c
    src/fight/vf3_away_batch184_adapter_1.c
    src/fight/vf3_away_batch185_adapter.c
    src/fight/vf3_away_batch185_adapter_0.c
    src/fight/vf3_away_batch186_adapter.c
    src/fight/vf3_away_batch186_adapter_0.c
    src/fight/vf3_away_batch186_adapter_1.c
    src/fight/vf3_away_batch186_adapter_2.c
    src/fight/vf3_away_batch186_adapter_3.c
    src/fight/vf3_away_batch186_adapter_4.c
    src/fight/vf3_away_batch186_adapter_5.c
    src/fight/vf3_away_batch186_adapter_6.c
    src/fight/vf3_away_batch186_adapter_7.c
    src/fight/vf3_away_batch186_adapter_8.c
    src/fight/vf3_away_batch187_adapter.c
    src/fight/vf3_away_batch187_adapter_0.c
    src/fight/vf3_away_batch187_adapter_1.c
    src/fight/vf3_away_batch188_adapter.c
    src/fight/vf3_away_batch188_adapter_0.c
    src/fight/vf3_away_batch188_adapter_1.c
    src/fight/vf3_away_batch189_adapter.c
    src/fight/vf3_away_batch189_adapter_0.c
    src/fight/vf3_away_batch189_adapter_1.c
    src/fight/vf3_away_batch189_adapter_2.c
    src/fight/vf3_away_batch189_adapter_3.c
    src/fight/vf3_away_batch189_adapter_4.c
    src/fight/vf3_away_batch189_adapter_5.c
    src/fight/vf3_away_batch18_adapter.c
    src/fight/vf3_away_batch18_adapter_0.c
    src/fight/vf3_away_batch18_adapter_1.c
    src/fight/vf3_away_batch18_adapter_10.c
    src/fight/vf3_away_batch18_adapter_11.c
    src/fight/vf3_away_batch18_adapter_12.c
    src/fight/vf3_away_batch18_adapter_13.c
    src/fight/vf3_away_batch18_adapter_14.c
    src/fight/vf3_away_batch18_adapter_15.c
    src/fight/vf3_away_batch18_adapter_16.c
    src/fight/vf3_away_batch18_adapter_17.c
    src/fight/vf3_away_batch18_adapter_18.c
    src/fight/vf3_away_batch18_adapter_19.c
    src/fight/vf3_away_batch18_adapter_2.c
    src/fight/vf3_away_batch18_adapter_20.c
    src/fight/vf3_away_batch18_adapter_21.c
    src/fight/vf3_away_batch18_adapter_22.c
    src/fight/vf3_away_batch18_adapter_23.c
    src/fight/vf3_away_batch18_adapter_24.c
    src/fight/vf3_away_batch18_adapter_25.c
    src/fight/vf3_away_batch18_adapter_26.c
    src/fight/vf3_away_batch18_adapter_27.c
    src/fight/vf3_away_batch18_adapter_28.c
    src/fight/vf3_away_batch18_adapter_29.c
    src/fight/vf3_away_batch18_adapter_3.c
    src/fight/vf3_away_batch18_adapter_30.c
    src/fight/vf3_away_batch18_adapter_31.c
    src/fight/vf3_away_batch18_adapter_32.c
    src/fight/vf3_away_batch18_adapter_33.c
    src/fight/vf3_away_batch18_adapter_34.c
    src/fight/vf3_away_batch18_adapter_35.c
    src/fight/vf3_away_batch18_adapter_36.c
    src/fight/vf3_away_batch18_adapter_37.c
    src/fight/vf3_away_batch18_adapter_38.c
    src/fight/vf3_away_batch18_adapter_39.c
    src/fight/vf3_away_batch18_adapter_4.c
    src/fight/vf3_away_batch18_adapter_40.c
    src/fight/vf3_away_batch18_adapter_41.c
    src/fight/vf3_away_batch18_adapter_42.c
    src/fight/vf3_away_batch18_adapter_43.c
    src/fight/vf3_away_batch18_adapter_44.c
    src/fight/vf3_away_batch18_adapter_45.c
    src/fight/vf3_away_batch18_adapter_46.c
    src/fight/vf3_away_batch18_adapter_47.c
    src/fight/vf3_away_batch18_adapter_48.c
    src/fight/vf3_away_batch18_adapter_49.c
    src/fight/vf3_away_batch18_adapter_5.c
    src/fight/vf3_away_batch18_adapter_50.c
    src/fight/vf3_away_batch18_adapter_51.c
    src/fight/vf3_away_batch18_adapter_52.c
    src/fight/vf3_away_batch18_adapter_53.c
    src/fight/vf3_away_batch18_adapter_54.c
    src/fight/vf3_away_batch18_adapter_55.c
    src/fight/vf3_away_batch18_adapter_56.c
    src/fight/vf3_away_batch18_adapter_57.c
    src/fight/vf3_away_batch18_adapter_58.c
    src/fight/vf3_away_batch18_adapter_59.c
    src/fight/vf3_away_batch18_adapter_6.c
    src/fight/vf3_away_batch18_adapter_60.c
    src/fight/vf3_away_batch18_adapter_61.c
    src/fight/vf3_away_batch18_adapter_62.c
    src/fight/vf3_away_batch18_adapter_63.c
    src/fight/vf3_away_batch18_adapter_7.c
    src/fight/vf3_away_batch18_adapter_8.c
    src/fight/vf3_away_batch18_adapter_9.c
    src/fight/vf3_away_batch190_adapter.c
    src/fight/vf3_away_batch190_adapter_0.c
    src/fight/vf3_away_batch190_adapter_1.c
    src/fight/vf3_away_batch190_adapter_2.c
    src/fight/vf3_away_batch190_adapter_3.c
    src/fight/vf3_away_batch190_adapter_4.c
    src/fight/vf3_away_batch191_adapter.c
    src/fight/vf3_away_batch191_adapter_0.c
    src/fight/vf3_away_batch191_adapter_1.c
    src/fight/vf3_away_batch191_adapter_2.c
    src/fight/vf3_away_batch191_adapter_3.c
    src/fight/vf3_away_batch191_adapter_4.c
    src/fight/vf3_away_batch191_adapter_5.c
    src/fight/vf3_away_batch191_adapter_6.c
    src/fight/vf3_away_batch191_adapter_7.c
    src/fight/vf3_away_batch191_adapter_8.c
    src/fight/vf3_away_batch192_adapter.c
    src/fight/vf3_away_batch192_adapter_0.c
    src/fight/vf3_away_batch192_adapter_1.c
    src/fight/vf3_away_batch192_adapter_2.c
    src/fight/vf3_away_batch192_adapter_3.c
    src/fight/vf3_away_batch193_adapter.c
    src/fight/vf3_away_batch193_adapter_0.c
    src/fight/vf3_away_batch193_adapter_1.c
    src/fight/vf3_away_batch193_adapter_2.c
    src/fight/vf3_away_batch193_adapter_3.c
    src/fight/vf3_away_batch193_adapter_4.c
    src/fight/vf3_away_batch193_adapter_5.c
    src/fight/vf3_away_batch193_adapter_6.c
    src/fight/vf3_away_batch193_adapter_7.c
    src/fight/vf3_away_batch194_adapter.c
    src/fight/vf3_away_batch194_adapter_0.c
    src/fight/vf3_away_batch194_adapter_1.c
    src/fight/vf3_away_batch194_adapter_2.c
    src/fight/vf3_away_batch194_adapter_3.c
    src/fight/vf3_away_batch194_adapter_4.c
    src/fight/vf3_away_batch194_adapter_5.c
    src/fight/vf3_away_batch194_adapter_6.c
    src/fight/vf3_away_batch194_adapter_7.c
    src/fight/vf3_away_batch194_adapter_8.c
    src/fight/vf3_away_batch194_adapter_9.c
    src/fight/vf3_away_batch195_adapter.c
    src/fight/vf3_away_batch195_adapter_0.c
    src/fight/vf3_away_batch195_adapter_1.c
    src/fight/vf3_away_batch195_adapter_2.c
    src/fight/vf3_away_batch195_adapter_3.c
    src/fight/vf3_away_batch195_adapter_4.c
    src/fight/vf3_away_batch195_adapter_5.c
    src/fight/vf3_away_batch195_adapter_6.c
    src/fight/vf3_away_batch195_adapter_7.c
    src/fight/vf3_away_batch195_adapter_8.c
    src/fight/vf3_away_batch195_adapter_9.c
    src/fight/vf3_away_batch196_adapter.c
    src/fight/vf3_away_batch196_adapter_0.c
    src/fight/vf3_away_batch196_adapter_1.c
    src/fight/vf3_away_batch196_adapter_2.c
    src/fight/vf3_away_batch197_adapter.c
    src/fight/vf3_away_batch197_adapter_0.c
    src/fight/vf3_away_batch198_adapter.c
    src/fight/vf3_away_batch198_adapter_0.c
    src/fight/vf3_away_batch198_adapter_1.c
    src/fight/vf3_away_batch199_adapter.c
    src/fight/vf3_away_batch199_adapter_0.c
    src/fight/vf3_away_batch199_adapter_1.c
    src/fight/vf3_away_batch199_adapter_10.c
    src/fight/vf3_away_batch199_adapter_11.c
    src/fight/vf3_away_batch199_adapter_12.c
    src/fight/vf3_away_batch199_adapter_13.c
    src/fight/vf3_away_batch199_adapter_14.c
    src/fight/vf3_away_batch199_adapter_15.c
    src/fight/vf3_away_batch199_adapter_16.c
    src/fight/vf3_away_batch199_adapter_2.c
    src/fight/vf3_away_batch199_adapter_3.c
    src/fight/vf3_away_batch199_adapter_4.c
    src/fight/vf3_away_batch199_adapter_5.c
    src/fight/vf3_away_batch199_adapter_6.c
    src/fight/vf3_away_batch199_adapter_7.c
    src/fight/vf3_away_batch199_adapter_8.c
    src/fight/vf3_away_batch199_adapter_9.c
    src/fight/vf3_away_batch19_adapter.c
    src/fight/vf3_away_batch19_adapter_0.c
    src/fight/vf3_away_batch19_adapter_1.c
    src/fight/vf3_away_batch19_adapter_10.c
    src/fight/vf3_away_batch19_adapter_11.c
    src/fight/vf3_away_batch19_adapter_12.c
    src/fight/vf3_away_batch19_adapter_13.c
    src/fight/vf3_away_batch19_adapter_14.c
    src/fight/vf3_away_batch19_adapter_15.c
    src/fight/vf3_away_batch19_adapter_16.c
    src/fight/vf3_away_batch19_adapter_17.c
    src/fight/vf3_away_batch19_adapter_18.c
    src/fight/vf3_away_batch19_adapter_19.c
    src/fight/vf3_away_batch19_adapter_2.c
    src/fight/vf3_away_batch19_adapter_20.c
    src/fight/vf3_away_batch19_adapter_21.c
    src/fight/vf3_away_batch19_adapter_22.c
    src/fight/vf3_away_batch19_adapter_23.c
    src/fight/vf3_away_batch19_adapter_24.c
    src/fight/vf3_away_batch19_adapter_25.c
    src/fight/vf3_away_batch19_adapter_26.c
    src/fight/vf3_away_batch19_adapter_27.c
    src/fight/vf3_away_batch19_adapter_28.c
    src/fight/vf3_away_batch19_adapter_29.c
    src/fight/vf3_away_batch19_adapter_3.c
    src/fight/vf3_away_batch19_adapter_30.c
    src/fight/vf3_away_batch19_adapter_31.c
    src/fight/vf3_away_batch19_adapter_32.c
    src/fight/vf3_away_batch19_adapter_33.c
    src/fight/vf3_away_batch19_adapter_34.c
    src/fight/vf3_away_batch19_adapter_35.c
    src/fight/vf3_away_batch19_adapter_36.c
    src/fight/vf3_away_batch19_adapter_37.c
    src/fight/vf3_away_batch19_adapter_38.c
    src/fight/vf3_away_batch19_adapter_39.c
    src/fight/vf3_away_batch19_adapter_4.c
    src/fight/vf3_away_batch19_adapter_40.c
    src/fight/vf3_away_batch19_adapter_41.c
    src/fight/vf3_away_batch19_adapter_42.c
    src/fight/vf3_away_batch19_adapter_43.c
    src/fight/vf3_away_batch19_adapter_44.c
    src/fight/vf3_away_batch19_adapter_5.c
    src/fight/vf3_away_batch19_adapter_6.c
    src/fight/vf3_away_batch19_adapter_7.c
    src/fight/vf3_away_batch19_adapter_8.c
    src/fight/vf3_away_batch19_adapter_9.c
    src/fight/vf3_away_batch1_adapter.c
    src/fight/vf3_away_batch1_adapter_0.c
    src/fight/vf3_away_batch1_adapter_1.c
    src/fight/vf3_away_batch1_adapter_10.c
    src/fight/vf3_away_batch1_adapter_2.c
    src/fight/vf3_away_batch1_adapter_3.c
    src/fight/vf3_away_batch1_adapter_4.c
    src/fight/vf3_away_batch1_adapter_5.c
    src/fight/vf3_away_batch1_adapter_6.c
    src/fight/vf3_away_batch1_adapter_7.c
    src/fight/vf3_away_batch1_adapter_8.c
    src/fight/vf3_away_batch1_adapter_9.c
    src/fight/vf3_away_batch200_adapter.c
    src/fight/vf3_away_batch200_adapter_0.c
    src/fight/vf3_away_batch200_adapter_1.c
    src/fight/vf3_away_batch200_adapter_10.c
    src/fight/vf3_away_batch200_adapter_11.c
    src/fight/vf3_away_batch200_adapter_12.c
    src/fight/vf3_away_batch200_adapter_13.c
    src/fight/vf3_away_batch200_adapter_14.c
    src/fight/vf3_away_batch200_adapter_15.c
    src/fight/vf3_away_batch200_adapter_16.c
    src/fight/vf3_away_batch200_adapter_17.c
    src/fight/vf3_away_batch200_adapter_18.c
    src/fight/vf3_away_batch200_adapter_19.c
    src/fight/vf3_away_batch200_adapter_2.c
    src/fight/vf3_away_batch200_adapter_20.c
    src/fight/vf3_away_batch200_adapter_21.c
    src/fight/vf3_away_batch200_adapter_22.c
    src/fight/vf3_away_batch200_adapter_23.c
    src/fight/vf3_away_batch200_adapter_24.c
    src/fight/vf3_away_batch200_adapter_25.c
    src/fight/vf3_away_batch200_adapter_26.c
    src/fight/vf3_away_batch200_adapter_3.c
    src/fight/vf3_away_batch200_adapter_4.c
    src/fight/vf3_away_batch200_adapter_5.c
    src/fight/vf3_away_batch200_adapter_6.c
    src/fight/vf3_away_batch200_adapter_7.c
    src/fight/vf3_away_batch200_adapter_8.c
    src/fight/vf3_away_batch200_adapter_9.c
    src/fight/vf3_away_batch201_adapter.c
    src/fight/vf3_away_batch201_adapter_0.c
    src/fight/vf3_away_batch201_adapter_1.c
    src/fight/vf3_away_batch201_adapter_2.c
    src/fight/vf3_away_batch201_adapter_3.c
    src/fight/vf3_away_batch201_adapter_4.c
    src/fight/vf3_away_batch201_adapter_5.c
    src/fight/vf3_away_batch201_adapter_6.c
    src/fight/vf3_away_batch201_adapter_7.c
    src/fight/vf3_away_batch201_adapter_8.c
    src/fight/vf3_away_batch201_adapter_9.c
    src/fight/vf3_away_batch202_adapter.c
    src/fight/vf3_away_batch202_adapter_0.c
    src/fight/vf3_away_batch202_adapter_1.c
    src/fight/vf3_away_batch202_adapter_2.c
    src/fight/vf3_away_batch202_adapter_3.c
    src/fight/vf3_away_batch202_adapter_4.c
    src/fight/vf3_away_batch203_adapter.c
    src/fight/vf3_away_batch203_adapter_0.c
    src/fight/vf3_away_batch203_adapter_1.c
    src/fight/vf3_away_batch203_adapter_2.c
    src/fight/vf3_away_batch203_adapter_3.c
    src/fight/vf3_away_batch204_adapter.c
    src/fight/vf3_away_batch204_adapter_0.c
    src/fight/vf3_away_batch204_adapter_1.c
    src/fight/vf3_away_batch204_adapter_2.c
    src/fight/vf3_away_batch204_adapter_3.c
    src/fight/vf3_away_batch205_adapter.c
    src/fight/vf3_away_batch205_adapter_0.c
    src/fight/vf3_away_batch205_adapter_1.c
    src/fight/vf3_away_batch205_adapter_2.c
    src/fight/vf3_away_batch205_adapter_3.c
    src/fight/vf3_away_batch206_adapter.c
    src/fight/vf3_away_batch206_adapter_0.c
    src/fight/vf3_away_batch206_adapter_1.c
    src/fight/vf3_away_batch206_adapter_2.c
    src/fight/vf3_away_batch206_adapter_3.c
    src/fight/vf3_away_batch206_adapter_4.c
    src/fight/vf3_away_batch207_adapter.c
    src/fight/vf3_away_batch207_adapter_0.c
    src/fight/vf3_away_batch207_adapter_1.c
    src/fight/vf3_away_batch207_adapter_2.c
    src/fight/vf3_away_batch207_adapter_3.c
    src/fight/vf3_away_batch207_adapter_4.c
    src/fight/vf3_away_batch207_adapter_5.c
    src/fight/vf3_away_batch207_adapter_6.c
    src/fight/vf3_away_batch208_adapter.c
    src/fight/vf3_away_batch208_adapter_0.c
    src/fight/vf3_away_batch208_adapter_1.c
    src/fight/vf3_away_batch208_adapter_2.c
    src/fight/vf3_away_batch208_adapter_3.c
    src/fight/vf3_away_batch208_adapter_4.c
    src/fight/vf3_away_batch208_adapter_5.c
    src/fight/vf3_away_batch208_adapter_6.c
    src/fight/vf3_away_batch208_adapter_7.c
    src/fight/vf3_away_batch208_adapter_8.c
    src/fight/vf3_away_batch208_adapter_9.c
    src/fight/vf3_away_batch209_adapter.c
    src/fight/vf3_away_batch209_adapter_0.c
    src/fight/vf3_away_batch209_adapter_1.c
    src/fight/vf3_away_batch209_adapter_2.c
    src/fight/vf3_away_batch209_adapter_3.c
    src/fight/vf3_away_batch209_adapter_4.c
    src/fight/vf3_away_batch209_adapter_5.c
    src/fight/vf3_away_batch209_adapter_6.c
    src/fight/vf3_away_batch209_adapter_7.c
    src/fight/vf3_away_batch209_adapter_8.c
    src/fight/vf3_away_batch20_adapter.c
    src/fight/vf3_away_batch20_adapter_0.c
    src/fight/vf3_away_batch20_adapter_1.c
    src/fight/vf3_away_batch20_adapter_10.c
    src/fight/vf3_away_batch20_adapter_11.c
    src/fight/vf3_away_batch20_adapter_12.c
    src/fight/vf3_away_batch20_adapter_13.c
    src/fight/vf3_away_batch20_adapter_14.c
    src/fight/vf3_away_batch20_adapter_15.c
    src/fight/vf3_away_batch20_adapter_16.c
    src/fight/vf3_away_batch20_adapter_17.c
    src/fight/vf3_away_batch20_adapter_18.c
    src/fight/vf3_away_batch20_adapter_19.c
    src/fight/vf3_away_batch20_adapter_2.c
    src/fight/vf3_away_batch20_adapter_20.c
    src/fight/vf3_away_batch20_adapter_21.c
    src/fight/vf3_away_batch20_adapter_22.c
    src/fight/vf3_away_batch20_adapter_23.c
    src/fight/vf3_away_batch20_adapter_24.c
    src/fight/vf3_away_batch20_adapter_25.c
    src/fight/vf3_away_batch20_adapter_26.c
    src/fight/vf3_away_batch20_adapter_27.c
    src/fight/vf3_away_batch20_adapter_28.c
    src/fight/vf3_away_batch20_adapter_29.c
    src/fight/vf3_away_batch20_adapter_3.c
    src/fight/vf3_away_batch20_adapter_30.c
    src/fight/vf3_away_batch20_adapter_31.c
    src/fight/vf3_away_batch20_adapter_32.c
    src/fight/vf3_away_batch20_adapter_33.c
    src/fight/vf3_away_batch20_adapter_34.c
    src/fight/vf3_away_batch20_adapter_35.c
    src/fight/vf3_away_batch20_adapter_36.c
    src/fight/vf3_away_batch20_adapter_37.c
    src/fight/vf3_away_batch20_adapter_38.c
    src/fight/vf3_away_batch20_adapter_39.c
    src/fight/vf3_away_batch20_adapter_4.c
    src/fight/vf3_away_batch20_adapter_40.c
    src/fight/vf3_away_batch20_adapter_41.c
    src/fight/vf3_away_batch20_adapter_42.c
    src/fight/vf3_away_batch20_adapter_43.c
    src/fight/vf3_away_batch20_adapter_44.c
    src/fight/vf3_away_batch20_adapter_45.c
    src/fight/vf3_away_batch20_adapter_46.c
    src/fight/vf3_away_batch20_adapter_47.c
    src/fight/vf3_away_batch20_adapter_48.c
    src/fight/vf3_away_batch20_adapter_49.c
    src/fight/vf3_away_batch20_adapter_5.c
    src/fight/vf3_away_batch20_adapter_50.c
    src/fight/vf3_away_batch20_adapter_51.c
    src/fight/vf3_away_batch20_adapter_52.c
    src/fight/vf3_away_batch20_adapter_53.c
    src/fight/vf3_away_batch20_adapter_54.c
    src/fight/vf3_away_batch20_adapter_55.c
    src/fight/vf3_away_batch20_adapter_56.c
    src/fight/vf3_away_batch20_adapter_57.c
    src/fight/vf3_away_batch20_adapter_58.c
    src/fight/vf3_away_batch20_adapter_59.c
    src/fight/vf3_away_batch20_adapter_6.c
    src/fight/vf3_away_batch20_adapter_7.c
    src/fight/vf3_away_batch20_adapter_8.c
    src/fight/vf3_away_batch20_adapter_9.c
    src/fight/vf3_away_batch210_adapter.c
    src/fight/vf3_away_batch210_adapter_0.c
    src/fight/vf3_away_batch210_adapter_1.c
    src/fight/vf3_away_batch210_adapter_2.c
    src/fight/vf3_away_batch210_adapter_3.c
    src/fight/vf3_away_batch210_adapter_4.c
    src/fight/vf3_away_batch210_adapter_5.c
    src/fight/vf3_away_batch210_adapter_6.c
    src/fight/vf3_away_batch210_adapter_7.c
    src/fight/vf3_away_batch211_adapter.c
    src/fight/vf3_away_batch211_adapter_0.c
    src/fight/vf3_away_batch211_adapter_1.c
    src/fight/vf3_away_batch211_adapter_2.c
    src/fight/vf3_away_batch211_adapter_3.c
    src/fight/vf3_away_batch212_adapter.c
    src/fight/vf3_away_batch212_adapter_0.c
    src/fight/vf3_away_batch212_adapter_1.c
    src/fight/vf3_away_batch213_adapter.c
    src/fight/vf3_away_batch213_adapter_0.c
    src/fight/vf3_away_batch213_adapter_1.c
    src/fight/vf3_away_batch214_adapter.c
    src/fight/vf3_away_batch214_adapter_0.c
    src/fight/vf3_away_batch214_adapter_1.c
    src/fight/vf3_away_batch215_adapter.c
    src/fight/vf3_away_batch215_adapter_0.c
    src/fight/vf3_away_batch215_adapter_1.c
    src/fight/vf3_away_batch216_adapter.c
    src/fight/vf3_away_batch216_adapter_0.c
    src/fight/vf3_away_batch217_adapter.c
    src/fight/vf3_away_batch217_adapter_0.c
    src/fight/vf3_away_batch217_adapter_1.c
    src/fight/vf3_away_batch217_adapter_2.c
    src/fight/vf3_away_batch217_adapter_3.c
    src/fight/vf3_away_batch218_adapter.c
    src/fight/vf3_away_batch218_adapter_0.c
    src/fight/vf3_away_batch219_adapter.c
    src/fight/vf3_away_batch219_adapter_0.c
    src/fight/vf3_away_batch219_adapter_1.c
    src/fight/vf3_away_batch21_adapter.c
    src/fight/vf3_away_batch21_adapter_0.c
    src/fight/vf3_away_batch21_adapter_1.c
    src/fight/vf3_away_batch21_adapter_10.c
    src/fight/vf3_away_batch21_adapter_11.c
    src/fight/vf3_away_batch21_adapter_12.c
    src/fight/vf3_away_batch21_adapter_13.c
    src/fight/vf3_away_batch21_adapter_14.c
    src/fight/vf3_away_batch21_adapter_15.c
    src/fight/vf3_away_batch21_adapter_16.c
    src/fight/vf3_away_batch21_adapter_17.c
    src/fight/vf3_away_batch21_adapter_18.c
    src/fight/vf3_away_batch21_adapter_19.c
    src/fight/vf3_away_batch21_adapter_2.c
    src/fight/vf3_away_batch21_adapter_20.c
    src/fight/vf3_away_batch21_adapter_21.c
    src/fight/vf3_away_batch21_adapter_22.c
    src/fight/vf3_away_batch21_adapter_23.c
    src/fight/vf3_away_batch21_adapter_24.c
    src/fight/vf3_away_batch21_adapter_25.c
    src/fight/vf3_away_batch21_adapter_26.c
    src/fight/vf3_away_batch21_adapter_27.c
    src/fight/vf3_away_batch21_adapter_28.c
    src/fight/vf3_away_batch21_adapter_29.c
    src/fight/vf3_away_batch21_adapter_3.c
    src/fight/vf3_away_batch21_adapter_4.c
    src/fight/vf3_away_batch21_adapter_5.c
    src/fight/vf3_away_batch21_adapter_6.c
    src/fight/vf3_away_batch21_adapter_7.c
    src/fight/vf3_away_batch21_adapter_8.c
    src/fight/vf3_away_batch21_adapter_9.c
    src/fight/vf3_away_batch220_adapter.c
    src/fight/vf3_away_batch220_adapter_0.c
    src/fight/vf3_away_batch220_adapter_1.c
    src/fight/vf3_away_batch221_adapter.c
    src/fight/vf3_away_batch221_adapter_0.c
    src/fight/vf3_away_batch221_adapter_1.c
    src/fight/vf3_away_batch221_adapter_2.c
    src/fight/vf3_away_batch221_adapter_3.c
    src/fight/vf3_away_batch221_adapter_4.c
    src/fight/vf3_away_batch221_adapter_5.c
    src/fight/vf3_away_batch221_adapter_6.c
    src/fight/vf3_away_batch221_adapter_7.c
    src/fight/vf3_away_batch222_adapter.c
    src/fight/vf3_away_batch222_adapter_0.c
    src/fight/vf3_away_batch223_adapter.c
    src/fight/vf3_away_batch223_adapter_0.c
    src/fight/vf3_away_batch223_adapter_1.c
    src/fight/vf3_away_batch224_adapter.c
    src/fight/vf3_away_batch224_adapter_0.c
    src/fight/vf3_away_batch224_adapter_1.c
    src/fight/vf3_away_batch225_adapter.c
    src/fight/vf3_away_batch225_adapter_0.c
    src/fight/vf3_away_batch225_adapter_1.c
    src/fight/vf3_away_batch226_adapter.c
    src/fight/vf3_away_batch226_adapter_0.c
    src/fight/vf3_away_batch226_adapter_1.c
    src/fight/vf3_away_batch227_adapter.c
    src/fight/vf3_away_batch227_adapter_0.c
    src/fight/vf3_away_batch227_adapter_1.c
    src/fight/vf3_away_batch228_adapter.c
    src/fight/vf3_away_batch228_adapter_0.c
    src/fight/vf3_away_batch228_adapter_1.c
    src/fight/vf3_away_batch229_adapter.c
    src/fight/vf3_away_batch229_adapter_0.c
    src/fight/vf3_away_batch229_adapter_1.c
    src/fight/vf3_away_batch22_adapter.c
    src/fight/vf3_away_batch22_adapter_0.c
    src/fight/vf3_away_batch22_adapter_1.c
    src/fight/vf3_away_batch22_adapter_10.c
    src/fight/vf3_away_batch22_adapter_11.c
    src/fight/vf3_away_batch22_adapter_12.c
    src/fight/vf3_away_batch22_adapter_2.c
    src/fight/vf3_away_batch22_adapter_3.c
    src/fight/vf3_away_batch22_adapter_4.c
    src/fight/vf3_away_batch22_adapter_5.c
    src/fight/vf3_away_batch22_adapter_6.c
    src/fight/vf3_away_batch22_adapter_7.c
    src/fight/vf3_away_batch22_adapter_8.c
    src/fight/vf3_away_batch22_adapter_9.c
    src/fight/vf3_away_batch230_adapter.c
    src/fight/vf3_away_batch230_adapter_0.c
    src/fight/vf3_away_batch230_adapter_1.c
    src/fight/vf3_away_batch231_adapter.c
    src/fight/vf3_away_batch231_adapter_0.c
    src/fight/vf3_away_batch231_adapter_1.c
    src/fight/vf3_away_batch232_adapter.c
    src/fight/vf3_away_batch232_adapter_0.c
    src/fight/vf3_away_batch232_adapter_1.c
    src/fight/vf3_away_batch233_adapter.c
    src/fight/vf3_away_batch233_adapter_0.c
    src/fight/vf3_away_batch233_adapter_1.c
    src/fight/vf3_away_batch234_adapter.c
    src/fight/vf3_away_batch234_adapter_0.c
    src/fight/vf3_away_batch234_adapter_1.c
    src/fight/vf3_away_batch235_adapter.c
    src/fight/vf3_away_batch235_adapter_0.c
    src/fight/vf3_away_batch235_adapter_1.c
    src/fight/vf3_away_batch236_adapter.c
    src/fight/vf3_away_batch236_adapter_0.c
    src/fight/vf3_away_batch236_adapter_1.c
    src/fight/vf3_away_batch237_adapter.c
    src/fight/vf3_away_batch237_adapter_0.c
    src/fight/vf3_away_batch237_adapter_1.c
    src/fight/vf3_away_batch237_adapter_2.c
    src/fight/vf3_away_batch237_adapter_3.c
    src/fight/vf3_away_batch237_adapter_4.c
    src/fight/vf3_away_batch237_adapter_5.c
    src/fight/vf3_away_batch237_adapter_6.c
    src/fight/vf3_away_batch237_adapter_7.c
    src/fight/vf3_away_batch237_adapter_8.c
    src/fight/vf3_away_batch238_adapter.c
    src/fight/vf3_away_batch238_adapter_0.c
    src/fight/vf3_away_batch238_adapter_1.c
    src/fight/vf3_away_batch238_adapter_2.c
    src/fight/vf3_away_batch238_adapter_3.c
    src/fight/vf3_away_batch238_adapter_4.c
    src/fight/vf3_away_batch238_adapter_5.c
    src/fight/vf3_away_batch239_adapter.c
    src/fight/vf3_away_batch239_adapter_0.c
    src/fight/vf3_away_batch239_adapter_1.c
    src/fight/vf3_away_batch23_adapter.c
    src/fight/vf3_away_batch23_adapter_0.c
    src/fight/vf3_away_batch23_adapter_1.c
    src/fight/vf3_away_batch23_adapter_10.c
    src/fight/vf3_away_batch23_adapter_11.c
    src/fight/vf3_away_batch23_adapter_12.c
    src/fight/vf3_away_batch23_adapter_13.c
    src/fight/vf3_away_batch23_adapter_14.c
    src/fight/vf3_away_batch23_adapter_15.c
    src/fight/vf3_away_batch23_adapter_16.c
    src/fight/vf3_away_batch23_adapter_17.c
    src/fight/vf3_away_batch23_adapter_18.c
    src/fight/vf3_away_batch23_adapter_19.c
    src/fight/vf3_away_batch23_adapter_2.c
    src/fight/vf3_away_batch23_adapter_20.c
    src/fight/vf3_away_batch23_adapter_21.c
    src/fight/vf3_away_batch23_adapter_22.c
    src/fight/vf3_away_batch23_adapter_23.c
    src/fight/vf3_away_batch23_adapter_3.c
    src/fight/vf3_away_batch23_adapter_4.c
    src/fight/vf3_away_batch23_adapter_5.c
    src/fight/vf3_away_batch23_adapter_6.c
    src/fight/vf3_away_batch23_adapter_7.c
    src/fight/vf3_away_batch23_adapter_8.c
    src/fight/vf3_away_batch23_adapter_9.c
    src/fight/vf3_away_batch240_adapter.c
    src/fight/vf3_away_batch240_adapter_0.c
    src/fight/vf3_away_batch241_adapter.c
    src/fight/vf3_away_batch241_adapter_0.c
    src/fight/vf3_away_batch241_adapter_1.c
    src/fight/vf3_away_batch241_adapter_2.c
    src/fight/vf3_away_batch242_adapter.c
    src/fight/vf3_away_batch242_adapter_0.c
    src/fight/vf3_away_batch242_adapter_1.c
    src/fight/vf3_away_batch242_adapter_2.c
    src/fight/vf3_away_batch243_adapter.c
    src/fight/vf3_away_batch243_adapter_0.c
    src/fight/vf3_away_batch243_adapter_1.c
    src/fight/vf3_away_batch244_adapter.c
    src/fight/vf3_away_batch244_adapter_0.c
    src/fight/vf3_away_batch244_adapter_1.c
    src/fight/vf3_away_batch244_adapter_2.c
    src/fight/vf3_away_batch244_adapter_3.c
    src/fight/vf3_away_batch244_adapter_4.c
    src/fight/vf3_away_batch244_adapter_5.c
    src/fight/vf3_away_batch244_adapter_6.c
    src/fight/vf3_away_batch244_adapter_7.c
    src/fight/vf3_away_batch245_adapter.c
    src/fight/vf3_away_batch245_adapter_0.c
    src/fight/vf3_away_batch245_adapter_1.c
    src/fight/vf3_away_batch245_adapter_2.c
    src/fight/vf3_away_batch245_adapter_3.c
    src/fight/vf3_away_batch246_adapter.c
    src/fight/vf3_away_batch246_adapter_0.c
    src/fight/vf3_away_batch246_adapter_1.c
    src/fight/vf3_away_batch246_adapter_2.c
    src/fight/vf3_away_batch246_adapter_3.c
    src/fight/vf3_away_batch246_adapter_4.c
    src/fight/vf3_away_batch247_adapter.c
    src/fight/vf3_away_batch247_adapter_0.c
    src/fight/vf3_away_batch247_adapter_1.c
    src/fight/vf3_away_batch247_adapter_2.c
    src/fight/vf3_away_batch247_adapter_3.c
    src/fight/vf3_away_batch247_adapter_4.c
    src/fight/vf3_away_batch248_adapter.c
    src/fight/vf3_away_batch248_adapter_0.c
    src/fight/vf3_away_batch248_adapter_1.c
    src/fight/vf3_away_batch248_adapter_2.c
    src/fight/vf3_away_batch248_adapter_3.c
    src/fight/vf3_away_batch248_adapter_4.c
    src/fight/vf3_away_batch249_adapter.c
    src/fight/vf3_away_batch249_adapter_0.c
    src/fight/vf3_away_batch249_adapter_1.c
    src/fight/vf3_away_batch249_adapter_2.c
    src/fight/vf3_away_batch249_adapter_3.c
    src/fight/vf3_away_batch249_adapter_4.c
    src/fight/vf3_away_batch249_adapter_5.c
    src/fight/vf3_away_batch249_adapter_6.c
    src/fight/vf3_away_batch249_adapter_7.c
    src/fight/vf3_away_batch249_adapter_8.c
    src/fight/vf3_away_batch249_adapter_9.c
    src/fight/vf3_away_batch24_adapter.c
    src/fight/vf3_away_batch24_adapter_0.c
    src/fight/vf3_away_batch24_adapter_1.c
    src/fight/vf3_away_batch24_adapter_10.c
    src/fight/vf3_away_batch24_adapter_11.c
    src/fight/vf3_away_batch24_adapter_12.c
    src/fight/vf3_away_batch24_adapter_13.c
    src/fight/vf3_away_batch24_adapter_14.c
    src/fight/vf3_away_batch24_adapter_15.c
    src/fight/vf3_away_batch24_adapter_16.c
    src/fight/vf3_away_batch24_adapter_17.c
    src/fight/vf3_away_batch24_adapter_18.c
    src/fight/vf3_away_batch24_adapter_19.c
    src/fight/vf3_away_batch24_adapter_2.c
    src/fight/vf3_away_batch24_adapter_20.c
    src/fight/vf3_away_batch24_adapter_21.c
    src/fight/vf3_away_batch24_adapter_22.c
    src/fight/vf3_away_batch24_adapter_3.c
    src/fight/vf3_away_batch24_adapter_4.c
    src/fight/vf3_away_batch24_adapter_5.c
    src/fight/vf3_away_batch24_adapter_6.c
    src/fight/vf3_away_batch24_adapter_7.c
    src/fight/vf3_away_batch24_adapter_8.c
    src/fight/vf3_away_batch24_adapter_9.c
    src/fight/vf3_away_batch250_adapter.c
    src/fight/vf3_away_batch250_adapter_0.c
    src/fight/vf3_away_batch250_adapter_1.c
    src/fight/vf3_away_batch250_adapter_10.c
    src/fight/vf3_away_batch250_adapter_11.c
    src/fight/vf3_away_batch250_adapter_12.c
    src/fight/vf3_away_batch250_adapter_13.c
    src/fight/vf3_away_batch250_adapter_14.c
    src/fight/vf3_away_batch250_adapter_15.c
    src/fight/vf3_away_batch250_adapter_16.c
    src/fight/vf3_away_batch250_adapter_17.c
    src/fight/vf3_away_batch250_adapter_18.c
    src/fight/vf3_away_batch250_adapter_19.c
    src/fight/vf3_away_batch250_adapter_2.c
    src/fight/vf3_away_batch250_adapter_20.c
    src/fight/vf3_away_batch250_adapter_21.c
    src/fight/vf3_away_batch250_adapter_22.c
    src/fight/vf3_away_batch250_adapter_23.c
    src/fight/vf3_away_batch250_adapter_24.c
    src/fight/vf3_away_batch250_adapter_25.c
    src/fight/vf3_away_batch250_adapter_26.c
    src/fight/vf3_away_batch250_adapter_27.c
    src/fight/vf3_away_batch250_adapter_28.c
    src/fight/vf3_away_batch250_adapter_3.c
    src/fight/vf3_away_batch250_adapter_4.c
    src/fight/vf3_away_batch250_adapter_5.c
    src/fight/vf3_away_batch250_adapter_6.c
    src/fight/vf3_away_batch250_adapter_7.c
    src/fight/vf3_away_batch250_adapter_8.c
    src/fight/vf3_away_batch250_adapter_9.c
    src/fight/vf3_away_batch251_adapter.c
    src/fight/vf3_away_batch251_adapter_0.c
    src/fight/vf3_away_batch251_adapter_1.c
    src/fight/vf3_away_batch251_adapter_2.c
    src/fight/vf3_away_batch251_adapter_3.c
    src/fight/vf3_away_batch251_adapter_4.c
    src/fight/vf3_away_batch251_adapter_5.c
    src/fight/vf3_away_batch252_adapter.c
    src/fight/vf3_away_batch252_adapter_0.c
    src/fight/vf3_away_batch252_adapter_1.c
    src/fight/vf3_away_batch252_adapter_2.c
    src/fight/vf3_away_batch252_adapter_3.c
    src/fight/vf3_away_batch253_adapter.c
    src/fight/vf3_away_batch253_adapter_0.c
    src/fight/vf3_away_batch254_adapter.c
    src/fight/vf3_away_batch254_adapter_0.c
    src/fight/vf3_away_batch255_adapter.c
    src/fight/vf3_away_batch255_adapter_0.c
    src/fight/vf3_away_batch255_adapter_1.c
    src/fight/vf3_away_batch255_adapter_2.c
    src/fight/vf3_away_batch256_adapter.c
    src/fight/vf3_away_batch256_adapter_0.c
    src/fight/vf3_away_batch256_adapter_1.c
    src/fight/vf3_away_batch257_adapter.c
    src/fight/vf3_away_batch257_adapter_0.c
    src/fight/vf3_away_batch257_adapter_1.c
    src/fight/vf3_away_batch258_adapter.c
    src/fight/vf3_away_batch258_adapter_0.c
    src/fight/vf3_away_batch258_adapter_1.c
    src/fight/vf3_away_batch259_adapter.c
    src/fight/vf3_away_batch259_adapter_0.c
    src/fight/vf3_away_batch25_adapter.c
    src/fight/vf3_away_batch25_adapter_0.c
    src/fight/vf3_away_batch25_adapter_1.c
    src/fight/vf3_away_batch25_adapter_10.c
    src/fight/vf3_away_batch25_adapter_11.c
    src/fight/vf3_away_batch25_adapter_12.c
    src/fight/vf3_away_batch25_adapter_13.c
    src/fight/vf3_away_batch25_adapter_14.c
    src/fight/vf3_away_batch25_adapter_15.c
    src/fight/vf3_away_batch25_adapter_16.c
    src/fight/vf3_away_batch25_adapter_17.c
    src/fight/vf3_away_batch25_adapter_18.c
    src/fight/vf3_away_batch25_adapter_19.c
    src/fight/vf3_away_batch25_adapter_2.c
    src/fight/vf3_away_batch25_adapter_20.c
    src/fight/vf3_away_batch25_adapter_21.c
    src/fight/vf3_away_batch25_adapter_22.c
    src/fight/vf3_away_batch25_adapter_23.c
    src/fight/vf3_away_batch25_adapter_24.c
    src/fight/vf3_away_batch25_adapter_25.c
    src/fight/vf3_away_batch25_adapter_26.c
    src/fight/vf3_away_batch25_adapter_27.c
    src/fight/vf3_away_batch25_adapter_28.c
    src/fight/vf3_away_batch25_adapter_29.c
    src/fight/vf3_away_batch25_adapter_3.c
    src/fight/vf3_away_batch25_adapter_30.c
    src/fight/vf3_away_batch25_adapter_31.c
    src/fight/vf3_away_batch25_adapter_32.c
    src/fight/vf3_away_batch25_adapter_33.c
    src/fight/vf3_away_batch25_adapter_34.c
    src/fight/vf3_away_batch25_adapter_35.c
    src/fight/vf3_away_batch25_adapter_36.c
    src/fight/vf3_away_batch25_adapter_37.c
    src/fight/vf3_away_batch25_adapter_38.c
    src/fight/vf3_away_batch25_adapter_39.c
    src/fight/vf3_away_batch25_adapter_4.c
    src/fight/vf3_away_batch25_adapter_40.c
    src/fight/vf3_away_batch25_adapter_41.c
    src/fight/vf3_away_batch25_adapter_42.c
    src/fight/vf3_away_batch25_adapter_43.c
    src/fight/vf3_away_batch25_adapter_44.c
    src/fight/vf3_away_batch25_adapter_5.c
    src/fight/vf3_away_batch25_adapter_6.c
    src/fight/vf3_away_batch25_adapter_7.c
    src/fight/vf3_away_batch25_adapter_8.c
    src/fight/vf3_away_batch25_adapter_9.c
    src/fight/vf3_away_batch260_adapter.c
    src/fight/vf3_away_batch260_adapter_0.c
    src/fight/vf3_away_batch261_adapter.c
    src/fight/vf3_away_batch261_adapter_0.c
    src/fight/vf3_away_batch262_adapter.c
    src/fight/vf3_away_batch262_adapter_0.c
    src/fight/vf3_away_batch262_adapter_1.c
    src/fight/vf3_away_batch262_adapter_2.c
    src/fight/vf3_away_batch262_adapter_3.c
    src/fight/vf3_away_batch26_adapter.c
    src/fight/vf3_away_batch26_adapter_0.c
    src/fight/vf3_away_batch26_adapter_1.c
    src/fight/vf3_away_batch26_adapter_10.c
    src/fight/vf3_away_batch26_adapter_11.c
    src/fight/vf3_away_batch26_adapter_12.c
    src/fight/vf3_away_batch26_adapter_13.c
    src/fight/vf3_away_batch26_adapter_14.c
    src/fight/vf3_away_batch26_adapter_15.c
    src/fight/vf3_away_batch26_adapter_16.c
    src/fight/vf3_away_batch26_adapter_17.c
    src/fight/vf3_away_batch26_adapter_2.c
    src/fight/vf3_away_batch26_adapter_3.c
    src/fight/vf3_away_batch26_adapter_4.c
    src/fight/vf3_away_batch26_adapter_5.c
    src/fight/vf3_away_batch26_adapter_6.c
    src/fight/vf3_away_batch26_adapter_7.c
    src/fight/vf3_away_batch26_adapter_8.c
    src/fight/vf3_away_batch26_adapter_9.c
    src/fight/vf3_away_batch27_adapter.c
    src/fight/vf3_away_batch27_adapter_0.c
    src/fight/vf3_away_batch27_adapter_1.c
    src/fight/vf3_away_batch27_adapter_2.c
    src/fight/vf3_away_batch27_adapter_3.c
    src/fight/vf3_away_batch27_adapter_4.c
    src/fight/vf3_away_batch27_adapter_5.c
    src/fight/vf3_away_batch27_adapter_6.c
    src/fight/vf3_away_batch27_adapter_7.c
    src/fight/vf3_away_batch28_adapter.c
    src/fight/vf3_away_batch28_adapter_0.c
    src/fight/vf3_away_batch28_adapter_1.c
    src/fight/vf3_away_batch28_adapter_10.c
    src/fight/vf3_away_batch28_adapter_2.c
    src/fight/vf3_away_batch28_adapter_3.c
    src/fight/vf3_away_batch28_adapter_4.c
    src/fight/vf3_away_batch28_adapter_5.c
    src/fight/vf3_away_batch28_adapter_6.c
    src/fight/vf3_away_batch28_adapter_7.c
    src/fight/vf3_away_batch28_adapter_8.c
    src/fight/vf3_away_batch28_adapter_9.c
    src/fight/vf3_away_batch29_adapter.c
    src/fight/vf3_away_batch29_adapter_0.c
    src/fight/vf3_away_batch29_adapter_1.c
    src/fight/vf3_away_batch29_adapter_10.c
    src/fight/vf3_away_batch29_adapter_2.c
    src/fight/vf3_away_batch29_adapter_3.c
    src/fight/vf3_away_batch29_adapter_4.c
    src/fight/vf3_away_batch29_adapter_5.c
    src/fight/vf3_away_batch29_adapter_6.c
    src/fight/vf3_away_batch29_adapter_7.c
    src/fight/vf3_away_batch29_adapter_8.c
    src/fight/vf3_away_batch29_adapter_9.c
    src/fight/vf3_away_batch2_adapter.c
    src/fight/vf3_away_batch2_adapter_0.c
    src/fight/vf3_away_batch2_adapter_1.c
    src/fight/vf3_away_batch2_adapter_10.c
    src/fight/vf3_away_batch2_adapter_11.c
    src/fight/vf3_away_batch2_adapter_12.c
    src/fight/vf3_away_batch2_adapter_13.c
    src/fight/vf3_away_batch2_adapter_14.c
    src/fight/vf3_away_batch2_adapter_15.c
    src/fight/vf3_away_batch2_adapter_16.c
    src/fight/vf3_away_batch2_adapter_17.c
    src/fight/vf3_away_batch2_adapter_18.c
    src/fight/vf3_away_batch2_adapter_19.c
    src/fight/vf3_away_batch2_adapter_2.c
    src/fight/vf3_away_batch2_adapter_20.c
    src/fight/vf3_away_batch2_adapter_3.c
    src/fight/vf3_away_batch2_adapter_4.c
    src/fight/vf3_away_batch2_adapter_5.c
    src/fight/vf3_away_batch2_adapter_6.c
    src/fight/vf3_away_batch2_adapter_7.c
    src/fight/vf3_away_batch2_adapter_8.c
    src/fight/vf3_away_batch2_adapter_9.c
    src/fight/vf3_away_batch30_adapter.c
    src/fight/vf3_away_batch30_adapter_0.c
    src/fight/vf3_away_batch30_adapter_1.c
    src/fight/vf3_away_batch30_adapter_2.c
    src/fight/vf3_away_batch30_adapter_3.c
    src/fight/vf3_away_batch30_adapter_4.c
    src/fight/vf3_away_batch30_adapter_5.c
    src/fight/vf3_away_batch30_adapter_6.c
    src/fight/vf3_away_batch30_adapter_7.c
    src/fight/vf3_away_batch31_adapter.c
    src/fight/vf3_away_batch31_adapter_0.c
    src/fight/vf3_away_batch31_adapter_1.c
    src/fight/vf3_away_batch31_adapter_2.c
    src/fight/vf3_away_batch31_adapter_3.c
    src/fight/vf3_away_batch31_adapter_4.c
    src/fight/vf3_away_batch31_adapter_5.c
    src/fight/vf3_away_batch31_adapter_6.c
    src/fight/vf3_away_batch31_adapter_7.c
    src/fight/vf3_away_batch31_adapter_8.c
    src/fight/vf3_away_batch32_adapter.c
    src/fight/vf3_away_batch32_adapter_0.c
    src/fight/vf3_away_batch32_adapter_1.c
    src/fight/vf3_away_batch32_adapter_2.c
    src/fight/vf3_away_batch32_adapter_3.c
    src/fight/vf3_away_batch32_adapter_4.c
    src/fight/vf3_away_batch33_adapter.c
    src/fight/vf3_away_batch33_adapter_0.c
    src/fight/vf3_away_batch33_adapter_1.c
    src/fight/vf3_away_batch33_adapter_2.c
    src/fight/vf3_away_batch33_adapter_3.c
    src/fight/vf3_away_batch33_adapter_4.c
    src/fight/vf3_away_batch33_adapter_5.c
    src/fight/vf3_away_batch33_adapter_6.c
    src/fight/vf3_away_batch33_adapter_7.c
    src/fight/vf3_away_batch33_adapter_8.c
    src/fight/vf3_away_batch33_adapter_9.c
    src/fight/vf3_away_batch34_adapter.c
    src/fight/vf3_away_batch34_adapter_0.c
    src/fight/vf3_away_batch34_adapter_1.c
    src/fight/vf3_away_batch34_adapter_2.c
    src/fight/vf3_away_batch34_adapter_3.c
    src/fight/vf3_away_batch34_adapter_4.c
    src/fight/vf3_away_batch34_adapter_5.c
    src/fight/vf3_away_batch34_adapter_6.c
    src/fight/vf3_away_batch35_adapter.c
    src/fight/vf3_away_batch35_adapter_0.c
    src/fight/vf3_away_batch35_adapter_1.c
    src/fight/vf3_away_batch35_adapter_2.c
    src/fight/vf3_away_batch35_adapter_3.c
    src/fight/vf3_away_batch35_adapter_4.c
    src/fight/vf3_away_batch35_adapter_5.c
    src/fight/vf3_away_batch35_adapter_6.c
    src/fight/vf3_away_batch36_adapter.c
    src/fight/vf3_away_batch36_adapter_0.c
    src/fight/vf3_away_batch36_adapter_1.c
    src/fight/vf3_away_batch36_adapter_2.c
    src/fight/vf3_away_batch36_adapter_3.c
    src/fight/vf3_away_batch36_adapter_4.c
    src/fight/vf3_away_batch36_adapter_5.c
    src/fight/vf3_away_batch37_adapter.c
    src/fight/vf3_away_batch37_adapter_0.c
    src/fight/vf3_away_batch37_adapter_1.c
    src/fight/vf3_away_batch37_adapter_10.c
    src/fight/vf3_away_batch37_adapter_2.c
    src/fight/vf3_away_batch37_adapter_3.c
    src/fight/vf3_away_batch37_adapter_4.c
    src/fight/vf3_away_batch37_adapter_5.c
    src/fight/vf3_away_batch37_adapter_6.c
    src/fight/vf3_away_batch37_adapter_7.c
    src/fight/vf3_away_batch37_adapter_8.c
    src/fight/vf3_away_batch37_adapter_9.c
    src/fight/vf3_away_batch38_adapter.c
    src/fight/vf3_away_batch38_adapter_0.c
    src/fight/vf3_away_batch38_adapter_1.c
    src/fight/vf3_away_batch38_adapter_10.c
    src/fight/vf3_away_batch38_adapter_11.c
    src/fight/vf3_away_batch38_adapter_12.c
    src/fight/vf3_away_batch38_adapter_2.c
    src/fight/vf3_away_batch38_adapter_3.c
    src/fight/vf3_away_batch38_adapter_4.c
    src/fight/vf3_away_batch38_adapter_5.c
    src/fight/vf3_away_batch38_adapter_6.c
    src/fight/vf3_away_batch38_adapter_7.c
    src/fight/vf3_away_batch38_adapter_8.c
    src/fight/vf3_away_batch38_adapter_9.c
    src/fight/vf3_away_batch39_adapter.c
    src/fight/vf3_away_batch39_adapter_0.c
    src/fight/vf3_away_batch39_adapter_1.c
    src/fight/vf3_away_batch39_adapter_10.c
    src/fight/vf3_away_batch39_adapter_11.c
    src/fight/vf3_away_batch39_adapter_12.c
    src/fight/vf3_away_batch39_adapter_13.c
    src/fight/vf3_away_batch39_adapter_14.c
    src/fight/vf3_away_batch39_adapter_15.c
    src/fight/vf3_away_batch39_adapter_16.c
    src/fight/vf3_away_batch39_adapter_2.c
    src/fight/vf3_away_batch39_adapter_3.c
    src/fight/vf3_away_batch39_adapter_4.c
    src/fight/vf3_away_batch39_adapter_5.c
    src/fight/vf3_away_batch39_adapter_6.c
    src/fight/vf3_away_batch39_adapter_7.c
    src/fight/vf3_away_batch39_adapter_8.c
    src/fight/vf3_away_batch39_adapter_9.c
    src/fight/vf3_away_batch3_adapter.c
    src/fight/vf3_away_batch3_adapter_0.c
    src/fight/vf3_away_batch3_adapter_1.c
    src/fight/vf3_away_batch3_adapter_10.c
    src/fight/vf3_away_batch3_adapter_11.c
    src/fight/vf3_away_batch3_adapter_12.c
    src/fight/vf3_away_batch3_adapter_13.c
    src/fight/vf3_away_batch3_adapter_14.c
    src/fight/vf3_away_batch3_adapter_15.c
    src/fight/vf3_away_batch3_adapter_16.c
    src/fight/vf3_away_batch3_adapter_17.c
    src/fight/vf3_away_batch3_adapter_18.c
    src/fight/vf3_away_batch3_adapter_19.c
    src/fight/vf3_away_batch3_adapter_2.c
    src/fight/vf3_away_batch3_adapter_20.c
    src/fight/vf3_away_batch3_adapter_21.c
    src/fight/vf3_away_batch3_adapter_22.c
    src/fight/vf3_away_batch3_adapter_23.c
    src/fight/vf3_away_batch3_adapter_24.c
    src/fight/vf3_away_batch3_adapter_25.c
    src/fight/vf3_away_batch3_adapter_26.c
    src/fight/vf3_away_batch3_adapter_27.c
    src/fight/vf3_away_batch3_adapter_28.c
    src/fight/vf3_away_batch3_adapter_29.c
    src/fight/vf3_away_batch3_adapter_3.c
    src/fight/vf3_away_batch3_adapter_30.c
    src/fight/vf3_away_batch3_adapter_31.c
    src/fight/vf3_away_batch3_adapter_4.c
    src/fight/vf3_away_batch3_adapter_5.c
    src/fight/vf3_away_batch3_adapter_6.c
    src/fight/vf3_away_batch3_adapter_7.c
    src/fight/vf3_away_batch3_adapter_8.c
    src/fight/vf3_away_batch3_adapter_9.c
    src/fight/vf3_away_batch40_adapter.c
    src/fight/vf3_away_batch40_adapter_0.c
    src/fight/vf3_away_batch40_adapter_1.c
    src/fight/vf3_away_batch40_adapter_2.c
    src/fight/vf3_away_batch40_adapter_3.c
    src/fight/vf3_away_batch40_adapter_4.c
    src/fight/vf3_away_batch41_adapter.c
    src/fight/vf3_away_batch41_adapter_0.c
    src/fight/vf3_away_batch41_adapter_1.c
    src/fight/vf3_away_batch41_adapter_2.c
    src/fight/vf3_away_batch41_adapter_3.c
    src/fight/vf3_away_batch42_adapter.c
    src/fight/vf3_away_batch42_adapter_0.c
    src/fight/vf3_away_batch42_adapter_1.c
    src/fight/vf3_away_batch42_adapter_10.c
    src/fight/vf3_away_batch42_adapter_11.c
    src/fight/vf3_away_batch42_adapter_12.c
    src/fight/vf3_away_batch42_adapter_13.c
    src/fight/vf3_away_batch42_adapter_14.c
    src/fight/vf3_away_batch42_adapter_15.c
    src/fight/vf3_away_batch42_adapter_16.c
    src/fight/vf3_away_batch42_adapter_17.c
    src/fight/vf3_away_batch42_adapter_18.c
    src/fight/vf3_away_batch42_adapter_19.c
    src/fight/vf3_away_batch42_adapter_2.c
    src/fight/vf3_away_batch42_adapter_20.c
    src/fight/vf3_away_batch42_adapter_21.c
    src/fight/vf3_away_batch42_adapter_22.c
    src/fight/vf3_away_batch42_adapter_23.c
    src/fight/vf3_away_batch42_adapter_24.c
    src/fight/vf3_away_batch42_adapter_25.c
    src/fight/vf3_away_batch42_adapter_3.c
    src/fight/vf3_away_batch42_adapter_4.c
    src/fight/vf3_away_batch42_adapter_5.c
    src/fight/vf3_away_batch42_adapter_6.c
    src/fight/vf3_away_batch42_adapter_7.c
    src/fight/vf3_away_batch42_adapter_8.c
    src/fight/vf3_away_batch42_adapter_9.c
    src/fight/vf3_away_batch43_adapter.c
    src/fight/vf3_away_batch43_adapter_0.c
    src/fight/vf3_away_batch43_adapter_1.c
    src/fight/vf3_away_batch43_adapter_10.c
    src/fight/vf3_away_batch43_adapter_11.c
    src/fight/vf3_away_batch43_adapter_12.c
    src/fight/vf3_away_batch43_adapter_13.c
    src/fight/vf3_away_batch43_adapter_14.c
    src/fight/vf3_away_batch43_adapter_15.c
    src/fight/vf3_away_batch43_adapter_16.c
    src/fight/vf3_away_batch43_adapter_17.c
    src/fight/vf3_away_batch43_adapter_18.c
    src/fight/vf3_away_batch43_adapter_19.c
    src/fight/vf3_away_batch43_adapter_2.c
    src/fight/vf3_away_batch43_adapter_20.c
    src/fight/vf3_away_batch43_adapter_21.c
    src/fight/vf3_away_batch43_adapter_22.c
    src/fight/vf3_away_batch43_adapter_23.c
    src/fight/vf3_away_batch43_adapter_24.c
    src/fight/vf3_away_batch43_adapter_25.c
    src/fight/vf3_away_batch43_adapter_26.c
    src/fight/vf3_away_batch43_adapter_27.c
    src/fight/vf3_away_batch43_adapter_28.c
    src/fight/vf3_away_batch43_adapter_29.c
    src/fight/vf3_away_batch43_adapter_3.c
    src/fight/vf3_away_batch43_adapter_4.c
    src/fight/vf3_away_batch43_adapter_5.c
    src/fight/vf3_away_batch43_adapter_6.c
    src/fight/vf3_away_batch43_adapter_7.c
    src/fight/vf3_away_batch43_adapter_8.c
    src/fight/vf3_away_batch43_adapter_9.c
    src/fight/vf3_away_batch44_adapter.c
    src/fight/vf3_away_batch44_adapter_0.c
    src/fight/vf3_away_batch44_adapter_1.c
    src/fight/vf3_away_batch44_adapter_10.c
    src/fight/vf3_away_batch44_adapter_11.c
    src/fight/vf3_away_batch44_adapter_12.c
    src/fight/vf3_away_batch44_adapter_13.c
    src/fight/vf3_away_batch44_adapter_14.c
    src/fight/vf3_away_batch44_adapter_15.c
    src/fight/vf3_away_batch44_adapter_16.c
    src/fight/vf3_away_batch44_adapter_17.c
    src/fight/vf3_away_batch44_adapter_18.c
    src/fight/vf3_away_batch44_adapter_19.c
    src/fight/vf3_away_batch44_adapter_2.c
    src/fight/vf3_away_batch44_adapter_20.c
    src/fight/vf3_away_batch44_adapter_21.c
    src/fight/vf3_away_batch44_adapter_22.c
    src/fight/vf3_away_batch44_adapter_23.c
    src/fight/vf3_away_batch44_adapter_24.c
    src/fight/vf3_away_batch44_adapter_25.c
    src/fight/vf3_away_batch44_adapter_26.c
    src/fight/vf3_away_batch44_adapter_27.c
    src/fight/vf3_away_batch44_adapter_28.c
    src/fight/vf3_away_batch44_adapter_29.c
    src/fight/vf3_away_batch44_adapter_3.c
    src/fight/vf3_away_batch44_adapter_30.c
    src/fight/vf3_away_batch44_adapter_4.c
    src/fight/vf3_away_batch44_adapter_5.c
    src/fight/vf3_away_batch44_adapter_6.c
    src/fight/vf3_away_batch44_adapter_7.c
    src/fight/vf3_away_batch44_adapter_8.c
    src/fight/vf3_away_batch44_adapter_9.c
    src/fight/vf3_away_batch45_adapter.c
    src/fight/vf3_away_batch45_adapter_0.c
    src/fight/vf3_away_batch45_adapter_1.c
    src/fight/vf3_away_batch45_adapter_10.c
    src/fight/vf3_away_batch45_adapter_11.c
    src/fight/vf3_away_batch45_adapter_12.c
    src/fight/vf3_away_batch45_adapter_13.c
    src/fight/vf3_away_batch45_adapter_2.c
    src/fight/vf3_away_batch45_adapter_3.c
    src/fight/vf3_away_batch45_adapter_4.c
    src/fight/vf3_away_batch45_adapter_5.c
    src/fight/vf3_away_batch45_adapter_6.c
    src/fight/vf3_away_batch45_adapter_7.c
    src/fight/vf3_away_batch45_adapter_8.c
    src/fight/vf3_away_batch45_adapter_9.c
    src/fight/vf3_away_batch46_adapter.c
    src/fight/vf3_away_batch46_adapter_0.c
    src/fight/vf3_away_batch46_adapter_1.c
    src/fight/vf3_away_batch46_adapter_2.c
    src/fight/vf3_away_batch46_adapter_3.c
    src/fight/vf3_away_batch46_adapter_4.c
    src/fight/vf3_away_batch46_adapter_5.c
    src/fight/vf3_away_batch46_adapter_6.c
    src/fight/vf3_away_batch47_adapter.c
    src/fight/vf3_away_batch47_adapter_0.c
    src/fight/vf3_away_batch47_adapter_1.c
    src/fight/vf3_away_batch48_adapter.c
    src/fight/vf3_away_batch48_adapter_0.c
    src/fight/vf3_away_batch48_adapter_1.c
    src/fight/vf3_away_batch48_adapter_2.c
    src/fight/vf3_away_batch48_adapter_3.c
    src/fight/vf3_away_batch48_adapter_4.c
    src/fight/vf3_away_batch48_adapter_5.c
    src/fight/vf3_away_batch48_adapter_6.c
    src/fight/vf3_away_batch48_adapter_7.c
    src/fight/vf3_away_batch49_adapter.c
    src/fight/vf3_away_batch49_adapter_0.c
    src/fight/vf3_away_batch49_adapter_1.c
    src/fight/vf3_away_batch49_adapter_2.c
    src/fight/vf3_away_batch49_adapter_3.c
    src/fight/vf3_away_batch49_adapter_4.c
    src/fight/vf3_away_batch49_adapter_5.c
    src/fight/vf3_away_batch49_adapter_6.c
    src/fight/vf3_away_batch4_adapter.c
    src/fight/vf3_away_batch4_adapter_0.c
    src/fight/vf3_away_batch4_adapter_1.c
    src/fight/vf3_away_batch4_adapter_10.c
    src/fight/vf3_away_batch4_adapter_11.c
    src/fight/vf3_away_batch4_adapter_12.c
    src/fight/vf3_away_batch4_adapter_13.c
    src/fight/vf3_away_batch4_adapter_14.c
    src/fight/vf3_away_batch4_adapter_15.c
    src/fight/vf3_away_batch4_adapter_16.c
    src/fight/vf3_away_batch4_adapter_17.c
    src/fight/vf3_away_batch4_adapter_18.c
    src/fight/vf3_away_batch4_adapter_19.c
    src/fight/vf3_away_batch4_adapter_2.c
    src/fight/vf3_away_batch4_adapter_20.c
    src/fight/vf3_away_batch4_adapter_21.c
    src/fight/vf3_away_batch4_adapter_22.c
    src/fight/vf3_away_batch4_adapter_23.c
    src/fight/vf3_away_batch4_adapter_24.c
    src/fight/vf3_away_batch4_adapter_25.c
    src/fight/vf3_away_batch4_adapter_3.c
    src/fight/vf3_away_batch4_adapter_4.c
    src/fight/vf3_away_batch4_adapter_5.c
    src/fight/vf3_away_batch4_adapter_6.c
    src/fight/vf3_away_batch4_adapter_7.c
    src/fight/vf3_away_batch4_adapter_8.c
    src/fight/vf3_away_batch4_adapter_9.c
    src/fight/vf3_away_batch50_adapter.c
    src/fight/vf3_away_batch50_adapter_0.c
    src/fight/vf3_away_batch50_adapter_1.c
    src/fight/vf3_away_batch50_adapter_2.c
    src/fight/vf3_away_batch50_adapter_3.c
    src/fight/vf3_away_batch50_adapter_4.c
    src/fight/vf3_away_batch50_adapter_5.c
    src/fight/vf3_away_batch50_adapter_6.c
    src/fight/vf3_away_batch50_adapter_7.c
    src/fight/vf3_away_batch50_adapter_8.c
    src/fight/vf3_away_batch50_adapter_9.c
    src/fight/vf3_away_batch51_adapter.c
    src/fight/vf3_away_batch51_adapter_0.c
    src/fight/vf3_away_batch51_adapter_1.c
    src/fight/vf3_away_batch51_adapter_2.c
    src/fight/vf3_away_batch51_adapter_3.c
    src/fight/vf3_away_batch51_adapter_4.c
    src/fight/vf3_away_batch51_adapter_5.c
    src/fight/vf3_away_batch52_adapter.c
    src/fight/vf3_away_batch52_adapter_0.c
    src/fight/vf3_away_batch52_adapter_1.c
    src/fight/vf3_away_batch52_adapter_2.c
    src/fight/vf3_away_batch52_adapter_3.c
    src/fight/vf3_away_batch52_adapter_4.c
    src/fight/vf3_away_batch53_adapter.c
    src/fight/vf3_away_batch53_adapter_0.c
    src/fight/vf3_away_batch53_adapter_1.c
    src/fight/vf3_away_batch53_adapter_10.c
    src/fight/vf3_away_batch53_adapter_2.c
    src/fight/vf3_away_batch53_adapter_3.c
    src/fight/vf3_away_batch53_adapter_4.c
    src/fight/vf3_away_batch53_adapter_5.c
    src/fight/vf3_away_batch53_adapter_6.c
    src/fight/vf3_away_batch53_adapter_7.c
    src/fight/vf3_away_batch53_adapter_8.c
    src/fight/vf3_away_batch53_adapter_9.c
    src/fight/vf3_away_batch54_adapter.c
    src/fight/vf3_away_batch54_adapter_0.c
    src/fight/vf3_away_batch54_adapter_1.c
    src/fight/vf3_away_batch54_adapter_2.c
    src/fight/vf3_away_batch54_adapter_3.c
    src/fight/vf3_away_batch54_adapter_4.c
    src/fight/vf3_away_batch54_adapter_5.c
    src/fight/vf3_away_batch55_adapter.c
    src/fight/vf3_away_batch55_adapter_0.c
    src/fight/vf3_away_batch55_adapter_1.c
    src/fight/vf3_away_batch55_adapter_2.c
    src/fight/vf3_away_batch55_adapter_3.c
    src/fight/vf3_away_batch55_adapter_4.c
    src/fight/vf3_away_batch55_adapter_5.c
    src/fight/vf3_away_batch55_adapter_6.c
    src/fight/vf3_away_batch56_adapter.c
    src/fight/vf3_away_batch56_adapter_0.c
    src/fight/vf3_away_batch56_adapter_1.c
    src/fight/vf3_away_batch56_adapter_2.c
    src/fight/vf3_away_batch56_adapter_3.c
    src/fight/vf3_away_batch56_adapter_4.c
    src/fight/vf3_away_batch56_adapter_5.c
    src/fight/vf3_away_batch56_adapter_6.c
    src/fight/vf3_away_batch57_adapter.c
    src/fight/vf3_away_batch57_adapter_0.c
    src/fight/vf3_away_batch57_adapter_1.c
    src/fight/vf3_away_batch57_adapter_2.c
    src/fight/vf3_away_batch57_adapter_3.c
    src/fight/vf3_away_batch57_adapter_4.c
    src/fight/vf3_away_batch57_adapter_5.c
    src/fight/vf3_away_batch57_adapter_6.c
    src/fight/vf3_away_batch58_adapter.c
    src/fight/vf3_away_batch58_adapter_0.c
    src/fight/vf3_away_batch58_adapter_1.c
    src/fight/vf3_away_batch58_adapter_2.c
    src/fight/vf3_away_batch59_adapter.c
    src/fight/vf3_away_batch59_adapter_0.c
    src/fight/vf3_away_batch59_adapter_1.c
    src/fight/vf3_away_batch59_adapter_2.c
    src/fight/vf3_away_batch5_adapter.c
    src/fight/vf3_away_batch5_adapter_0.c
    src/fight/vf3_away_batch5_adapter_1.c
    src/fight/vf3_away_batch5_adapter_10.c
    src/fight/vf3_away_batch5_adapter_11.c
    src/fight/vf3_away_batch5_adapter_12.c
    src/fight/vf3_away_batch5_adapter_13.c
    src/fight/vf3_away_batch5_adapter_14.c
    src/fight/vf3_away_batch5_adapter_15.c
    src/fight/vf3_away_batch5_adapter_16.c
    src/fight/vf3_away_batch5_adapter_17.c
    src/fight/vf3_away_batch5_adapter_18.c
    src/fight/vf3_away_batch5_adapter_19.c
    src/fight/vf3_away_batch5_adapter_2.c
    src/fight/vf3_away_batch5_adapter_20.c
    src/fight/vf3_away_batch5_adapter_21.c
    src/fight/vf3_away_batch5_adapter_22.c
    src/fight/vf3_away_batch5_adapter_23.c
    src/fight/vf3_away_batch5_adapter_24.c
    src/fight/vf3_away_batch5_adapter_25.c
    src/fight/vf3_away_batch5_adapter_3.c
    src/fight/vf3_away_batch5_adapter_4.c
    src/fight/vf3_away_batch5_adapter_5.c
    src/fight/vf3_away_batch5_adapter_6.c
    src/fight/vf3_away_batch5_adapter_7.c
    src/fight/vf3_away_batch5_adapter_8.c
    src/fight/vf3_away_batch5_adapter_9.c
    src/fight/vf3_away_batch60_adapter.c
    src/fight/vf3_away_batch60_adapter_0.c
    src/fight/vf3_away_batch60_adapter_1.c
    src/fight/vf3_away_batch61_adapter.c
    src/fight/vf3_away_batch61_adapter_0.c
    src/fight/vf3_away_batch61_adapter_1.c
    src/fight/vf3_away_batch61_adapter_2.c
    src/fight/vf3_away_batch62_adapter.c
    src/fight/vf3_away_batch62_adapter_0.c
    src/fight/vf3_away_batch62_adapter_1.c
    src/fight/vf3_away_batch62_adapter_2.c
    src/fight/vf3_away_batch62_adapter_3.c
    src/fight/vf3_away_batch62_adapter_4.c
    src/fight/vf3_away_batch62_adapter_5.c
    src/fight/vf3_away_batch62_adapter_6.c
    src/fight/vf3_away_batch62_adapter_7.c
    src/fight/vf3_away_batch63_adapter.c
    src/fight/vf3_away_batch63_adapter_0.c
    src/fight/vf3_away_batch63_adapter_1.c
    src/fight/vf3_away_batch63_adapter_10.c
    src/fight/vf3_away_batch63_adapter_11.c
    src/fight/vf3_away_batch63_adapter_2.c
    src/fight/vf3_away_batch63_adapter_3.c
    src/fight/vf3_away_batch63_adapter_4.c
    src/fight/vf3_away_batch63_adapter_5.c
    src/fight/vf3_away_batch63_adapter_6.c
    src/fight/vf3_away_batch63_adapter_7.c
    src/fight/vf3_away_batch63_adapter_8.c
    src/fight/vf3_away_batch63_adapter_9.c
    src/fight/vf3_away_batch64_adapter.c
    src/fight/vf3_away_batch64_adapter_0.c
    src/fight/vf3_away_batch64_adapter_1.c
    src/fight/vf3_away_batch64_adapter_2.c
    src/fight/vf3_away_batch64_adapter_3.c
    src/fight/vf3_away_batch64_adapter_4.c
    src/fight/vf3_away_batch64_adapter_5.c
    src/fight/vf3_away_batch64_adapter_6.c
    src/fight/vf3_away_batch64_adapter_7.c
    src/fight/vf3_away_batch65_adapter.c
    src/fight/vf3_away_batch65_adapter_0.c
    src/fight/vf3_away_batch65_adapter_1.c
    src/fight/vf3_away_batch65_adapter_2.c
    src/fight/vf3_away_batch65_adapter_3.c
    src/fight/vf3_away_batch65_adapter_4.c
    src/fight/vf3_away_batch65_adapter_5.c
    src/fight/vf3_away_batch65_adapter_6.c
    src/fight/vf3_away_batch65_adapter_7.c
    src/fight/vf3_away_batch66_adapter.c
    src/fight/vf3_away_batch66_adapter_0.c
    src/fight/vf3_away_batch66_adapter_1.c
    src/fight/vf3_away_batch66_adapter_2.c
    src/fight/vf3_away_batch66_adapter_3.c
    src/fight/vf3_away_batch66_adapter_4.c
    src/fight/vf3_away_batch67_adapter.c
    src/fight/vf3_away_batch67_adapter_0.c
    src/fight/vf3_away_batch67_adapter_1.c
    src/fight/vf3_away_batch67_adapter_2.c
    src/fight/vf3_away_batch67_adapter_3.c
    src/fight/vf3_away_batch67_adapter_4.c
    src/fight/vf3_away_batch68_adapter.c
    src/fight/vf3_away_batch68_adapter_0.c
    src/fight/vf3_away_batch68_adapter_1.c
    src/fight/vf3_away_batch68_adapter_2.c
    src/fight/vf3_away_batch68_adapter_3.c
    src/fight/vf3_away_batch68_adapter_4.c
    src/fight/vf3_away_batch68_adapter_5.c
    src/fight/vf3_away_batch69_adapter.c
    src/fight/vf3_away_batch69_adapter_0.c
    src/fight/vf3_away_batch69_adapter_1.c
    src/fight/vf3_away_batch69_adapter_10.c
    src/fight/vf3_away_batch69_adapter_11.c
    src/fight/vf3_away_batch69_adapter_12.c
    src/fight/vf3_away_batch69_adapter_13.c
    src/fight/vf3_away_batch69_adapter_14.c
    src/fight/vf3_away_batch69_adapter_15.c
    src/fight/vf3_away_batch69_adapter_16.c
    src/fight/vf3_away_batch69_adapter_17.c
    src/fight/vf3_away_batch69_adapter_18.c
    src/fight/vf3_away_batch69_adapter_19.c
    src/fight/vf3_away_batch69_adapter_2.c
    src/fight/vf3_away_batch69_adapter_20.c
    src/fight/vf3_away_batch69_adapter_21.c
    src/fight/vf3_away_batch69_adapter_22.c
    src/fight/vf3_away_batch69_adapter_23.c
    src/fight/vf3_away_batch69_adapter_24.c
    src/fight/vf3_away_batch69_adapter_25.c
    src/fight/vf3_away_batch69_adapter_3.c
    src/fight/vf3_away_batch69_adapter_4.c
    src/fight/vf3_away_batch69_adapter_5.c
    src/fight/vf3_away_batch69_adapter_6.c
    src/fight/vf3_away_batch69_adapter_7.c
    src/fight/vf3_away_batch69_adapter_8.c
    src/fight/vf3_away_batch69_adapter_9.c
    src/fight/vf3_away_batch6_adapter.c
    src/fight/vf3_away_batch6_adapter_0.c
    src/fight/vf3_away_batch6_adapter_1.c
    src/fight/vf3_away_batch6_adapter_10.c
    src/fight/vf3_away_batch6_adapter_11.c
    src/fight/vf3_away_batch6_adapter_12.c
    src/fight/vf3_away_batch6_adapter_13.c
    src/fight/vf3_away_batch6_adapter_14.c
    src/fight/vf3_away_batch6_adapter_15.c
    src/fight/vf3_away_batch6_adapter_16.c
    src/fight/vf3_away_batch6_adapter_17.c
    src/fight/vf3_away_batch6_adapter_18.c
    src/fight/vf3_away_batch6_adapter_19.c
    src/fight/vf3_away_batch6_adapter_2.c
    src/fight/vf3_away_batch6_adapter_20.c
    src/fight/vf3_away_batch6_adapter_21.c
    src/fight/vf3_away_batch6_adapter_22.c
    src/fight/vf3_away_batch6_adapter_23.c
    src/fight/vf3_away_batch6_adapter_24.c
    src/fight/vf3_away_batch6_adapter_25.c
    src/fight/vf3_away_batch6_adapter_26.c
    src/fight/vf3_away_batch6_adapter_27.c
    src/fight/vf3_away_batch6_adapter_28.c
    src/fight/vf3_away_batch6_adapter_3.c
    src/fight/vf3_away_batch6_adapter_4.c
    src/fight/vf3_away_batch6_adapter_5.c
    src/fight/vf3_away_batch6_adapter_6.c
    src/fight/vf3_away_batch6_adapter_7.c
    src/fight/vf3_away_batch6_adapter_8.c
    src/fight/vf3_away_batch6_adapter_9.c
    src/fight/vf3_away_batch70_adapter.c
    src/fight/vf3_away_batch70_adapter_0.c
    src/fight/vf3_away_batch70_adapter_1.c
    src/fight/vf3_away_batch70_adapter_10.c
    src/fight/vf3_away_batch70_adapter_11.c
    src/fight/vf3_away_batch70_adapter_12.c
    src/fight/vf3_away_batch70_adapter_13.c
    src/fight/vf3_away_batch70_adapter_14.c
    src/fight/vf3_away_batch70_adapter_15.c
    src/fight/vf3_away_batch70_adapter_16.c
    src/fight/vf3_away_batch70_adapter_17.c
    src/fight/vf3_away_batch70_adapter_18.c
    src/fight/vf3_away_batch70_adapter_19.c
    src/fight/vf3_away_batch70_adapter_2.c
    src/fight/vf3_away_batch70_adapter_20.c
    src/fight/vf3_away_batch70_adapter_21.c
    src/fight/vf3_away_batch70_adapter_22.c
    src/fight/vf3_away_batch70_adapter_23.c
    src/fight/vf3_away_batch70_adapter_24.c
    src/fight/vf3_away_batch70_adapter_25.c
    src/fight/vf3_away_batch70_adapter_26.c
    src/fight/vf3_away_batch70_adapter_27.c
    src/fight/vf3_away_batch70_adapter_28.c
    src/fight/vf3_away_batch70_adapter_29.c
    src/fight/vf3_away_batch70_adapter_3.c
    src/fight/vf3_away_batch70_adapter_30.c
    src/fight/vf3_away_batch70_adapter_31.c
    src/fight/vf3_away_batch70_adapter_32.c
    src/fight/vf3_away_batch70_adapter_33.c
    src/fight/vf3_away_batch70_adapter_34.c
    src/fight/vf3_away_batch70_adapter_35.c
    src/fight/vf3_away_batch70_adapter_36.c
    src/fight/vf3_away_batch70_adapter_37.c
    src/fight/vf3_away_batch70_adapter_38.c
    src/fight/vf3_away_batch70_adapter_39.c
    src/fight/vf3_away_batch70_adapter_4.c
    src/fight/vf3_away_batch70_adapter_5.c
    src/fight/vf3_away_batch70_adapter_6.c
    src/fight/vf3_away_batch70_adapter_7.c
    src/fight/vf3_away_batch70_adapter_8.c
    src/fight/vf3_away_batch70_adapter_9.c
    src/fight/vf3_away_batch71_adapter.c
    src/fight/vf3_away_batch71_adapter_0.c
    src/fight/vf3_away_batch71_adapter_1.c
    src/fight/vf3_away_batch71_adapter_10.c
    src/fight/vf3_away_batch71_adapter_11.c
    src/fight/vf3_away_batch71_adapter_12.c
    src/fight/vf3_away_batch71_adapter_13.c
    src/fight/vf3_away_batch71_adapter_14.c
    src/fight/vf3_away_batch71_adapter_15.c
    src/fight/vf3_away_batch71_adapter_16.c
    src/fight/vf3_away_batch71_adapter_17.c
    src/fight/vf3_away_batch71_adapter_18.c
    src/fight/vf3_away_batch71_adapter_19.c
    src/fight/vf3_away_batch71_adapter_2.c
    src/fight/vf3_away_batch71_adapter_20.c
    src/fight/vf3_away_batch71_adapter_21.c
    src/fight/vf3_away_batch71_adapter_22.c
    src/fight/vf3_away_batch71_adapter_23.c
    src/fight/vf3_away_batch71_adapter_24.c
    src/fight/vf3_away_batch71_adapter_25.c
    src/fight/vf3_away_batch71_adapter_26.c
    src/fight/vf3_away_batch71_adapter_27.c
    src/fight/vf3_away_batch71_adapter_28.c
    src/fight/vf3_away_batch71_adapter_29.c
    src/fight/vf3_away_batch71_adapter_3.c
    src/fight/vf3_away_batch71_adapter_30.c
    src/fight/vf3_away_batch71_adapter_31.c
    src/fight/vf3_away_batch71_adapter_32.c
    src/fight/vf3_away_batch71_adapter_33.c
    src/fight/vf3_away_batch71_adapter_34.c
    src/fight/vf3_away_batch71_adapter_35.c
    src/fight/vf3_away_batch71_adapter_36.c
    src/fight/vf3_away_batch71_adapter_37.c
    src/fight/vf3_away_batch71_adapter_38.c
    src/fight/vf3_away_batch71_adapter_39.c
    src/fight/vf3_away_batch71_adapter_4.c
    src/fight/vf3_away_batch71_adapter_40.c
    src/fight/vf3_away_batch71_adapter_41.c
    src/fight/vf3_away_batch71_adapter_42.c
    src/fight/vf3_away_batch71_adapter_43.c
    src/fight/vf3_away_batch71_adapter_44.c
    src/fight/vf3_away_batch71_adapter_45.c
    src/fight/vf3_away_batch71_adapter_46.c
    src/fight/vf3_away_batch71_adapter_47.c
    src/fight/vf3_away_batch71_adapter_48.c
    src/fight/vf3_away_batch71_adapter_49.c
    src/fight/vf3_away_batch71_adapter_5.c
    src/fight/vf3_away_batch71_adapter_50.c
    src/fight/vf3_away_batch71_adapter_51.c
    src/fight/vf3_away_batch71_adapter_6.c
    src/fight/vf3_away_batch71_adapter_7.c
    src/fight/vf3_away_batch71_adapter_8.c
    src/fight/vf3_away_batch71_adapter_9.c
    src/fight/vf3_away_batch72_adapter.c
    src/fight/vf3_away_batch72_adapter_0.c
    src/fight/vf3_away_batch72_adapter_1.c
    src/fight/vf3_away_batch72_adapter_10.c
    src/fight/vf3_away_batch72_adapter_11.c
    src/fight/vf3_away_batch72_adapter_12.c
    src/fight/vf3_away_batch72_adapter_13.c
    src/fight/vf3_away_batch72_adapter_14.c
    src/fight/vf3_away_batch72_adapter_15.c
    src/fight/vf3_away_batch72_adapter_16.c
    src/fight/vf3_away_batch72_adapter_17.c
    src/fight/vf3_away_batch72_adapter_18.c
    src/fight/vf3_away_batch72_adapter_19.c
    src/fight/vf3_away_batch72_adapter_2.c
    src/fight/vf3_away_batch72_adapter_20.c
    src/fight/vf3_away_batch72_adapter_21.c
    src/fight/vf3_away_batch72_adapter_22.c
    src/fight/vf3_away_batch72_adapter_23.c
    src/fight/vf3_away_batch72_adapter_24.c
    src/fight/vf3_away_batch72_adapter_25.c
    src/fight/vf3_away_batch72_adapter_26.c
    src/fight/vf3_away_batch72_adapter_27.c
    src/fight/vf3_away_batch72_adapter_28.c
    src/fight/vf3_away_batch72_adapter_29.c
    src/fight/vf3_away_batch72_adapter_3.c
    src/fight/vf3_away_batch72_adapter_30.c
    src/fight/vf3_away_batch72_adapter_31.c
    src/fight/vf3_away_batch72_adapter_32.c
    src/fight/vf3_away_batch72_adapter_33.c
    src/fight/vf3_away_batch72_adapter_34.c
    src/fight/vf3_away_batch72_adapter_35.c
    src/fight/vf3_away_batch72_adapter_36.c
    src/fight/vf3_away_batch72_adapter_37.c
    src/fight/vf3_away_batch72_adapter_4.c
    src/fight/vf3_away_batch72_adapter_5.c
    src/fight/vf3_away_batch72_adapter_6.c
    src/fight/vf3_away_batch72_adapter_7.c
    src/fight/vf3_away_batch72_adapter_8.c
    src/fight/vf3_away_batch72_adapter_9.c
    src/fight/vf3_away_batch73_adapter.c
    src/fight/vf3_away_batch73_adapter_0.c
    src/fight/vf3_away_batch73_adapter_1.c
    src/fight/vf3_away_batch73_adapter_10.c
    src/fight/vf3_away_batch73_adapter_11.c
    src/fight/vf3_away_batch73_adapter_12.c
    src/fight/vf3_away_batch73_adapter_13.c
    src/fight/vf3_away_batch73_adapter_14.c
    src/fight/vf3_away_batch73_adapter_15.c
    src/fight/vf3_away_batch73_adapter_16.c
    src/fight/vf3_away_batch73_adapter_17.c
    src/fight/vf3_away_batch73_adapter_18.c
    src/fight/vf3_away_batch73_adapter_19.c
    src/fight/vf3_away_batch73_adapter_2.c
    src/fight/vf3_away_batch73_adapter_20.c
    src/fight/vf3_away_batch73_adapter_21.c
    src/fight/vf3_away_batch73_adapter_22.c
    src/fight/vf3_away_batch73_adapter_23.c
    src/fight/vf3_away_batch73_adapter_24.c
    src/fight/vf3_away_batch73_adapter_25.c
    src/fight/vf3_away_batch73_adapter_26.c
    src/fight/vf3_away_batch73_adapter_3.c
    src/fight/vf3_away_batch73_adapter_4.c
    src/fight/vf3_away_batch73_adapter_5.c
    src/fight/vf3_away_batch73_adapter_6.c
    src/fight/vf3_away_batch73_adapter_7.c
    src/fight/vf3_away_batch73_adapter_8.c
    src/fight/vf3_away_batch73_adapter_9.c
    src/fight/vf3_away_batch74_adapter.c
    src/fight/vf3_away_batch74_adapter_0.c
    src/fight/vf3_away_batch74_adapter_1.c
    src/fight/vf3_away_batch74_adapter_2.c
    src/fight/vf3_away_batch75_adapter.c
    src/fight/vf3_away_batch75_adapter_0.c
    src/fight/vf3_away_batch75_adapter_1.c
    src/fight/vf3_away_batch75_adapter_10.c
    src/fight/vf3_away_batch75_adapter_2.c
    src/fight/vf3_away_batch75_adapter_3.c
    src/fight/vf3_away_batch75_adapter_4.c
    src/fight/vf3_away_batch75_adapter_5.c
    src/fight/vf3_away_batch75_adapter_6.c
    src/fight/vf3_away_batch75_adapter_7.c
    src/fight/vf3_away_batch75_adapter_8.c
    src/fight/vf3_away_batch75_adapter_9.c
    src/fight/vf3_away_batch76_adapter.c
    src/fight/vf3_away_batch76_adapter_0.c
    src/fight/vf3_away_batch76_adapter_1.c
    src/fight/vf3_away_batch76_adapter_2.c
    src/fight/vf3_away_batch76_adapter_3.c
    src/fight/vf3_away_batch76_adapter_4.c
    src/fight/vf3_away_batch76_adapter_5.c
    src/fight/vf3_away_batch76_adapter_6.c
    src/fight/vf3_away_batch77_adapter.c
    src/fight/vf3_away_batch77_adapter_0.c
    src/fight/vf3_away_batch77_adapter_1.c
    src/fight/vf3_away_batch77_adapter_10.c
    src/fight/vf3_away_batch77_adapter_11.c
    src/fight/vf3_away_batch77_adapter_12.c
    src/fight/vf3_away_batch77_adapter_13.c
    src/fight/vf3_away_batch77_adapter_14.c
    src/fight/vf3_away_batch77_adapter_15.c
    src/fight/vf3_away_batch77_adapter_2.c
    src/fight/vf3_away_batch77_adapter_3.c
    src/fight/vf3_away_batch77_adapter_4.c
    src/fight/vf3_away_batch77_adapter_5.c
    src/fight/vf3_away_batch77_adapter_6.c
    src/fight/vf3_away_batch77_adapter_7.c
    src/fight/vf3_away_batch77_adapter_8.c
    src/fight/vf3_away_batch77_adapter_9.c
    src/fight/vf3_away_batch78_adapter.c
    src/fight/vf3_away_batch78_adapter_0.c
    src/fight/vf3_away_batch78_adapter_1.c
    src/fight/vf3_away_batch78_adapter_10.c
    src/fight/vf3_away_batch78_adapter_11.c
    src/fight/vf3_away_batch78_adapter_12.c
    src/fight/vf3_away_batch78_adapter_13.c
    src/fight/vf3_away_batch78_adapter_2.c
    src/fight/vf3_away_batch78_adapter_3.c
    src/fight/vf3_away_batch78_adapter_4.c
    src/fight/vf3_away_batch78_adapter_5.c
    src/fight/vf3_away_batch78_adapter_6.c
    src/fight/vf3_away_batch78_adapter_7.c
    src/fight/vf3_away_batch78_adapter_8.c
    src/fight/vf3_away_batch78_adapter_9.c
    src/fight/vf3_away_batch79_adapter.c
    src/fight/vf3_away_batch79_adapter_0.c
    src/fight/vf3_away_batch79_adapter_1.c
    src/fight/vf3_away_batch79_adapter_2.c
    src/fight/vf3_away_batch79_adapter_3.c
    src/fight/vf3_away_batch7_adapter.c
    src/fight/vf3_away_batch7_adapter_0.c
    src/fight/vf3_away_batch7_adapter_1.c
    src/fight/vf3_away_batch7_adapter_10.c
    src/fight/vf3_away_batch7_adapter_11.c
    src/fight/vf3_away_batch7_adapter_12.c
    src/fight/vf3_away_batch7_adapter_13.c
    src/fight/vf3_away_batch7_adapter_14.c
    src/fight/vf3_away_batch7_adapter_15.c
    src/fight/vf3_away_batch7_adapter_16.c
    src/fight/vf3_away_batch7_adapter_17.c
    src/fight/vf3_away_batch7_adapter_18.c
    src/fight/vf3_away_batch7_adapter_19.c
    src/fight/vf3_away_batch7_adapter_2.c
    src/fight/vf3_away_batch7_adapter_20.c
    src/fight/vf3_away_batch7_adapter_21.c
    src/fight/vf3_away_batch7_adapter_22.c
    src/fight/vf3_away_batch7_adapter_23.c
    src/fight/vf3_away_batch7_adapter_24.c
    src/fight/vf3_away_batch7_adapter_25.c
    src/fight/vf3_away_batch7_adapter_3.c
    src/fight/vf3_away_batch7_adapter_4.c
    src/fight/vf3_away_batch7_adapter_5.c
    src/fight/vf3_away_batch7_adapter_6.c
    src/fight/vf3_away_batch7_adapter_7.c
    src/fight/vf3_away_batch7_adapter_8.c
    src/fight/vf3_away_batch7_adapter_9.c
    src/fight/vf3_away_batch80_adapter.c
    src/fight/vf3_away_batch80_adapter_0.c
    src/fight/vf3_away_batch80_adapter_1.c
    src/fight/vf3_away_batch80_adapter_10.c
    src/fight/vf3_away_batch80_adapter_11.c
    src/fight/vf3_away_batch80_adapter_12.c
    src/fight/vf3_away_batch80_adapter_13.c
    src/fight/vf3_away_batch80_adapter_14.c
    src/fight/vf3_away_batch80_adapter_15.c
    src/fight/vf3_away_batch80_adapter_16.c
    src/fight/vf3_away_batch80_adapter_17.c
    src/fight/vf3_away_batch80_adapter_18.c
    src/fight/vf3_away_batch80_adapter_19.c
    src/fight/vf3_away_batch80_adapter_2.c
    src/fight/vf3_away_batch80_adapter_20.c
    src/fight/vf3_away_batch80_adapter_21.c
    src/fight/vf3_away_batch80_adapter_22.c
    src/fight/vf3_away_batch80_adapter_23.c
    src/fight/vf3_away_batch80_adapter_24.c
    src/fight/vf3_away_batch80_adapter_25.c
    src/fight/vf3_away_batch80_adapter_26.c
    src/fight/vf3_away_batch80_adapter_27.c
    src/fight/vf3_away_batch80_adapter_28.c
    src/fight/vf3_away_batch80_adapter_29.c
    src/fight/vf3_away_batch80_adapter_3.c
    src/fight/vf3_away_batch80_adapter_30.c
    src/fight/vf3_away_batch80_adapter_4.c
    src/fight/vf3_away_batch80_adapter_5.c
    src/fight/vf3_away_batch80_adapter_6.c
    src/fight/vf3_away_batch80_adapter_7.c
    src/fight/vf3_away_batch80_adapter_8.c
    src/fight/vf3_away_batch80_adapter_9.c
    src/fight/vf3_away_batch81_adapter.c
    src/fight/vf3_away_batch81_adapter_0.c
    src/fight/vf3_away_batch81_adapter_1.c
    src/fight/vf3_away_batch81_adapter_10.c
    src/fight/vf3_away_batch81_adapter_11.c
    src/fight/vf3_away_batch81_adapter_12.c
    src/fight/vf3_away_batch81_adapter_13.c
    src/fight/vf3_away_batch81_adapter_14.c
    src/fight/vf3_away_batch81_adapter_2.c
    src/fight/vf3_away_batch81_adapter_3.c
    src/fight/vf3_away_batch81_adapter_4.c
    src/fight/vf3_away_batch81_adapter_5.c
    src/fight/vf3_away_batch81_adapter_6.c
    src/fight/vf3_away_batch81_adapter_7.c
    src/fight/vf3_away_batch81_adapter_8.c
    src/fight/vf3_away_batch81_adapter_9.c
    src/fight/vf3_away_batch82_adapter.c
    src/fight/vf3_away_batch82_adapter_0.c
    src/fight/vf3_away_batch82_adapter_1.c
    src/fight/vf3_away_batch82_adapter_2.c
    src/fight/vf3_away_batch82_adapter_3.c
    src/fight/vf3_away_batch82_adapter_4.c
    src/fight/vf3_away_batch83_adapter.c
    src/fight/vf3_away_batch83_adapter_0.c
    src/fight/vf3_away_batch83_adapter_1.c
    src/fight/vf3_away_batch83_adapter_2.c
    src/fight/vf3_away_batch83_adapter_3.c
    src/fight/vf3_away_batch83_adapter_4.c
    src/fight/vf3_away_batch83_adapter_5.c
    src/fight/vf3_away_batch83_adapter_6.c
    src/fight/vf3_away_batch83_adapter_7.c
    src/fight/vf3_away_batch83_adapter_8.c
    src/fight/vf3_away_batch83_adapter_9.c
    src/fight/vf3_away_batch84_adapter.c
    src/fight/vf3_away_batch84_adapter_0.c
    src/fight/vf3_away_batch84_adapter_1.c
    src/fight/vf3_away_batch84_adapter_10.c
    src/fight/vf3_away_batch84_adapter_11.c
    src/fight/vf3_away_batch84_adapter_2.c
    src/fight/vf3_away_batch84_adapter_3.c
    src/fight/vf3_away_batch84_adapter_4.c
    src/fight/vf3_away_batch84_adapter_5.c
    src/fight/vf3_away_batch84_adapter_6.c
    src/fight/vf3_away_batch84_adapter_7.c
    src/fight/vf3_away_batch84_adapter_8.c
    src/fight/vf3_away_batch84_adapter_9.c
    src/fight/vf3_away_batch85_adapter.c
    src/fight/vf3_away_batch85_adapter_0.c
    src/fight/vf3_away_batch85_adapter_1.c
    src/fight/vf3_away_batch85_adapter_2.c
    src/fight/vf3_away_batch85_adapter_3.c
    src/fight/vf3_away_batch85_adapter_4.c
    src/fight/vf3_away_batch86_adapter.c
    src/fight/vf3_away_batch86_adapter_0.c
    src/fight/vf3_away_batch86_adapter_1.c
    src/fight/vf3_away_batch86_adapter_2.c
    src/fight/vf3_away_batch87_adapter.c
    src/fight/vf3_away_batch87_adapter_0.c
    src/fight/vf3_away_batch87_adapter_1.c
    src/fight/vf3_away_batch87_adapter_2.c
    src/fight/vf3_away_batch87_adapter_3.c
    src/fight/vf3_away_batch88_adapter.c
    src/fight/vf3_away_batch88_adapter_0.c
    src/fight/vf3_away_batch88_adapter_1.c
    src/fight/vf3_away_batch88_adapter_2.c
    src/fight/vf3_away_batch89_adapter.c
    src/fight/vf3_away_batch89_adapter_0.c
    src/fight/vf3_away_batch89_adapter_1.c
    src/fight/vf3_away_batch89_adapter_2.c
    src/fight/vf3_away_batch89_adapter_3.c
    src/fight/vf3_away_batch89_adapter_4.c
    src/fight/vf3_away_batch89_adapter_5.c
    src/fight/vf3_away_batch89_adapter_6.c
    src/fight/vf3_away_batch89_adapter_7.c
    src/fight/vf3_away_batch89_adapter_8.c
    src/fight/vf3_away_batch8_adapter.c
    src/fight/vf3_away_batch8_adapter_0.c
    src/fight/vf3_away_batch8_adapter_1.c
    src/fight/vf3_away_batch8_adapter_10.c
    src/fight/vf3_away_batch8_adapter_11.c
    src/fight/vf3_away_batch8_adapter_12.c
    src/fight/vf3_away_batch8_adapter_13.c
    src/fight/vf3_away_batch8_adapter_14.c
    src/fight/vf3_away_batch8_adapter_15.c
    src/fight/vf3_away_batch8_adapter_16.c
    src/fight/vf3_away_batch8_adapter_17.c
    src/fight/vf3_away_batch8_adapter_18.c
    src/fight/vf3_away_batch8_adapter_19.c
    src/fight/vf3_away_batch8_adapter_2.c
    src/fight/vf3_away_batch8_adapter_20.c
    src/fight/vf3_away_batch8_adapter_21.c
    src/fight/vf3_away_batch8_adapter_22.c
    src/fight/vf3_away_batch8_adapter_23.c
    src/fight/vf3_away_batch8_adapter_24.c
    src/fight/vf3_away_batch8_adapter_25.c
    src/fight/vf3_away_batch8_adapter_3.c
    src/fight/vf3_away_batch8_adapter_4.c
    src/fight/vf3_away_batch8_adapter_5.c
    src/fight/vf3_away_batch8_adapter_6.c
    src/fight/vf3_away_batch8_adapter_7.c
    src/fight/vf3_away_batch8_adapter_8.c
    src/fight/vf3_away_batch8_adapter_9.c
    src/fight/vf3_away_batch90_adapter.c
    src/fight/vf3_away_batch90_adapter_0.c
    src/fight/vf3_away_batch90_adapter_1.c
    src/fight/vf3_away_batch90_adapter_2.c
    src/fight/vf3_away_batch90_adapter_3.c
    src/fight/vf3_away_batch90_adapter_4.c
    src/fight/vf3_away_batch91_adapter.c
    src/fight/vf3_away_batch91_adapter_0.c
    src/fight/vf3_away_batch91_adapter_1.c
    src/fight/vf3_away_batch91_adapter_2.c
    src/fight/vf3_away_batch91_adapter_3.c
    src/fight/vf3_away_batch91_adapter_4.c
    src/fight/vf3_away_batch92_adapter.c
    src/fight/vf3_away_batch92_adapter_0.c
    src/fight/vf3_away_batch92_adapter_1.c
    src/fight/vf3_away_batch92_adapter_2.c
    src/fight/vf3_away_batch92_adapter_3.c
    src/fight/vf3_away_batch92_adapter_4.c
    src/fight/vf3_away_batch93_adapter.c
    src/fight/vf3_away_batch93_adapter_0.c
    src/fight/vf3_away_batch93_adapter_1.c
    src/fight/vf3_away_batch93_adapter_2.c
    src/fight/vf3_away_batch93_adapter_3.c
    src/fight/vf3_away_batch93_adapter_4.c
    src/fight/vf3_away_batch94_adapter.c
    src/fight/vf3_away_batch94_adapter_0.c
    src/fight/vf3_away_batch94_adapter_1.c
    src/fight/vf3_away_batch94_adapter_2.c
    src/fight/vf3_away_batch94_adapter_3.c
    src/fight/vf3_away_batch94_adapter_4.c
    src/fight/vf3_away_batch95_adapter.c
    src/fight/vf3_away_batch95_adapter_0.c
    src/fight/vf3_away_batch95_adapter_1.c
    src/fight/vf3_away_batch95_adapter_10.c
    src/fight/vf3_away_batch95_adapter_2.c
    src/fight/vf3_away_batch95_adapter_3.c
    src/fight/vf3_away_batch95_adapter_4.c
    src/fight/vf3_away_batch95_adapter_5.c
    src/fight/vf3_away_batch95_adapter_6.c
    src/fight/vf3_away_batch95_adapter_7.c
    src/fight/vf3_away_batch95_adapter_8.c
    src/fight/vf3_away_batch95_adapter_9.c
    src/fight/vf3_away_batch96_adapter.c
    src/fight/vf3_away_batch96_adapter_0.c
    src/fight/vf3_away_batch96_adapter_1.c
    src/fight/vf3_away_batch96_adapter_2.c
    src/fight/vf3_away_batch97_adapter.c
    src/fight/vf3_away_batch97_adapter_0.c
    src/fight/vf3_away_batch97_adapter_1.c
    src/fight/vf3_away_batch97_adapter_2.c
    src/fight/vf3_away_batch97_adapter_3.c
    src/fight/vf3_away_batch97_adapter_4.c
    src/fight/vf3_away_batch97_adapter_5.c
    src/fight/vf3_away_batch98_adapter.c
    src/fight/vf3_away_batch98_adapter_0.c
    src/fight/vf3_away_batch98_adapter_1.c
    src/fight/vf3_away_batch98_adapter_10.c
    src/fight/vf3_away_batch98_adapter_11.c
    src/fight/vf3_away_batch98_adapter_12.c
    src/fight/vf3_away_batch98_adapter_2.c
    src/fight/vf3_away_batch98_adapter_3.c
    src/fight/vf3_away_batch98_adapter_4.c
    src/fight/vf3_away_batch98_adapter_5.c
    src/fight/vf3_away_batch98_adapter_6.c
    src/fight/vf3_away_batch98_adapter_7.c
    src/fight/vf3_away_batch98_adapter_8.c
    src/fight/vf3_away_batch98_adapter_9.c
    src/fight/vf3_away_batch99_adapter.c
    src/fight/vf3_away_batch99_adapter_0.c
    src/fight/vf3_away_batch99_adapter_1.c
    src/fight/vf3_away_batch99_adapter_2.c
    src/fight/vf3_away_batch99_adapter_3.c
    src/fight/vf3_away_batch99_adapter_4.c
    src/fight/vf3_away_batch99_adapter_5.c
    src/fight/vf3_away_batch9_adapter.c
    src/fight/vf3_away_batch9_adapter_0.c
    src/fight/vf3_away_batch9_adapter_1.c
    src/fight/vf3_away_batch9_adapter_10.c
    src/fight/vf3_away_batch9_adapter_11.c
    src/fight/vf3_away_batch9_adapter_12.c
    src/fight/vf3_away_batch9_adapter_13.c
    src/fight/vf3_away_batch9_adapter_14.c
    src/fight/vf3_away_batch9_adapter_15.c
    src/fight/vf3_away_batch9_adapter_16.c
    src/fight/vf3_away_batch9_adapter_17.c
    src/fight/vf3_away_batch9_adapter_18.c
    src/fight/vf3_away_batch9_adapter_19.c
    src/fight/vf3_away_batch9_adapter_2.c
    src/fight/vf3_away_batch9_adapter_20.c
    src/fight/vf3_away_batch9_adapter_21.c
    src/fight/vf3_away_batch9_adapter_22.c
    src/fight/vf3_away_batch9_adapter_23.c
    src/fight/vf3_away_batch9_adapter_3.c
    src/fight/vf3_away_batch9_adapter_4.c
    src/fight/vf3_away_batch9_adapter_5.c
    src/fight/vf3_away_batch9_adapter_6.c
    src/fight/vf3_away_batch9_adapter_7.c
    src/fight/vf3_away_batch9_adapter_8.c
    src/fight/vf3_away_batch9_adapter_9.c
    src/fight/vf3_away_batch100_adapter.c
    src/fight/vf3_away_batch100_adapter_0.c
    src/fight/vf3_away_batch100_adapter_1.c
    src/fight/vf3_away_batch100_adapter_10.c
    src/fight/vf3_away_batch100_adapter_11.c
    src/fight/vf3_away_batch100_adapter_12.c
    src/fight/vf3_away_batch100_adapter_13.c
    src/fight/vf3_away_batch100_adapter_14.c
    src/fight/vf3_away_batch100_adapter_15.c
    src/fight/vf3_away_batch100_adapter_16.c
    src/fight/vf3_away_batch100_adapter_17.c
    src/fight/vf3_away_batch100_adapter_18.c
    src/fight/vf3_away_batch100_adapter_19.c
    src/fight/vf3_away_batch100_adapter_2.c
    src/fight/vf3_away_batch100_adapter_20.c
    src/fight/vf3_away_batch100_adapter_21.c
    src/fight/vf3_away_batch100_adapter_22.c
    src/fight/vf3_away_batch100_adapter_23.c
    src/fight/vf3_away_batch100_adapter_24.c
    src/fight/vf3_away_batch100_adapter_25.c
    src/fight/vf3_away_batch100_adapter_26.c
    src/fight/vf3_away_batch100_adapter_27.c
    src/fight/vf3_away_batch100_adapter_28.c
    src/fight/vf3_away_batch100_adapter_29.c
    src/fight/vf3_away_batch100_adapter_3.c
    src/fight/vf3_away_batch100_adapter_4.c
    src/fight/vf3_away_batch100_adapter_5.c
    src/fight/vf3_away_batch100_adapter_6.c
    src/fight/vf3_away_batch100_adapter_7.c
    src/fight/vf3_away_batch100_adapter_8.c
    src/fight/vf3_away_batch100_adapter_9.c
    src/fight/vf3_away_batch101_adapter.c
    src/fight/vf3_away_batch101_adapter_0.c
    src/fight/vf3_away_batch101_adapter_1.c
    src/fight/vf3_away_batch101_adapter_2.c
    src/fight/vf3_away_batch101_adapter_3.c
    src/fight/vf3_away_batch101_adapter_4.c
    src/fight/vf3_away_batch101_adapter_5.c
    src/fight/vf3_away_batch101_adapter_6.c
    src/fight/vf3_away_batch101_adapter_7.c
    src/fight/vf3_away_batch101_adapter_8.c
    src/fight/vf3_away_batch101_adapter_9.c
    src/fight/vf3_away_batch102_adapter.c
    src/fight/vf3_away_batch102_adapter_0.c
    src/fight/vf3_away_batch102_adapter_1.c
    src/fight/vf3_away_batch102_adapter_2.c
    src/fight/vf3_away_batch103_adapter.c
    src/fight/vf3_away_batch103_adapter_0.c
    src/fight/vf3_away_batch103_adapter_1.c
    src/fight/vf3_away_batch103_adapter_2.c
    src/fight/vf3_away_batch103_adapter_3.c
    src/fight/vf3_away_batch104_adapter.c
    src/fight/vf3_away_batch104_adapter_0.c
    src/fight/vf3_away_batch104_adapter_1.c
    src/fight/vf3_away_batch105_adapter.c
    src/fight/vf3_away_batch105_adapter_0.c
    src/fight/vf3_away_batch105_adapter_1.c
    src/fight/vf3_away_batch105_adapter_2.c
    src/fight/vf3_away_batch105_adapter_3.c
    src/fight/vf3_away_batch105_adapter_4.c
    src/fight/vf3_away_batch105_adapter_5.c
    src/fight/vf3_away_batch106_adapter.c
    src/fight/vf3_away_batch106_adapter_0.c
    src/fight/vf3_away_batch106_adapter_1.c
    src/fight/vf3_away_batch106_adapter_2.c
    src/fight/vf3_away_batch106_adapter_3.c
    src/fight/vf3_away_batch106_adapter_4.c
    src/fight/vf3_away_batch106_adapter_5.c
    src/fight/vf3_away_batch106_adapter_6.c
    src/fight/vf3_away_batch107_adapter.c
    src/fight/vf3_away_batch107_adapter_0.c
    src/fight/vf3_away_batch107_adapter_1.c
    src/fight/vf3_away_batch108_adapter.c
    src/fight/vf3_away_batch108_adapter_0.c
    src/fight/vf3_away_batch108_adapter_1.c
    src/fight/vf3_away_batch108_adapter_2.c
    src/fight/vf3_away_batch108_adapter_3.c
    src/fight/vf3_away_batch108_adapter_4.c
    src/fight/vf3_away_batch108_adapter_5.c
    src/fight/vf3_away_batch108_adapter_6.c
    src/fight/vf3_away_batch109_adapter.c
    src/fight/vf3_away_batch109_adapter_0.c
    src/fight/vf3_away_batch109_adapter_1.c
    src/fight/vf3_away_batch109_adapter_2.c
    src/fight/vf3_away_batch109_adapter_3.c
    src/fight/vf3_away_batch10_adapter.c
    src/fight/vf3_away_batch10_adapter_0.c
    src/fight/vf3_away_batch10_adapter_1.c
    src/fight/vf3_away_batch10_adapter_10.c
    src/fight/vf3_away_batch10_adapter_11.c
    src/fight/vf3_away_batch10_adapter_12.c
    src/fight/vf3_away_batch10_adapter_13.c
    src/fight/vf3_away_batch10_adapter_14.c
    src/fight/vf3_away_batch10_adapter_15.c
    src/fight/vf3_away_batch10_adapter_16.c
    src/fight/vf3_away_batch10_adapter_17.c
    src/fight/vf3_away_batch10_adapter_18.c
    src/fight/vf3_away_batch10_adapter_19.c
    src/fight/vf3_away_batch10_adapter_2.c
    src/fight/vf3_away_batch10_adapter_20.c
    src/fight/vf3_away_batch10_adapter_21.c
    src/fight/vf3_away_batch10_adapter_22.c
    src/fight/vf3_away_batch10_adapter_23.c
    src/fight/vf3_away_batch10_adapter_24.c
    src/fight/vf3_away_batch10_adapter_25.c
    src/fight/vf3_away_batch10_adapter_26.c
    src/fight/vf3_away_batch10_adapter_27.c
    src/fight/vf3_away_batch10_adapter_28.c
    src/fight/vf3_away_batch10_adapter_29.c
    src/fight/vf3_away_batch10_adapter_3.c
    src/fight/vf3_away_batch10_adapter_30.c
    src/fight/vf3_away_batch10_adapter_31.c
    src/fight/vf3_away_batch10_adapter_32.c
    src/fight/vf3_away_batch10_adapter_33.c
    src/fight/vf3_away_batch10_adapter_34.c
    src/fight/vf3_away_batch10_adapter_35.c
    src/fight/vf3_away_batch10_adapter_36.c
    src/fight/vf3_away_batch10_adapter_37.c
    src/fight/vf3_away_batch10_adapter_4.c
    src/fight/vf3_away_batch10_adapter_5.c
    src/fight/vf3_away_batch10_adapter_6.c
    src/fight/vf3_away_batch10_adapter_7.c
    src/fight/vf3_away_batch10_adapter_8.c
    src/fight/vf3_away_batch10_adapter_9.c
    src/fight/vf3_away_batch110_adapter.c
    src/fight/vf3_away_batch110_adapter_0.c
    src/fight/vf3_away_batch110_adapter_1.c
    src/fight/vf3_away_batch110_adapter_2.c
    src/fight/vf3_away_batch111_adapter.c
    src/fight/vf3_away_batch111_adapter_0.c
    src/fight/vf3_away_batch111_adapter_1.c
    src/fight/vf3_away_batch111_adapter_2.c
    src/fight/vf3_away_batch111_adapter_3.c
    src/fight/vf3_away_batch111_adapter_4.c
    src/fight/vf3_away_batch112_adapter.c
    src/fight/vf3_away_batch112_adapter_0.c
    src/fight/vf3_away_batch112_adapter_1.c
    src/fight/vf3_away_batch113_adapter.c
    src/fight/vf3_away_batch113_adapter_0.c
    src/fight/vf3_away_batch113_adapter_1.c
    src/fight/vf3_away_batch113_adapter_2.c
    src/fight/vf3_away_batch113_adapter_3.c
    src/fight/vf3_away_batch113_adapter_4.c
    src/fight/vf3_away_batch114_adapter.c
    src/fight/vf3_away_batch114_adapter_0.c
    src/fight/vf3_away_batch114_adapter_1.c
    src/fight/vf3_away_batch114_adapter_2.c
    src/fight/vf3_away_batch114_adapter_3.c
    src/fight/vf3_away_batch114_adapter_4.c
    src/fight/vf3_away_batch114_adapter_5.c
    src/fight/vf3_away_batch114_adapter_6.c
    src/fight/vf3_away_batch114_adapter_7.c
    src/fight/vf3_away_batch114_adapter_8.c
    src/fight/vf3_away_batch115_adapter.c
    src/fight/vf3_away_batch115_adapter_0.c
    src/fight/vf3_away_batch115_adapter_1.c
    src/fight/vf3_away_batch115_adapter_10.c
    src/fight/vf3_away_batch115_adapter_11.c
    src/fight/vf3_away_batch115_adapter_12.c
    src/fight/vf3_away_batch115_adapter_13.c
    src/fight/vf3_away_batch115_adapter_14.c
    src/fight/vf3_away_batch115_adapter_15.c
    src/fight/vf3_away_batch115_adapter_16.c
    src/fight/vf3_away_batch115_adapter_17.c
    src/fight/vf3_away_batch115_adapter_18.c
    src/fight/vf3_away_batch115_adapter_19.c
    src/fight/vf3_away_batch115_adapter_2.c
    src/fight/vf3_away_batch115_adapter_3.c
    src/fight/vf3_away_batch115_adapter_4.c
    src/fight/vf3_away_batch115_adapter_5.c
    src/fight/vf3_away_batch115_adapter_6.c
    src/fight/vf3_away_batch115_adapter_7.c
    src/fight/vf3_away_batch115_adapter_8.c
    src/fight/vf3_away_batch115_adapter_9.c
    src/fight/vf3_away_batch116_adapter.c
    src/fight/vf3_away_batch116_adapter_0.c
    src/fight/vf3_away_batch116_adapter_1.c
    src/fight/vf3_away_batch116_adapter_10.c
    src/fight/vf3_away_batch116_adapter_11.c
    src/fight/vf3_away_batch116_adapter_12.c
    src/fight/vf3_away_batch116_adapter_13.c
    src/fight/vf3_away_batch116_adapter_14.c
    src/fight/vf3_away_batch116_adapter_15.c
    src/fight/vf3_away_batch116_adapter_16.c
    src/fight/vf3_away_batch116_adapter_17.c
    src/fight/vf3_away_batch116_adapter_18.c
    src/fight/vf3_away_batch116_adapter_19.c
    src/fight/vf3_away_batch116_adapter_2.c
    src/fight/vf3_away_batch116_adapter_20.c
    src/fight/vf3_away_batch116_adapter_21.c
    src/fight/vf3_away_batch116_adapter_22.c
    src/fight/vf3_away_batch116_adapter_23.c
    src/fight/vf3_away_batch116_adapter_24.c
    src/fight/vf3_away_batch116_adapter_25.c
    src/fight/vf3_away_batch116_adapter_26.c
    src/fight/vf3_away_batch116_adapter_27.c
    src/fight/vf3_away_batch116_adapter_28.c
    src/fight/vf3_away_batch116_adapter_29.c
    src/fight/vf3_away_batch116_adapter_3.c
    src/fight/vf3_away_batch116_adapter_30.c
    src/fight/vf3_away_batch116_adapter_31.c
    src/fight/vf3_away_batch116_adapter_32.c
    src/fight/vf3_away_batch116_adapter_4.c
    src/fight/vf3_away_batch116_adapter_5.c
    src/fight/vf3_away_batch116_adapter_6.c
    src/fight/vf3_away_batch116_adapter_7.c
    src/fight/vf3_away_batch116_adapter_8.c
    src/fight/vf3_away_batch116_adapter_9.c
    src/fight/vf3_away_batch117_adapter.c
    src/fight/vf3_away_batch117_adapter_0.c
    src/fight/vf3_away_batch117_adapter_1.c
    src/fight/vf3_away_batch117_adapter_10.c
    src/fight/vf3_away_batch117_adapter_11.c
    src/fight/vf3_away_batch117_adapter_12.c
    src/fight/vf3_away_batch117_adapter_13.c
    src/fight/vf3_away_batch117_adapter_14.c
    src/fight/vf3_away_batch117_adapter_15.c
    src/fight/vf3_away_batch117_adapter_16.c
    src/fight/vf3_away_batch117_adapter_17.c
    src/fight/vf3_away_batch117_adapter_18.c
    src/fight/vf3_away_batch117_adapter_19.c
    src/fight/vf3_away_batch117_adapter_2.c
    src/fight/vf3_away_batch117_adapter_20.c
    src/fight/vf3_away_batch117_adapter_21.c
    src/fight/vf3_away_batch117_adapter_22.c
    src/fight/vf3_away_batch117_adapter_23.c
    src/fight/vf3_away_batch117_adapter_24.c
    src/fight/vf3_away_batch117_adapter_25.c
    src/fight/vf3_away_batch117_adapter_26.c
    src/fight/vf3_away_batch117_adapter_27.c
    src/fight/vf3_away_batch117_adapter_28.c
    src/fight/vf3_away_batch117_adapter_29.c
    src/fight/vf3_away_batch117_adapter_3.c
    src/fight/vf3_away_batch117_adapter_30.c
    src/fight/vf3_away_batch117_adapter_31.c
    src/fight/vf3_away_batch117_adapter_32.c
    src/fight/vf3_away_batch117_adapter_33.c
    src/fight/vf3_away_batch117_adapter_34.c
    src/fight/vf3_away_batch117_adapter_35.c
    src/fight/vf3_away_batch117_adapter_36.c
    src/fight/vf3_away_batch117_adapter_4.c
    src/fight/vf3_away_batch117_adapter_5.c
    src/fight/vf3_away_batch117_adapter_6.c
    src/fight/vf3_away_batch117_adapter_7.c
    src/fight/vf3_away_batch117_adapter_8.c
    src/fight/vf3_away_batch117_adapter_9.c
    src/fight/vf3_away_batch118_adapter.c
    src/fight/vf3_away_batch118_adapter_0.c
    src/fight/vf3_away_batch118_adapter_1.c
    src/fight/vf3_away_batch118_adapter_10.c
    src/fight/vf3_away_batch118_adapter_11.c
    src/fight/vf3_away_batch118_adapter_12.c
    src/fight/vf3_away_batch118_adapter_13.c
    src/fight/vf3_away_batch118_adapter_14.c
    src/fight/vf3_away_batch118_adapter_15.c
    src/fight/vf3_away_batch118_adapter_16.c
    src/fight/vf3_away_batch118_adapter_17.c
    src/fight/vf3_away_batch118_adapter_18.c
    src/fight/vf3_away_batch118_adapter_19.c
    src/fight/vf3_away_batch118_adapter_2.c
    src/fight/vf3_away_batch118_adapter_20.c
    src/fight/vf3_away_batch118_adapter_21.c
    src/fight/vf3_away_batch118_adapter_22.c
    src/fight/vf3_away_batch118_adapter_23.c
    src/fight/vf3_away_batch118_adapter_24.c
    src/fight/vf3_away_batch118_adapter_25.c
    src/fight/vf3_away_batch118_adapter_26.c
    src/fight/vf3_away_batch118_adapter_27.c
    src/fight/vf3_away_batch118_adapter_3.c
    src/fight/vf3_away_batch118_adapter_4.c
    src/fight/vf3_away_batch118_adapter_5.c
    src/fight/vf3_away_batch118_adapter_6.c
    src/fight/vf3_away_batch118_adapter_7.c
    src/fight/vf3_away_batch118_adapter_8.c
    src/fight/vf3_away_batch118_adapter_9.c
    src/fight/vf3_away_batch119_adapter.c
    src/fight/vf3_away_batch119_adapter_0.c
    src/fight/vf3_away_batch119_adapter_1.c
    src/fight/vf3_away_batch119_adapter_2.c
    src/fight/vf3_away_batch119_adapter_3.c
    src/fight/vf3_away_batch119_adapter_4.c
    src/fight/vf3_away_batch119_adapter_5.c
    src/fight/vf3_away_batch119_adapter_6.c
    src/fight/vf3_away_batch119_adapter_7.c
    src/fight/vf3_away_batch11_adapter.c
    src/fight/vf3_away_batch11_adapter_0.c
    src/fight/vf3_away_batch11_adapter_1.c
    src/fight/vf3_away_batch11_adapter_10.c
    src/fight/vf3_away_batch11_adapter_11.c
    src/fight/vf3_away_batch11_adapter_12.c
    src/fight/vf3_away_batch11_adapter_13.c
    src/fight/vf3_away_batch11_adapter_14.c
    src/fight/vf3_away_batch11_adapter_15.c
    src/fight/vf3_away_batch11_adapter_16.c
    src/fight/vf3_away_batch11_adapter_17.c
    src/fight/vf3_away_batch11_adapter_18.c
    src/fight/vf3_away_batch11_adapter_19.c
    src/fight/vf3_away_batch11_adapter_2.c
    src/fight/vf3_away_batch11_adapter_20.c
    src/fight/vf3_away_batch11_adapter_21.c
    src/fight/vf3_away_batch11_adapter_22.c
    src/fight/vf3_away_batch11_adapter_23.c
    src/fight/vf3_away_batch11_adapter_24.c
    src/fight/vf3_away_batch11_adapter_25.c
    src/fight/vf3_away_batch11_adapter_26.c
    src/fight/vf3_away_batch11_adapter_27.c
    src/fight/vf3_away_batch11_adapter_28.c
    src/fight/vf3_away_batch11_adapter_29.c
    src/fight/vf3_away_batch11_adapter_3.c
    src/fight/vf3_away_batch11_adapter_30.c
    src/fight/vf3_away_batch11_adapter_31.c
    src/fight/vf3_away_batch11_adapter_32.c
    src/fight/vf3_away_batch11_adapter_33.c
    src/fight/vf3_away_batch11_adapter_34.c
    src/fight/vf3_away_batch11_adapter_35.c
    src/fight/vf3_away_batch11_adapter_36.c
    src/fight/vf3_away_batch11_adapter_37.c
    src/fight/vf3_away_batch11_adapter_38.c
    src/fight/vf3_away_batch11_adapter_39.c
    src/fight/vf3_away_batch11_adapter_4.c
    src/fight/vf3_away_batch11_adapter_40.c
    src/fight/vf3_away_batch11_adapter_41.c
    src/fight/vf3_away_batch11_adapter_42.c
    src/fight/vf3_away_batch11_adapter_43.c
    src/fight/vf3_away_batch11_adapter_44.c
    src/fight/vf3_away_batch11_adapter_45.c
    src/fight/vf3_away_batch11_adapter_46.c
    src/fight/vf3_away_batch11_adapter_47.c
    src/fight/vf3_away_batch11_adapter_48.c
    src/fight/vf3_away_batch11_adapter_49.c
    src/fight/vf3_away_batch11_adapter_5.c
    src/fight/vf3_away_batch11_adapter_50.c
    src/fight/vf3_away_batch11_adapter_51.c
    src/fight/vf3_away_batch11_adapter_52.c
    src/fight/vf3_away_batch11_adapter_53.c
    src/fight/vf3_away_batch11_adapter_54.c
    src/fight/vf3_away_batch11_adapter_55.c
    src/fight/vf3_away_batch11_adapter_56.c
    src/fight/vf3_away_batch11_adapter_57.c
    src/fight/vf3_away_batch11_adapter_58.c
    src/fight/vf3_away_batch11_adapter_59.c
    src/fight/vf3_away_batch11_adapter_6.c
    src/fight/vf3_away_batch11_adapter_60.c
    src/fight/vf3_away_batch11_adapter_61.c
    src/fight/vf3_away_batch11_adapter_62.c
    src/fight/vf3_away_batch11_adapter_7.c
    src/fight/vf3_away_batch11_adapter_8.c
    src/fight/vf3_away_batch11_adapter_9.c
    src/fight/vf3_away_batch120_adapter.c
    src/fight/vf3_away_batch120_adapter_0.c
    src/fight/vf3_away_batch120_adapter_1.c
    src/fight/vf3_away_batch120_adapter_10.c
    src/fight/vf3_away_batch120_adapter_11.c
    src/fight/vf3_away_batch120_adapter_12.c
    src/fight/vf3_away_batch120_adapter_13.c
    src/fight/vf3_away_batch120_adapter_14.c
    src/fight/vf3_away_batch120_adapter_15.c
    src/fight/vf3_away_batch120_adapter_16.c
    src/fight/vf3_away_batch120_adapter_17.c
    src/fight/vf3_away_batch120_adapter_18.c
    src/fight/vf3_away_batch120_adapter_19.c
    src/fight/vf3_away_batch120_adapter_2.c
    src/fight/vf3_away_batch120_adapter_20.c
    src/fight/vf3_away_batch120_adapter_21.c
    src/fight/vf3_away_batch120_adapter_22.c
    src/fight/vf3_away_batch120_adapter_23.c
    src/fight/vf3_away_batch120_adapter_24.c
    src/fight/vf3_away_batch120_adapter_25.c
    src/fight/vf3_away_batch120_adapter_26.c
    src/fight/vf3_away_batch120_adapter_27.c
    src/fight/vf3_away_batch120_adapter_28.c
    src/fight/vf3_away_batch120_adapter_29.c
    src/fight/vf3_away_batch120_adapter_3.c
    src/fight/vf3_away_batch120_adapter_30.c
    src/fight/vf3_away_batch120_adapter_31.c
    src/fight/vf3_away_batch120_adapter_32.c
    src/fight/vf3_away_batch120_adapter_33.c
    src/fight/vf3_away_batch120_adapter_34.c
    src/fight/vf3_away_batch120_adapter_35.c
    src/fight/vf3_away_batch120_adapter_4.c
    src/fight/vf3_away_batch120_adapter_5.c
    src/fight/vf3_away_batch120_adapter_6.c
    src/fight/vf3_away_batch120_adapter_7.c
    src/fight/vf3_away_batch120_adapter_8.c
    src/fight/vf3_away_batch120_adapter_9.c
    src/fight/vf3_away_batch121_adapter.c
    src/fight/vf3_away_batch121_adapter_0.c
    src/fight/vf3_away_batch121_adapter_1.c
    src/fight/vf3_away_batch121_adapter_10.c
    src/fight/vf3_away_batch121_adapter_11.c
    src/fight/vf3_away_batch121_adapter_12.c
    src/fight/vf3_away_batch121_adapter_13.c
    src/fight/vf3_away_batch121_adapter_14.c
    src/fight/vf3_away_batch121_adapter_15.c
    src/fight/vf3_away_batch121_adapter_16.c
    src/fight/vf3_away_batch121_adapter_17.c
    src/fight/vf3_away_batch121_adapter_18.c
    src/fight/vf3_away_batch121_adapter_19.c
    src/fight/vf3_away_batch121_adapter_2.c
    src/fight/vf3_away_batch121_adapter_20.c
    src/fight/vf3_away_batch121_adapter_21.c
    src/fight/vf3_away_batch121_adapter_22.c
    src/fight/vf3_away_batch121_adapter_3.c
    src/fight/vf3_away_batch121_adapter_4.c
    src/fight/vf3_away_batch121_adapter_5.c
    src/fight/vf3_away_batch121_adapter_6.c
    src/fight/vf3_away_batch121_adapter_7.c
    src/fight/vf3_away_batch121_adapter_8.c
    src/fight/vf3_away_batch121_adapter_9.c
    src/fight/vf3_away_batch122_adapter.c
    src/fight/vf3_away_batch122_adapter_0.c
    src/fight/vf3_away_batch122_adapter_1.c
    src/fight/vf3_away_batch122_adapter_2.c
    src/fight/vf3_away_batch122_adapter_3.c
    src/fight/vf3_away_batch122_adapter_4.c
    src/fight/vf3_away_batch123_adapter.c
    src/fight/vf3_away_batch123_adapter_0.c
    src/fight/vf3_away_batch123_adapter_1.c
    src/fight/vf3_away_batch124_adapter.c
    src/fight/vf3_away_batch124_adapter_0.c
    src/fight/vf3_away_batch124_adapter_1.c
    src/fight/vf3_away_batch124_adapter_2.c
    src/fight/vf3_away_batch124_adapter_3.c
    src/fight/vf3_away_batch124_adapter_4.c
    src/fight/vf3_away_batch124_adapter_5.c
    src/fight/vf3_away_batch124_adapter_6.c
    src/fight/vf3_away_batch124_adapter_7.c
    src/fight/vf3_away_batch124_adapter_8.c
    src/fight/vf3_away_batch125_adapter.c
    src/fight/vf3_away_batch125_adapter_0.c
    src/fight/vf3_away_batch125_adapter_1.c
    src/fight/vf3_away_batch126_adapter.c
    src/fight/vf3_away_batch126_adapter_0.c
    src/fight/vf3_away_batch126_adapter_1.c
    src/fight/vf3_away_batch126_adapter_2.c
    src/fight/vf3_away_batch126_adapter_3.c
    src/fight/vf3_away_batch126_adapter_4.c
    src/fight/vf3_away_batch126_adapter_5.c
    src/fight/vf3_away_batch127_adapter.c
    src/fight/vf3_away_batch127_adapter_0.c
    src/fight/vf3_away_batch127_adapter_1.c
    src/fight/vf3_away_batch127_adapter_10.c
    src/fight/vf3_away_batch127_adapter_11.c
    src/fight/vf3_away_batch127_adapter_2.c
    src/fight/vf3_away_batch127_adapter_3.c
    src/fight/vf3_away_batch127_adapter_4.c
    src/fight/vf3_away_batch127_adapter_5.c
    src/fight/vf3_away_batch127_adapter_6.c
    src/fight/vf3_away_batch127_adapter_7.c
    src/fight/vf3_away_batch127_adapter_8.c
    src/fight/vf3_away_batch127_adapter_9.c
    src/fight/vf3_away_batch128_adapter.c
    src/fight/vf3_away_batch128_adapter_0.c
    src/fight/vf3_away_batch128_adapter_1.c
    src/fight/vf3_away_batch128_adapter_2.c
    src/fight/vf3_away_batch128_adapter_3.c
    src/fight/vf3_away_batch128_adapter_4.c
    src/fight/vf3_away_batch129_adapter.c
    src/fight/vf3_away_batch129_adapter_0.c
    src/fight/vf3_away_batch129_adapter_1.c
    src/fight/vf3_away_batch129_adapter_2.c
    src/fight/vf3_away_batch129_adapter_3.c
    src/fight/vf3_away_batch129_adapter_4.c
    src/fight/vf3_away_batch129_adapter_5.c
    src/fight/vf3_away_batch129_adapter_6.c
    src/fight/vf3_away_batch129_adapter_7.c
    src/fight/vf3_away_batch129_adapter_8.c
    src/fight/vf3_away_batch12_adapter.c
    src/fight/vf3_away_batch12_adapter_0.c
    src/fight/vf3_away_batch12_adapter_1.c
    src/fight/vf3_away_batch12_adapter_10.c
    src/fight/vf3_away_batch12_adapter_11.c
    src/fight/vf3_away_batch12_adapter_12.c
    src/fight/vf3_away_batch12_adapter_13.c
    src/fight/vf3_away_batch12_adapter_14.c
    src/fight/vf3_away_batch12_adapter_15.c
    src/fight/vf3_away_batch12_adapter_16.c
    src/fight/vf3_away_batch12_adapter_17.c
    src/fight/vf3_away_batch12_adapter_18.c
    src/fight/vf3_away_batch12_adapter_19.c
    src/fight/vf3_away_batch12_adapter_2.c
    src/fight/vf3_away_batch12_adapter_20.c
    src/fight/vf3_away_batch12_adapter_21.c
    src/fight/vf3_away_batch12_adapter_3.c
    src/fight/vf3_away_batch12_adapter_4.c
    src/fight/vf3_away_batch12_adapter_5.c
    src/fight/vf3_away_batch12_adapter_6.c
    src/fight/vf3_away_batch12_adapter_7.c
    src/fight/vf3_away_batch12_adapter_8.c
    src/fight/vf3_away_batch12_adapter_9.c
    src/fight/vf3_away_batch130_adapter.c
    src/fight/vf3_away_batch130_adapter_0.c
    src/fight/vf3_away_batch130_adapter_1.c
    src/fight/vf3_away_batch130_adapter_2.c
    src/fight/vf3_away_batch130_adapter_3.c
    src/fight/vf3_away_batch130_adapter_4.c
    src/fight/vf3_away_batch130_adapter_5.c
    src/fight/vf3_away_batch130_adapter_6.c
    src/fight/vf3_away_batch130_adapter_7.c
    src/fight/vf3_away_batch130_adapter_8.c
    src/fight/vf3_away_batch130_adapter_9.c
    src/fight/vf3_away_batch131_adapter.c
    src/fight/vf3_away_batch131_adapter_0.c
    src/fight/vf3_away_batch131_adapter_1.c
    src/fight/vf3_away_batch131_adapter_2.c
    src/fight/vf3_away_batch132_adapter.c
    src/fight/vf3_away_batch132_adapter_0.c
    src/fight/vf3_away_batch132_adapter_1.c
    src/fight/vf3_away_batch132_adapter_2.c
    src/fight/vf3_away_batch133_adapter.c
    src/fight/vf3_away_batch133_adapter_0.c
    src/fight/vf3_away_batch133_adapter_1.c
    src/fight/vf3_away_batch133_adapter_10.c
    src/fight/vf3_away_batch133_adapter_11.c
    src/fight/vf3_away_batch133_adapter_12.c
    src/fight/vf3_away_batch133_adapter_13.c
    src/fight/vf3_away_batch133_adapter_14.c
    src/fight/vf3_away_batch133_adapter_15.c
    src/fight/vf3_away_batch133_adapter_16.c
    src/fight/vf3_away_batch133_adapter_17.c
    src/fight/vf3_away_batch133_adapter_18.c
    src/fight/vf3_away_batch133_adapter_2.c
    src/fight/vf3_away_batch133_adapter_3.c
    src/fight/vf3_away_batch133_adapter_4.c
    src/fight/vf3_away_batch133_adapter_5.c
    src/fight/vf3_away_batch133_adapter_6.c
    src/fight/vf3_away_batch133_adapter_7.c
    src/fight/vf3_away_batch133_adapter_8.c
    src/fight/vf3_away_batch133_adapter_9.c
    src/fight/vf3_away_batch134_adapter.c
    src/fight/vf3_away_batch134_adapter_0.c
    src/fight/vf3_away_batch134_adapter_1.c
    src/fight/vf3_away_batch134_adapter_10.c
    src/fight/vf3_away_batch134_adapter_11.c
    src/fight/vf3_away_batch134_adapter_12.c
    src/fight/vf3_away_batch134_adapter_13.c
    src/fight/vf3_away_batch134_adapter_14.c
    src/fight/vf3_away_batch134_adapter_15.c
    src/fight/vf3_away_batch134_adapter_16.c
    src/fight/vf3_away_batch134_adapter_17.c
    src/fight/vf3_away_batch134_adapter_18.c
    src/fight/vf3_away_batch134_adapter_19.c
    src/fight/vf3_away_batch134_adapter_2.c
    src/fight/vf3_away_batch134_adapter_20.c
    src/fight/vf3_away_batch134_adapter_21.c
    src/fight/vf3_away_batch134_adapter_22.c
    src/fight/vf3_away_batch134_adapter_23.c
    src/fight/vf3_away_batch134_adapter_24.c
    src/fight/vf3_away_batch134_adapter_25.c
    src/fight/vf3_away_batch134_adapter_26.c
    src/fight/vf3_away_batch134_adapter_27.c
    src/fight/vf3_away_batch134_adapter_3.c
    src/fight/vf3_away_batch134_adapter_4.c
    src/fight/vf3_away_batch134_adapter_5.c
    src/fight/vf3_away_batch134_adapter_6.c
    src/fight/vf3_away_batch134_adapter_7.c
    src/fight/vf3_away_batch134_adapter_8.c
    src/fight/vf3_away_batch134_adapter_9.c
    src/fight/vf3_away_batch135_adapter.c
    src/fight/vf3_away_batch135_adapter_0.c
    src/fight/vf3_away_batch135_adapter_1.c
    src/fight/vf3_away_batch135_adapter_2.c
    src/fight/vf3_away_batch135_adapter_3.c
    src/fight/vf3_away_batch135_adapter_4.c
    src/fight/vf3_away_batch135_adapter_5.c
    src/fight/vf3_away_batch135_adapter_6.c
    src/fight/vf3_away_batch135_adapter_7.c
    src/fight/vf3_away_batch136_adapter.c
    src/fight/vf3_away_batch136_adapter_0.c
    src/fight/vf3_away_batch136_adapter_1.c
    src/fight/vf3_away_batch136_adapter_2.c
    src/fight/vf3_away_batch136_adapter_3.c
    src/fight/vf3_away_batch137_adapter.c
    src/fight/vf3_away_batch137_adapter_0.c
    src/fight/vf3_away_batch137_adapter_1.c
    src/fight/vf3_away_batch137_adapter_2.c
    src/fight/vf3_away_batch137_adapter_3.c
    src/fight/vf3_away_batch137_adapter_4.c
    src/fight/vf3_away_batch137_adapter_5.c
    src/fight/vf3_away_batch138_adapter.c
    src/fight/vf3_away_batch138_adapter_0.c
    src/fight/vf3_away_batch138_adapter_1.c
    src/fight/vf3_away_batch138_adapter_2.c
    src/fight/vf3_away_batch138_adapter_3.c
    src/fight/vf3_away_batch138_adapter_4.c
    src/fight/vf3_away_batch138_adapter_5.c
    src/fight/vf3_away_batch138_adapter_6.c
    src/fight/vf3_away_batch138_adapter_7.c
    src/fight/vf3_away_batch138_adapter_8.c
    src/fight/vf3_away_batch139_adapter.c
    src/fight/vf3_away_batch139_adapter_0.c
    src/fight/vf3_away_batch139_adapter_1.c
    src/fight/vf3_away_batch139_adapter_2.c
    src/fight/vf3_away_batch139_adapter_3.c
    src/fight/vf3_away_batch139_adapter_4.c
    src/fight/vf3_away_batch139_adapter_5.c
    src/fight/vf3_away_batch139_adapter_6.c
    src/fight/vf3_away_batch139_adapter_7.c
    src/fight/vf3_away_batch139_adapter_8.c
    src/fight/vf3_away_batch139_adapter_9.c
    src/fight/vf3_away_batch13_adapter.c
    src/fight/vf3_away_batch13_adapter_0.c
    src/fight/vf3_away_batch13_adapter_1.c
    src/fight/vf3_away_batch13_adapter_10.c
    src/fight/vf3_away_batch13_adapter_11.c
    src/fight/vf3_away_batch13_adapter_12.c
    src/fight/vf3_away_batch13_adapter_13.c
    src/fight/vf3_away_batch13_adapter_14.c
    src/fight/vf3_away_batch13_adapter_15.c
    src/fight/vf3_away_batch13_adapter_16.c
    src/fight/vf3_away_batch13_adapter_17.c
    src/fight/vf3_away_batch13_adapter_18.c
    src/fight/vf3_away_batch13_adapter_19.c
    src/fight/vf3_away_batch13_adapter_2.c
    src/fight/vf3_away_batch13_adapter_20.c
    src/fight/vf3_away_batch13_adapter_3.c
    src/fight/vf3_away_batch13_adapter_4.c
    src/fight/vf3_away_batch13_adapter_5.c
    src/fight/vf3_away_batch13_adapter_6.c
    src/fight/vf3_away_batch13_adapter_7.c
    src/fight/vf3_away_batch13_adapter_8.c
    src/fight/vf3_away_batch13_adapter_9.c
    src/fight/vf3_away_batch140_adapter.c
    src/fight/vf3_away_batch140_adapter_0.c
    src/fight/vf3_away_batch140_adapter_1.c
    src/fight/vf3_away_batch140_adapter_2.c
    src/fight/vf3_away_batch140_adapter_3.c
    src/fight/vf3_away_batch140_adapter_4.c
    src/fight/vf3_away_batch140_adapter_5.c
    src/fight/vf3_away_batch140_adapter_6.c
    src/fight/vf3_away_batch140_adapter_7.c
    src/fight/vf3_away_batch141_adapter.c
    src/fight/vf3_away_batch141_adapter_0.c
    src/fight/vf3_away_batch141_adapter_1.c
    src/fight/vf3_away_batch141_adapter_2.c
    src/fight/vf3_away_batch141_adapter_3.c
    src/fight/vf3_away_batch142_adapter.c
    src/fight/vf3_away_batch142_adapter_0.c
    src/fight/vf3_away_batch142_adapter_1.c
    src/fight/vf3_away_batch142_adapter_2.c
    src/fight/vf3_away_batch143_adapter.c
    src/fight/vf3_away_batch143_adapter_0.c
    src/fight/vf3_away_batch143_adapter_1.c
    src/fight/vf3_away_batch144_adapter.c
    src/fight/vf3_away_batch144_adapter_0.c
    src/fight/vf3_away_batch144_adapter_1.c
    src/fight/vf3_away_batch145_adapter.c
    src/fight/vf3_away_batch145_adapter_0.c
    src/fight/vf3_away_batch145_adapter_1.c
    src/fight/vf3_away_batch145_adapter_2.c
    src/fight/vf3_away_batch145_adapter_3.c
    src/fight/vf3_away_batch146_adapter.c
    src/fight/vf3_away_batch146_adapter_0.c
    src/fight/vf3_away_batch146_adapter_1.c
    src/fight/vf3_away_batch147_adapter.c
    src/fight/vf3_away_batch147_adapter_0.c
    src/fight/vf3_away_batch147_adapter_1.c
    src/fight/vf3_away_batch147_adapter_2.c
    src/fight/vf3_away_batch148_adapter.c
    src/fight/vf3_away_batch148_adapter_0.c
    src/fight/vf3_away_batch148_adapter_1.c
    src/fight/vf3_away_batch148_adapter_2.c
    src/fight/vf3_away_batch148_adapter_3.c
    src/fight/vf3_away_batch148_adapter_4.c
    src/fight/vf3_away_batch148_adapter_5.c
    src/fight/vf3_away_batch148_adapter_6.c
    src/fight/vf3_away_batch148_adapter_7.c
    src/fight/vf3_away_batch149_adapter.c
    src/fight/vf3_away_batch149_adapter_0.c
    src/fight/vf3_away_batch149_adapter_1.c
    src/fight/vf3_away_batch149_adapter_2.c
    src/fight/vf3_away_batch14_adapter.c
    src/fight/vf3_away_batch14_adapter_0.c
    src/fight/vf3_away_batch14_adapter_1.c
    src/fight/vf3_away_batch14_adapter_10.c
    src/fight/vf3_away_batch14_adapter_11.c
    src/fight/vf3_away_batch14_adapter_12.c
    src/fight/vf3_away_batch14_adapter_13.c
    src/fight/vf3_away_batch14_adapter_14.c
    src/fight/vf3_away_batch14_adapter_15.c
    src/fight/vf3_away_batch14_adapter_16.c
    src/fight/vf3_away_batch14_adapter_17.c
    src/fight/vf3_away_batch14_adapter_18.c
    src/fight/vf3_away_batch14_adapter_19.c
    src/fight/vf3_away_batch14_adapter_2.c
    src/fight/vf3_away_batch14_adapter_20.c
    src/fight/vf3_away_batch14_adapter_21.c
    src/fight/vf3_away_batch14_adapter_22.c
    src/fight/vf3_away_batch14_adapter_23.c
    src/fight/vf3_away_batch14_adapter_24.c
    src/fight/vf3_away_batch14_adapter_25.c
    src/fight/vf3_away_batch14_adapter_26.c
    src/fight/vf3_away_batch14_adapter_3.c
    src/fight/vf3_away_batch14_adapter_4.c
    src/fight/vf3_away_batch14_adapter_5.c
    src/fight/vf3_away_batch14_adapter_6.c
    src/fight/vf3_away_batch14_adapter_7.c
    src/fight/vf3_away_batch14_adapter_8.c
    src/fight/vf3_away_batch14_adapter_9.c
    src/fight/vf3_away_batch150_adapter.c
    src/fight/vf3_away_batch150_adapter_0.c
    src/fight/vf3_away_batch150_adapter_1.c
    src/fight/vf3_away_batch150_adapter_2.c
    src/fight/vf3_away_batch151_adapter.c
    src/fight/vf3_away_batch151_adapter_0.c
    src/fight/vf3_away_batch151_adapter_1.c
    src/fight/vf3_away_batch151_adapter_2.c
    src/fight/vf3_away_batch152_adapter.c
    src/fight/vf3_away_batch152_adapter_0.c
    src/fight/vf3_away_batch152_adapter_1.c
    src/fight/vf3_away_batch152_adapter_2.c
    src/fight/vf3_away_batch153_adapter.c
    src/fight/vf3_away_batch153_adapter_0.c
    src/fight/vf3_away_batch153_adapter_1.c
    src/fight/vf3_away_batch153_adapter_2.c
    src/fight/vf3_away_batch154_adapter.c
    src/fight/vf3_away_batch154_adapter_0.c
    src/fight/vf3_away_batch154_adapter_1.c
    src/fight/vf3_away_batch154_adapter_2.c
    src/fight/vf3_away_batch155_adapter.c
    src/fight/vf3_away_batch155_adapter_0.c
    src/fight/vf3_away_batch155_adapter_1.c
    src/fight/vf3_away_batch155_adapter_2.c
    src/fight/vf3_away_batch156_adapter.c
    src/fight/vf3_away_batch156_adapter_0.c
    src/fight/vf3_away_batch156_adapter_1.c
    src/fight/vf3_away_batch156_adapter_2.c
    src/fight/vf3_away_batch157_adapter.c
    src/fight/vf3_away_batch157_adapter_0.c
    src/fight/vf3_away_batch157_adapter_1.c
    src/fight/vf3_away_batch157_adapter_2.c
    src/fight/vf3_away_batch158_adapter.c
    src/fight/vf3_away_batch158_adapter_0.c
    src/fight/vf3_away_batch158_adapter_1.c
    src/fight/vf3_away_batch158_adapter_2.c
    src/fight/vf3_away_batch158_adapter_3.c
    src/fight/vf3_away_batch158_adapter_4.c
    src/fight/vf3_away_batch158_adapter_5.c
    src/fight/vf3_away_batch158_adapter_6.c
    src/fight/vf3_away_batch158_adapter_7.c
    src/fight/vf3_away_batch158_adapter_8.c
    src/fight/vf3_away_batch158_adapter_9.c
    src/fight/vf3_away_batch159_adapter.c
    src/fight/vf3_away_batch159_adapter_0.c
    src/fight/vf3_away_batch159_adapter_1.c
    src/fight/vf3_away_batch159_adapter_2.c
    src/fight/vf3_away_batch159_adapter_3.c
    src/fight/vf3_away_batch159_adapter_4.c
    src/fight/vf3_away_batch159_adapter_5.c
    src/fight/vf3_away_batch15_adapter.c
    src/fight/vf3_away_batch15_adapter_0.c
    src/fight/vf3_away_batch15_adapter_1.c
    src/fight/vf3_away_batch15_adapter_10.c
    src/fight/vf3_away_batch15_adapter_11.c
    src/fight/vf3_away_batch15_adapter_12.c
    src/fight/vf3_away_batch15_adapter_2.c
    src/fight/vf3_away_batch15_adapter_3.c
    src/fight/vf3_away_batch15_adapter_4.c
    src/fight/vf3_away_batch15_adapter_5.c
    src/fight/vf3_away_batch15_adapter_6.c
    src/fight/vf3_away_batch15_adapter_7.c
    src/fight/vf3_away_batch15_adapter_8.c
    src/fight/vf3_away_batch15_adapter_9.c
    src/fight/vf3_away_batch160_adapter.c
    src/fight/vf3_away_batch160_adapter_0.c
    src/fight/vf3_away_batch160_adapter_1.c
    src/fight/vf3_away_batch161_adapter.c
    src/fight/vf3_away_batch161_adapter_0.c
    src/fight/vf3_away_batch161_adapter_1.c
    src/fight/vf3_away_batch161_adapter_2.c
    src/fight/vf3_away_batch161_adapter_3.c
    src/fight/vf3_away_batch162_adapter.c
    src/fight/vf3_away_batch162_adapter_0.c
    src/fight/vf3_away_batch162_adapter_1.c
    src/fight/vf3_away_batch162_adapter_2.c
    src/fight/vf3_away_batch162_adapter_3.c
    src/fight/vf3_away_batch163_adapter.c
    src/fight/vf3_away_batch163_adapter_0.c
    src/fight/vf3_away_batch163_adapter_1.c
    src/fight/vf3_away_batch163_adapter_10.c
    src/fight/vf3_away_batch163_adapter_11.c
    src/fight/vf3_away_batch163_adapter_12.c
    src/fight/vf3_away_batch163_adapter_2.c
    src/fight/vf3_away_batch163_adapter_3.c
    src/fight/vf3_away_batch163_adapter_4.c
    src/fight/vf3_away_batch163_adapter_5.c
    src/fight/vf3_away_batch163_adapter_6.c
    src/fight/vf3_away_batch163_adapter_7.c
    src/fight/vf3_away_batch163_adapter_8.c
    src/fight/vf3_away_batch163_adapter_9.c
    src/fight/vf3_away_batch164_adapter.c
    src/fight/vf3_away_batch164_adapter_0.c
    src/fight/vf3_away_batch164_adapter_1.c
    src/fight/vf3_away_batch164_adapter_2.c
    src/fight/vf3_away_batch164_adapter_3.c
    src/fight/vf3_away_batch164_adapter_4.c
    src/fight/vf3_away_batch165_adapter.c
    src/fight/vf3_away_batch165_adapter_0.c
    src/fight/vf3_away_batch165_adapter_1.c
    src/fight/vf3_away_batch165_adapter_2.c
    src/fight/vf3_away_batch165_adapter_3.c
    src/fight/vf3_away_batch165_adapter_4.c
    src/fight/vf3_away_batch165_adapter_5.c
    src/fight/vf3_away_batch166_adapter.c
    src/fight/vf3_away_batch166_adapter_0.c
    src/fight/vf3_away_batch166_adapter_1.c
    src/fight/vf3_away_batch166_adapter_10.c
    src/fight/vf3_away_batch166_adapter_11.c
    src/fight/vf3_away_batch166_adapter_2.c
    src/fight/vf3_away_batch166_adapter_3.c
    src/fight/vf3_away_batch166_adapter_4.c
    src/fight/vf3_away_batch166_adapter_5.c
    src/fight/vf3_away_batch166_adapter_6.c
    src/fight/vf3_away_batch166_adapter_7.c
    src/fight/vf3_away_batch166_adapter_8.c
    src/fight/vf3_away_batch166_adapter_9.c
    src/fight/vf3_away_batch167_adapter.c
    src/fight/vf3_away_batch167_adapter_0.c
    src/fight/vf3_away_batch167_adapter_1.c
    src/fight/vf3_away_batch167_adapter_10.c
    src/fight/vf3_away_batch167_adapter_11.c
    src/fight/vf3_away_batch167_adapter_12.c
    src/fight/vf3_away_batch167_adapter_13.c
    src/fight/vf3_away_batch167_adapter_14.c
    src/fight/vf3_away_batch167_adapter_15.c
    src/fight/vf3_away_batch167_adapter_16.c
    src/fight/vf3_away_batch167_adapter_17.c
    src/fight/vf3_away_batch167_adapter_18.c
    src/fight/vf3_away_batch167_adapter_19.c
    src/fight/vf3_away_batch167_adapter_2.c
    src/fight/vf3_away_batch167_adapter_20.c
    src/fight/vf3_away_batch167_adapter_21.c
    src/fight/vf3_away_batch167_adapter_22.c
    src/fight/vf3_away_batch167_adapter_23.c
    src/fight/vf3_away_batch167_adapter_24.c
    src/fight/vf3_away_batch167_adapter_25.c
    src/fight/vf3_away_batch167_adapter_26.c
    src/fight/vf3_away_batch167_adapter_27.c
    src/fight/vf3_away_batch167_adapter_28.c
    src/fight/vf3_away_batch167_adapter_29.c
    src/fight/vf3_away_batch167_adapter_3.c
    src/fight/vf3_away_batch167_adapter_30.c
    src/fight/vf3_away_batch167_adapter_31.c
    src/fight/vf3_away_batch167_adapter_4.c
    src/fight/vf3_away_batch167_adapter_5.c
    src/fight/vf3_away_batch167_adapter_6.c
    src/fight/vf3_away_batch167_adapter_7.c
    src/fight/vf3_away_batch167_adapter_8.c
    src/fight/vf3_away_batch167_adapter_9.c
    src/fight/vf3_away_batch168_adapter.c
    src/fight/vf3_away_batch168_adapter_0.c
    src/fight/vf3_away_batch168_adapter_1.c
    src/fight/vf3_away_batch168_adapter_2.c
    src/fight/vf3_away_batch168_adapter_3.c
    src/fight/vf3_away_batch168_adapter_4.c
    src/fight/vf3_away_batch168_adapter_5.c
    src/fight/vf3_away_batch168_adapter_6.c
    src/fight/vf3_away_batch169_adapter.c
    src/fight/vf3_away_batch169_adapter_0.c
    src/fight/vf3_away_batch16_adapter.c
    src/fight/vf3_away_batch16_adapter_0.c
    src/fight/vf3_away_batch16_adapter_1.c
    src/fight/vf3_away_batch16_adapter_10.c
    src/fight/vf3_away_batch16_adapter_11.c
    src/fight/vf3_away_batch16_adapter_12.c
    src/fight/vf3_away_batch16_adapter_13.c
    src/fight/vf3_away_batch16_adapter_14.c
    src/fight/vf3_away_batch16_adapter_15.c
    src/fight/vf3_away_batch16_adapter_16.c
    src/fight/vf3_away_batch16_adapter_17.c
    src/fight/vf3_away_batch16_adapter_18.c
    src/fight/vf3_away_batch16_adapter_19.c
    src/fight/vf3_away_batch16_adapter_2.c
    src/fight/vf3_away_batch16_adapter_20.c
    src/fight/vf3_away_batch16_adapter_21.c
    src/fight/vf3_away_batch16_adapter_22.c
    src/fight/vf3_away_batch16_adapter_23.c
    src/fight/vf3_away_batch16_adapter_3.c
    src/fight/vf3_away_batch16_adapter_4.c
    src/fight/vf3_away_batch16_adapter_5.c
    src/fight/vf3_away_batch16_adapter_6.c
    src/fight/vf3_away_batch16_adapter_7.c
    src/fight/vf3_away_batch16_adapter_8.c
    src/fight/vf3_away_batch16_adapter_9.c
    src/fight/vf3_away_batch170_adapter.c
    src/fight/vf3_away_batch170_adapter_0.c
    src/fight/vf3_away_batch170_adapter_1.c
    src/fight/vf3_away_batch170_adapter_2.c
    src/fight/vf3_away_batch171_adapter.c
    src/fight/vf3_away_batch171_adapter_0.c
    src/fight/vf3_away_batch171_adapter_1.c
    src/fight/vf3_away_batch172_adapter.c
    src/fight/vf3_away_batch172_adapter_0.c
    src/fight/vf3_away_batch172_adapter_1.c
    src/fight/vf3_away_batch172_adapter_2.c
    src/fight/vf3_away_batch172_adapter_3.c
    src/fight/vf3_away_batch173_adapter.c
    src/fight/vf3_away_batch173_adapter_0.c
    src/fight/vf3_away_batch174_adapter.c
    src/fight/vf3_away_batch174_adapter_0.c
    src/fight/vf3_away_batch174_adapter_1.c
    src/fight/vf3_away_batch174_adapter_10.c
    src/fight/vf3_away_batch174_adapter_11.c
    src/fight/vf3_away_batch174_adapter_12.c
    src/fight/vf3_away_batch174_adapter_13.c
    src/fight/vf3_away_batch174_adapter_14.c
    src/fight/vf3_away_batch174_adapter_15.c
    src/fight/vf3_away_batch174_adapter_16.c
    src/fight/vf3_away_batch174_adapter_17.c
    src/fight/vf3_away_batch174_adapter_18.c
    src/fight/vf3_away_batch174_adapter_19.c
    src/fight/vf3_away_batch174_adapter_2.c
    src/fight/vf3_away_batch174_adapter_20.c
    src/fight/vf3_away_batch174_adapter_21.c
    src/fight/vf3_away_batch174_adapter_22.c
    src/fight/vf3_away_batch174_adapter_23.c
    src/fight/vf3_away_batch174_adapter_24.c
    src/fight/vf3_away_batch174_adapter_25.c
    src/fight/vf3_away_batch174_adapter_26.c
    src/fight/vf3_away_batch174_adapter_27.c
    src/fight/vf3_away_batch174_adapter_3.c
    src/fight/vf3_away_batch174_adapter_4.c
    src/fight/vf3_away_batch174_adapter_5.c
    src/fight/vf3_away_batch174_adapter_6.c
    src/fight/vf3_away_batch174_adapter_7.c
    src/fight/vf3_away_batch174_adapter_8.c
    src/fight/vf3_away_batch174_adapter_9.c
    src/fight/vf3_away_batch175_adapter.c
    src/fight/vf3_away_batch175_adapter_0.c
    src/fight/vf3_away_batch175_adapter_1.c
    src/fight/vf3_away_batch175_adapter_10.c
    src/fight/vf3_away_batch175_adapter_11.c
    src/fight/vf3_away_batch175_adapter_12.c
    src/fight/vf3_away_batch175_adapter_13.c
    src/fight/vf3_away_batch175_adapter_14.c
    src/fight/vf3_away_batch175_adapter_15.c
    src/fight/vf3_away_batch175_adapter_16.c
    src/fight/vf3_away_batch175_adapter_17.c
    src/fight/vf3_away_batch175_adapter_18.c
    src/fight/vf3_away_batch175_adapter_19.c
    src/fight/vf3_away_batch175_adapter_2.c
    src/fight/vf3_away_batch175_adapter_20.c
    src/fight/vf3_away_batch175_adapter_21.c
    src/fight/vf3_away_batch175_adapter_22.c
    src/fight/vf3_away_batch175_adapter_23.c
    src/fight/vf3_away_batch175_adapter_24.c
    src/fight/vf3_away_batch175_adapter_25.c
    src/fight/vf3_away_batch175_adapter_26.c
    src/fight/vf3_away_batch175_adapter_27.c
    src/fight/vf3_away_batch175_adapter_28.c
    src/fight/vf3_away_batch175_adapter_29.c
    src/fight/vf3_away_batch175_adapter_3.c
    src/fight/vf3_away_batch175_adapter_30.c
    src/fight/vf3_away_batch175_adapter_31.c
    src/fight/vf3_away_batch175_adapter_32.c
    src/fight/vf3_away_batch175_adapter_33.c
    src/fight/vf3_away_batch175_adapter_34.c
    src/fight/vf3_away_batch175_adapter_35.c
    src/fight/vf3_away_batch175_adapter_36.c
    src/fight/vf3_away_batch175_adapter_4.c
    src/fight/vf3_away_batch175_adapter_5.c
    src/fight/vf3_away_batch175_adapter_6.c
    src/fight/vf3_away_batch175_adapter_7.c
    src/fight/vf3_away_batch175_adapter_8.c
    src/fight/vf3_away_batch175_adapter_9.c
    src/fight/vf3_away_batch176_adapter.c
    src/fight/vf3_away_batch176_adapter_0.c
    src/fight/vf3_away_batch176_adapter_1.c
    src/fight/vf3_away_batch176_adapter_10.c
    src/fight/vf3_away_batch176_adapter_11.c
    src/fight/vf3_away_batch176_adapter_12.c
    src/fight/vf3_away_batch176_adapter_13.c
    src/fight/vf3_away_batch176_adapter_14.c
    src/fight/vf3_away_batch176_adapter_15.c
    src/fight/vf3_away_batch176_adapter_16.c
    src/fight/vf3_away_batch176_adapter_17.c
    src/fight/vf3_away_batch176_adapter_18.c
    src/fight/vf3_away_batch176_adapter_19.c
    src/fight/vf3_away_batch176_adapter_2.c
    src/fight/vf3_away_batch176_adapter_20.c
    src/fight/vf3_away_batch176_adapter_21.c
    src/fight/vf3_away_batch176_adapter_22.c
    src/fight/vf3_away_batch176_adapter_23.c
    src/fight/vf3_away_batch176_adapter_24.c
    src/fight/vf3_away_batch176_adapter_25.c
    src/fight/vf3_away_batch176_adapter_26.c
    src/fight/vf3_away_batch176_adapter_27.c
    src/fight/vf3_away_batch176_adapter_28.c
    src/fight/vf3_away_batch176_adapter_29.c
    src/fight/vf3_away_batch176_adapter_3.c
    src/fight/vf3_away_batch176_adapter_30.c
    src/fight/vf3_away_batch176_adapter_31.c
    src/fight/vf3_away_batch176_adapter_32.c
    src/fight/vf3_away_batch176_adapter_33.c
    src/fight/vf3_away_batch176_adapter_34.c
    src/fight/vf3_away_batch176_adapter_35.c
    src/fight/vf3_away_batch176_adapter_36.c
    src/fight/vf3_away_batch176_adapter_4.c
    src/fight/vf3_away_batch176_adapter_5.c
    src/fight/vf3_away_batch176_adapter_6.c
    src/fight/vf3_away_batch176_adapter_7.c
    src/fight/vf3_away_batch176_adapter_8.c
    src/fight/vf3_away_batch176_adapter_9.c
    src/fight/vf3_away_batch177_adapter.c
    src/fight/vf3_away_batch177_adapter_0.c
    src/fight/vf3_away_batch177_adapter_1.c
    src/fight/vf3_away_batch177_adapter_10.c
    src/fight/vf3_away_batch177_adapter_11.c
    src/fight/vf3_away_batch177_adapter_12.c
    src/fight/vf3_away_batch177_adapter_13.c
    src/fight/vf3_away_batch177_adapter_14.c
    src/fight/vf3_away_batch177_adapter_15.c
    src/fight/vf3_away_batch177_adapter_2.c
    src/fight/vf3_away_batch177_adapter_3.c
    src/fight/vf3_away_batch177_adapter_4.c
    src/fight/vf3_away_batch177_adapter_5.c
    src/fight/vf3_away_batch177_adapter_6.c
    src/fight/vf3_away_batch177_adapter_7.c
    src/fight/vf3_away_batch177_adapter_8.c
    src/fight/vf3_away_batch177_adapter_9.c
    src/fight/vf3_away_batch178_adapter.c
    src/fight/vf3_away_batch178_adapter_0.c
    src/fight/vf3_away_batch178_adapter_1.c
    src/fight/vf3_away_batch178_adapter_2.c
    src/fight/vf3_away_batch178_adapter_3.c
    src/fight/vf3_away_batch178_adapter_4.c
    src/fight/vf3_away_batch178_adapter_5.c
    src/fight/vf3_away_batch178_adapter_6.c
    src/fight/vf3_away_batch178_adapter_7.c
    src/fight/vf3_away_batch179_adapter.c
    src/fight/vf3_away_batch179_adapter_0.c
    src/fight/vf3_away_batch179_adapter_1.c
    src/fight/vf3_away_batch179_adapter_10.c
    src/fight/vf3_away_batch179_adapter_11.c
    src/fight/vf3_away_batch179_adapter_12.c
    src/fight/vf3_away_batch179_adapter_13.c
    src/fight/vf3_away_batch179_adapter_14.c
    src/fight/vf3_away_batch179_adapter_15.c
    src/fight/vf3_away_batch179_adapter_16.c
    src/fight/vf3_away_batch179_adapter_17.c
    src/fight/vf3_away_batch179_adapter_18.c
    src/fight/vf3_away_batch179_adapter_2.c
    src/fight/vf3_away_batch179_adapter_3.c
    src/fight/vf3_away_batch179_adapter_4.c
    src/fight/vf3_away_batch179_adapter_5.c
    src/fight/vf3_away_batch179_adapter_6.c
    src/fight/vf3_away_batch179_adapter_7.c
    src/fight/vf3_away_batch179_adapter_8.c
    src/fight/vf3_away_batch179_adapter_9.c
    src/fight/vf3_away_batch17_adapter.c
    src/fight/vf3_away_batch17_adapter_0.c
    src/fight/vf3_away_batch17_adapter_1.c
    src/fight/vf3_away_batch17_adapter_10.c
    src/fight/vf3_away_batch17_adapter_11.c
    src/fight/vf3_away_batch17_adapter_12.c
    src/fight/vf3_away_batch17_adapter_13.c
    src/fight/vf3_away_batch17_adapter_14.c
    src/fight/vf3_away_batch17_adapter_15.c
    src/fight/vf3_away_batch17_adapter_16.c
    src/fight/vf3_away_batch17_adapter_17.c
    src/fight/vf3_away_batch17_adapter_2.c
    src/fight/vf3_away_batch17_adapter_3.c
    src/fight/vf3_away_batch17_adapter_4.c
    src/fight/vf3_away_batch17_adapter_5.c
    src/fight/vf3_away_batch17_adapter_6.c
    src/fight/vf3_away_batch17_adapter_7.c
    src/fight/vf3_away_batch17_adapter_8.c
    src/fight/vf3_away_batch17_adapter_9.c
    src/fight/vf3_away_batch180_adapter.c
    src/fight/vf3_away_batch180_adapter_0.c
    src/fight/vf3_away_batch180_adapter_1.c
    src/fight/vf3_away_batch180_adapter_10.c
    src/fight/vf3_away_batch180_adapter_11.c
    src/fight/vf3_away_batch180_adapter_12.c
    src/fight/vf3_away_batch180_adapter_13.c
    src/fight/vf3_away_batch180_adapter_14.c
    src/fight/vf3_away_batch180_adapter_15.c
    src/fight/vf3_away_batch180_adapter_16.c
    src/fight/vf3_away_batch180_adapter_17.c
    src/fight/vf3_away_batch180_adapter_18.c
    src/fight/vf3_away_batch180_adapter_19.c
    src/fight/vf3_away_batch180_adapter_2.c
    src/fight/vf3_away_batch180_adapter_20.c
    src/fight/vf3_away_batch180_adapter_21.c
    src/fight/vf3_away_batch180_adapter_22.c
    src/fight/vf3_away_batch180_adapter_23.c
    src/fight/vf3_away_batch180_adapter_24.c
    src/fight/vf3_away_batch180_adapter_25.c
    src/fight/vf3_away_batch180_adapter_26.c
    src/fight/vf3_away_batch180_adapter_27.c
    src/fight/vf3_away_batch180_adapter_28.c
    src/fight/vf3_away_batch180_adapter_29.c
    src/fight/vf3_away_batch180_adapter_3.c
    src/fight/vf3_away_batch180_adapter_30.c
    src/fight/vf3_away_batch180_adapter_31.c
    src/fight/vf3_away_batch180_adapter_4.c
    src/fight/vf3_away_batch180_adapter_5.c
    src/fight/vf3_away_batch180_adapter_6.c
    src/fight/vf3_away_batch180_adapter_7.c
    src/fight/vf3_away_batch180_adapter_8.c
    src/fight/vf3_away_batch180_adapter_9.c
    src/fight/vf3_away_batch181_adapter.c
    src/fight/vf3_away_batch181_adapter_0.c
    src/fight/vf3_away_batch181_adapter_1.c
    src/fight/vf3_away_batch181_adapter_10.c
    src/fight/vf3_away_batch181_adapter_11.c
    src/fight/vf3_away_batch181_adapter_12.c
    src/fight/vf3_away_batch181_adapter_13.c
    src/fight/vf3_away_batch181_adapter_14.c
    src/fight/vf3_away_batch181_adapter_15.c
    src/fight/vf3_away_batch181_adapter_16.c
    src/fight/vf3_away_batch181_adapter_17.c
    src/fight/vf3_away_batch181_adapter_18.c
    src/fight/vf3_away_batch181_adapter_19.c
    src/fight/vf3_away_batch181_adapter_2.c
    src/fight/vf3_away_batch181_adapter_20.c
    src/fight/vf3_away_batch181_adapter_21.c
    src/fight/vf3_away_batch181_adapter_3.c
    src/fight/vf3_away_batch181_adapter_4.c
    src/fight/vf3_away_batch181_adapter_5.c
    src/fight/vf3_away_batch181_adapter_6.c
    src/fight/vf3_away_batch181_adapter_7.c
    src/fight/vf3_away_batch181_adapter_8.c
    src/fight/vf3_away_batch181_adapter_9.c
    src/fight/vf3_away_batch182_adapter.c
    src/fight/vf3_away_batch182_adapter_0.c
    src/fight/vf3_away_batch182_adapter_1.c
    src/fight/vf3_away_batch182_adapter_2.c
    src/fight/vf3_away_batch182_adapter_3.c
    src/fight/vf3_away_batch183_adapter.c
    src/fight/vf3_away_batch183_adapter_0.c
    src/fight/vf3_away_batch183_adapter_1.c
    src/fight/vf3_away_batch183_adapter_2.c
    src/fight/vf3_away_batch183_adapter_3.c
    src/fight/vf3_away_batch183_adapter_4.c
    src/fight/vf3_away_batch184_adapter.c
    src/fight/vf3_away_batch184_adapter_0.c
    src/fight/vf3_away_batch184_adapter_1.c
    src/fight/vf3_away_batch185_adapter.c
    src/fight/vf3_away_batch185_adapter_0.c
    src/fight/vf3_away_batch186_adapter.c
    src/fight/vf3_away_batch186_adapter_0.c
    src/fight/vf3_away_batch186_adapter_1.c
    src/fight/vf3_away_batch186_adapter_2.c
    src/fight/vf3_away_batch186_adapter_3.c
    src/fight/vf3_away_batch186_adapter_4.c
    src/fight/vf3_away_batch186_adapter_5.c
    src/fight/vf3_away_batch186_adapter_6.c
    src/fight/vf3_away_batch186_adapter_7.c
    src/fight/vf3_away_batch186_adapter_8.c
    src/fight/vf3_away_batch187_adapter.c
    src/fight/vf3_away_batch187_adapter_0.c
    src/fight/vf3_away_batch187_adapter_1.c
    src/fight/vf3_away_batch188_adapter.c
    src/fight/vf3_away_batch188_adapter_0.c
    src/fight/vf3_away_batch188_adapter_1.c
    src/fight/vf3_away_batch189_adapter.c
    src/fight/vf3_away_batch189_adapter_0.c
    src/fight/vf3_away_batch189_adapter_1.c
    src/fight/vf3_away_batch189_adapter_2.c
    src/fight/vf3_away_batch189_adapter_3.c
    src/fight/vf3_away_batch189_adapter_4.c
    src/fight/vf3_away_batch189_adapter_5.c
    src/fight/vf3_away_batch18_adapter.c
    src/fight/vf3_away_batch18_adapter_0.c
    src/fight/vf3_away_batch18_adapter_1.c
    src/fight/vf3_away_batch18_adapter_10.c
    src/fight/vf3_away_batch18_adapter_11.c
    src/fight/vf3_away_batch18_adapter_12.c
    src/fight/vf3_away_batch18_adapter_13.c
    src/fight/vf3_away_batch18_adapter_14.c
    src/fight/vf3_away_batch18_adapter_15.c
    src/fight/vf3_away_batch18_adapter_16.c
    src/fight/vf3_away_batch18_adapter_17.c
    src/fight/vf3_away_batch18_adapter_18.c
    src/fight/vf3_away_batch18_adapter_19.c
    src/fight/vf3_away_batch18_adapter_2.c
    src/fight/vf3_away_batch18_adapter_20.c
    src/fight/vf3_away_batch18_adapter_21.c
    src/fight/vf3_away_batch18_adapter_22.c
    src/fight/vf3_away_batch18_adapter_23.c
    src/fight/vf3_away_batch18_adapter_24.c
    src/fight/vf3_away_batch18_adapter_25.c
    src/fight/vf3_away_batch18_adapter_26.c
    src/fight/vf3_away_batch18_adapter_27.c
    src/fight/vf3_away_batch18_adapter_28.c
    src/fight/vf3_away_batch18_adapter_29.c
    src/fight/vf3_away_batch18_adapter_3.c
    src/fight/vf3_away_batch18_adapter_30.c
    src/fight/vf3_away_batch18_adapter_31.c
    src/fight/vf3_away_batch18_adapter_32.c
    src/fight/vf3_away_batch18_adapter_33.c
    src/fight/vf3_away_batch18_adapter_34.c
    src/fight/vf3_away_batch18_adapter_35.c
    src/fight/vf3_away_batch18_adapter_36.c
    src/fight/vf3_away_batch18_adapter_37.c
    src/fight/vf3_away_batch18_adapter_38.c
    src/fight/vf3_away_batch18_adapter_39.c
    src/fight/vf3_away_batch18_adapter_4.c
    src/fight/vf3_away_batch18_adapter_40.c
    src/fight/vf3_away_batch18_adapter_41.c
    src/fight/vf3_away_batch18_adapter_42.c
    src/fight/vf3_away_batch18_adapter_43.c
    src/fight/vf3_away_batch18_adapter_44.c
    src/fight/vf3_away_batch18_adapter_45.c
    src/fight/vf3_away_batch18_adapter_46.c
    src/fight/vf3_away_batch18_adapter_47.c
    src/fight/vf3_away_batch18_adapter_48.c
    src/fight/vf3_away_batch18_adapter_49.c
    src/fight/vf3_away_batch18_adapter_5.c
    src/fight/vf3_away_batch18_adapter_50.c
    src/fight/vf3_away_batch18_adapter_51.c
    src/fight/vf3_away_batch18_adapter_52.c
    src/fight/vf3_away_batch18_adapter_53.c
    src/fight/vf3_away_batch18_adapter_54.c
    src/fight/vf3_away_batch18_adapter_55.c
    src/fight/vf3_away_batch18_adapter_56.c
    src/fight/vf3_away_batch18_adapter_57.c
    src/fight/vf3_away_batch18_adapter_58.c
    src/fight/vf3_away_batch18_adapter_59.c
    src/fight/vf3_away_batch18_adapter_6.c
    src/fight/vf3_away_batch18_adapter_60.c
    src/fight/vf3_away_batch18_adapter_61.c
    src/fight/vf3_away_batch18_adapter_62.c
    src/fight/vf3_away_batch18_adapter_63.c
    src/fight/vf3_away_batch18_adapter_7.c
    src/fight/vf3_away_batch18_adapter_8.c
    src/fight/vf3_away_batch18_adapter_9.c
    src/fight/vf3_away_batch190_adapter.c
    src/fight/vf3_away_batch190_adapter_0.c
    src/fight/vf3_away_batch190_adapter_1.c
    src/fight/vf3_away_batch190_adapter_2.c
    src/fight/vf3_away_batch190_adapter_3.c
    src/fight/vf3_away_batch190_adapter_4.c
    src/fight/vf3_away_batch191_adapter.c
    src/fight/vf3_away_batch191_adapter_0.c
    src/fight/vf3_away_batch191_adapter_1.c
    src/fight/vf3_away_batch191_adapter_2.c
    src/fight/vf3_away_batch191_adapter_3.c
    src/fight/vf3_away_batch191_adapter_4.c
    src/fight/vf3_away_batch191_adapter_5.c
    src/fight/vf3_away_batch191_adapter_6.c
    src/fight/vf3_away_batch191_adapter_7.c
    src/fight/vf3_away_batch191_adapter_8.c
    src/fight/vf3_away_batch192_adapter.c
    src/fight/vf3_away_batch192_adapter_0.c
    src/fight/vf3_away_batch192_adapter_1.c
    src/fight/vf3_away_batch192_adapter_2.c
    src/fight/vf3_away_batch192_adapter_3.c
    src/fight/vf3_away_batch193_adapter.c
    src/fight/vf3_away_batch193_adapter_0.c
    src/fight/vf3_away_batch193_adapter_1.c
    src/fight/vf3_away_batch193_adapter_2.c
    src/fight/vf3_away_batch193_adapter_3.c
    src/fight/vf3_away_batch193_adapter_4.c
    src/fight/vf3_away_batch193_adapter_5.c
    src/fight/vf3_away_batch193_adapter_6.c
    src/fight/vf3_away_batch193_adapter_7.c
    src/fight/vf3_away_batch194_adapter.c
    src/fight/vf3_away_batch194_adapter_0.c
    src/fight/vf3_away_batch194_adapter_1.c
    src/fight/vf3_away_batch194_adapter_2.c
    src/fight/vf3_away_batch194_adapter_3.c
    src/fight/vf3_away_batch194_adapter_4.c
    src/fight/vf3_away_batch194_adapter_5.c
    src/fight/vf3_away_batch194_adapter_6.c
    src/fight/vf3_away_batch194_adapter_7.c
    src/fight/vf3_away_batch194_adapter_8.c
    src/fight/vf3_away_batch194_adapter_9.c
    src/fight/vf3_away_batch195_adapter.c
    src/fight/vf3_away_batch195_adapter_0.c
    src/fight/vf3_away_batch195_adapter_1.c
    src/fight/vf3_away_batch195_adapter_2.c
    src/fight/vf3_away_batch195_adapter_3.c
    src/fight/vf3_away_batch195_adapter_4.c
    src/fight/vf3_away_batch195_adapter_5.c
    src/fight/vf3_away_batch195_adapter_6.c
    src/fight/vf3_away_batch195_adapter_7.c
    src/fight/vf3_away_batch195_adapter_8.c
    src/fight/vf3_away_batch195_adapter_9.c
    src/fight/vf3_away_batch196_adapter.c
    src/fight/vf3_away_batch196_adapter_0.c
    src/fight/vf3_away_batch196_adapter_1.c
    src/fight/vf3_away_batch196_adapter_2.c
    src/fight/vf3_away_batch197_adapter.c
    src/fight/vf3_away_batch197_adapter_0.c
    src/fight/vf3_away_batch198_adapter.c
    src/fight/vf3_away_batch198_adapter_0.c
    src/fight/vf3_away_batch198_adapter_1.c
    src/fight/vf3_away_batch199_adapter.c
    src/fight/vf3_away_batch199_adapter_0.c
    src/fight/vf3_away_batch199_adapter_1.c
    src/fight/vf3_away_batch199_adapter_10.c
    src/fight/vf3_away_batch199_adapter_11.c
    src/fight/vf3_away_batch199_adapter_12.c
    src/fight/vf3_away_batch199_adapter_13.c
    src/fight/vf3_away_batch199_adapter_14.c
    src/fight/vf3_away_batch199_adapter_15.c
    src/fight/vf3_away_batch199_adapter_16.c
    src/fight/vf3_away_batch199_adapter_2.c
    src/fight/vf3_away_batch199_adapter_3.c
    src/fight/vf3_away_batch199_adapter_4.c
    src/fight/vf3_away_batch199_adapter_5.c
    src/fight/vf3_away_batch199_adapter_6.c
    src/fight/vf3_away_batch199_adapter_7.c
    src/fight/vf3_away_batch199_adapter_8.c
    src/fight/vf3_away_batch199_adapter_9.c
    src/fight/vf3_away_batch19_adapter.c
    src/fight/vf3_away_batch19_adapter_0.c
    src/fight/vf3_away_batch19_adapter_1.c
    src/fight/vf3_away_batch19_adapter_10.c
    src/fight/vf3_away_batch19_adapter_11.c
    src/fight/vf3_away_batch19_adapter_12.c
    src/fight/vf3_away_batch19_adapter_13.c
    src/fight/vf3_away_batch19_adapter_14.c
    src/fight/vf3_away_batch19_adapter_15.c
    src/fight/vf3_away_batch19_adapter_16.c
    src/fight/vf3_away_batch19_adapter_17.c
    src/fight/vf3_away_batch19_adapter_18.c
    src/fight/vf3_away_batch19_adapter_19.c
    src/fight/vf3_away_batch19_adapter_2.c
    src/fight/vf3_away_batch19_adapter_20.c
    src/fight/vf3_away_batch19_adapter_21.c
    src/fight/vf3_away_batch19_adapter_22.c
    src/fight/vf3_away_batch19_adapter_23.c
    src/fight/vf3_away_batch19_adapter_24.c
    src/fight/vf3_away_batch19_adapter_25.c
    src/fight/vf3_away_batch19_adapter_26.c
    src/fight/vf3_away_batch19_adapter_27.c
    src/fight/vf3_away_batch19_adapter_28.c
    src/fight/vf3_away_batch19_adapter_29.c
    src/fight/vf3_away_batch19_adapter_3.c
    src/fight/vf3_away_batch19_adapter_30.c
    src/fight/vf3_away_batch19_adapter_31.c
    src/fight/vf3_away_batch19_adapter_32.c
    src/fight/vf3_away_batch19_adapter_33.c
    src/fight/vf3_away_batch19_adapter_34.c
    src/fight/vf3_away_batch19_adapter_35.c
    src/fight/vf3_away_batch19_adapter_36.c
    src/fight/vf3_away_batch19_adapter_37.c
    src/fight/vf3_away_batch19_adapter_38.c
    src/fight/vf3_away_batch19_adapter_39.c
    src/fight/vf3_away_batch19_adapter_4.c
    src/fight/vf3_away_batch19_adapter_40.c
    src/fight/vf3_away_batch19_adapter_41.c
    src/fight/vf3_away_batch19_adapter_42.c
    src/fight/vf3_away_batch19_adapter_43.c
    src/fight/vf3_away_batch19_adapter_44.c
    src/fight/vf3_away_batch19_adapter_5.c
    src/fight/vf3_away_batch19_adapter_6.c
    src/fight/vf3_away_batch19_adapter_7.c
    src/fight/vf3_away_batch19_adapter_8.c
    src/fight/vf3_away_batch19_adapter_9.c
    src/fight/vf3_away_batch1_adapter.c
    src/fight/vf3_away_batch1_adapter_0.c
    src/fight/vf3_away_batch1_adapter_1.c
    src/fight/vf3_away_batch1_adapter_10.c
    src/fight/vf3_away_batch1_adapter_2.c
    src/fight/vf3_away_batch1_adapter_3.c
    src/fight/vf3_away_batch1_adapter_4.c
    src/fight/vf3_away_batch1_adapter_5.c
    src/fight/vf3_away_batch1_adapter_6.c
    src/fight/vf3_away_batch1_adapter_7.c
    src/fight/vf3_away_batch1_adapter_8.c
    src/fight/vf3_away_batch1_adapter_9.c
    src/fight/vf3_away_batch200_adapter.c
    src/fight/vf3_away_batch200_adapter_0.c
    src/fight/vf3_away_batch200_adapter_1.c
    src/fight/vf3_away_batch200_adapter_10.c
    src/fight/vf3_away_batch200_adapter_11.c
    src/fight/vf3_away_batch200_adapter_12.c
    src/fight/vf3_away_batch200_adapter_13.c
    src/fight/vf3_away_batch200_adapter_14.c
    src/fight/vf3_away_batch200_adapter_15.c
    src/fight/vf3_away_batch200_adapter_16.c
    src/fight/vf3_away_batch200_adapter_17.c
    src/fight/vf3_away_batch200_adapter_18.c
    src/fight/vf3_away_batch200_adapter_19.c
    src/fight/vf3_away_batch200_adapter_2.c
    src/fight/vf3_away_batch200_adapter_20.c
    src/fight/vf3_away_batch200_adapter_21.c
    src/fight/vf3_away_batch200_adapter_22.c
    src/fight/vf3_away_batch200_adapter_23.c
    src/fight/vf3_away_batch200_adapter_24.c
    src/fight/vf3_away_batch200_adapter_25.c
    src/fight/vf3_away_batch200_adapter_26.c
    src/fight/vf3_away_batch200_adapter_3.c
    src/fight/vf3_away_batch200_adapter_4.c
    src/fight/vf3_away_batch200_adapter_5.c
    src/fight/vf3_away_batch200_adapter_6.c
    src/fight/vf3_away_batch200_adapter_7.c
    src/fight/vf3_away_batch200_adapter_8.c
    src/fight/vf3_away_batch200_adapter_9.c
    src/fight/vf3_away_batch201_adapter.c
    src/fight/vf3_away_batch201_adapter_0.c
    src/fight/vf3_away_batch201_adapter_1.c
    src/fight/vf3_away_batch201_adapter_2.c
    src/fight/vf3_away_batch201_adapter_3.c
    src/fight/vf3_away_batch201_adapter_4.c
    src/fight/vf3_away_batch201_adapter_5.c
    src/fight/vf3_away_batch201_adapter_6.c
    src/fight/vf3_away_batch201_adapter_7.c
    src/fight/vf3_away_batch201_adapter_8.c
    src/fight/vf3_away_batch201_adapter_9.c
    src/fight/vf3_away_batch202_adapter.c
    src/fight/vf3_away_batch202_adapter_0.c
    src/fight/vf3_away_batch202_adapter_1.c
    src/fight/vf3_away_batch202_adapter_2.c
    src/fight/vf3_away_batch202_adapter_3.c
    src/fight/vf3_away_batch202_adapter_4.c
    src/fight/vf3_away_batch203_adapter.c
    src/fight/vf3_away_batch203_adapter_0.c
    src/fight/vf3_away_batch203_adapter_1.c
    src/fight/vf3_away_batch203_adapter_2.c
    src/fight/vf3_away_batch203_adapter_3.c
    src/fight/vf3_away_batch204_adapter.c
    src/fight/vf3_away_batch204_adapter_0.c
    src/fight/vf3_away_batch204_adapter_1.c
    src/fight/vf3_away_batch204_adapter_2.c
    src/fight/vf3_away_batch204_adapter_3.c
    src/fight/vf3_away_batch205_adapter.c
    src/fight/vf3_away_batch205_adapter_0.c
    src/fight/vf3_away_batch205_adapter_1.c
    src/fight/vf3_away_batch205_adapter_2.c
    src/fight/vf3_away_batch205_adapter_3.c
    src/fight/vf3_away_batch206_adapter.c
    src/fight/vf3_away_batch206_adapter_0.c
    src/fight/vf3_away_batch206_adapter_1.c
    src/fight/vf3_away_batch206_adapter_2.c
    src/fight/vf3_away_batch206_adapter_3.c
    src/fight/vf3_away_batch206_adapter_4.c
    src/fight/vf3_away_batch207_adapter.c
    src/fight/vf3_away_batch207_adapter_0.c
    src/fight/vf3_away_batch207_adapter_1.c
    src/fight/vf3_away_batch207_adapter_2.c
    src/fight/vf3_away_batch207_adapter_3.c
    src/fight/vf3_away_batch207_adapter_4.c
    src/fight/vf3_away_batch207_adapter_5.c
    src/fight/vf3_away_batch207_adapter_6.c
    src/fight/vf3_away_batch208_adapter.c
    src/fight/vf3_away_batch208_adapter_0.c
    src/fight/vf3_away_batch208_adapter_1.c
    src/fight/vf3_away_batch208_adapter_2.c
    src/fight/vf3_away_batch208_adapter_3.c
    src/fight/vf3_away_batch208_adapter_4.c
    src/fight/vf3_away_batch208_adapter_5.c
    src/fight/vf3_away_batch208_adapter_6.c
    src/fight/vf3_away_batch208_adapter_7.c
    src/fight/vf3_away_batch208_adapter_8.c
    src/fight/vf3_away_batch208_adapter_9.c
    src/fight/vf3_away_batch209_adapter.c
    src/fight/vf3_away_batch209_adapter_0.c
    src/fight/vf3_away_batch209_adapter_1.c
    src/fight/vf3_away_batch209_adapter_2.c
    src/fight/vf3_away_batch209_adapter_3.c
    src/fight/vf3_away_batch209_adapter_4.c
    src/fight/vf3_away_batch209_adapter_5.c
    src/fight/vf3_away_batch209_adapter_6.c
    src/fight/vf3_away_batch209_adapter_7.c
    src/fight/vf3_away_batch209_adapter_8.c
    src/fight/vf3_away_batch20_adapter.c
    src/fight/vf3_away_batch20_adapter_0.c
    src/fight/vf3_away_batch20_adapter_1.c
    src/fight/vf3_away_batch20_adapter_10.c
    src/fight/vf3_away_batch20_adapter_11.c
    src/fight/vf3_away_batch20_adapter_12.c
    src/fight/vf3_away_batch20_adapter_13.c
    src/fight/vf3_away_batch20_adapter_14.c
    src/fight/vf3_away_batch20_adapter_15.c
    src/fight/vf3_away_batch20_adapter_16.c
    src/fight/vf3_away_batch20_adapter_17.c
    src/fight/vf3_away_batch20_adapter_18.c
    src/fight/vf3_away_batch20_adapter_19.c
    src/fight/vf3_away_batch20_adapter_2.c
    src/fight/vf3_away_batch20_adapter_20.c
    src/fight/vf3_away_batch20_adapter_21.c
    src/fight/vf3_away_batch20_adapter_22.c
    src/fight/vf3_away_batch20_adapter_23.c
    src/fight/vf3_away_batch20_adapter_24.c
    src/fight/vf3_away_batch20_adapter_25.c
    src/fight/vf3_away_batch20_adapter_26.c
    src/fight/vf3_away_batch20_adapter_27.c
    src/fight/vf3_away_batch20_adapter_28.c
    src/fight/vf3_away_batch20_adapter_29.c
    src/fight/vf3_away_batch20_adapter_3.c
    src/fight/vf3_away_batch20_adapter_30.c
    src/fight/vf3_away_batch20_adapter_31.c
    src/fight/vf3_away_batch20_adapter_32.c
    src/fight/vf3_away_batch20_adapter_33.c
    src/fight/vf3_away_batch20_adapter_34.c
    src/fight/vf3_away_batch20_adapter_35.c
    src/fight/vf3_away_batch20_adapter_36.c
    src/fight/vf3_away_batch20_adapter_37.c
    src/fight/vf3_away_batch20_adapter_38.c
    src/fight/vf3_away_batch20_adapter_39.c
    src/fight/vf3_away_batch20_adapter_4.c
    src/fight/vf3_away_batch20_adapter_40.c
    src/fight/vf3_away_batch20_adapter_41.c
    src/fight/vf3_away_batch20_adapter_42.c
    src/fight/vf3_away_batch20_adapter_43.c
    src/fight/vf3_away_batch20_adapter_44.c
    src/fight/vf3_away_batch20_adapter_45.c
    src/fight/vf3_away_batch20_adapter_46.c
    src/fight/vf3_away_batch20_adapter_47.c
    src/fight/vf3_away_batch20_adapter_48.c
    src/fight/vf3_away_batch20_adapter_49.c
    src/fight/vf3_away_batch20_adapter_5.c
    src/fight/vf3_away_batch20_adapter_50.c
    src/fight/vf3_away_batch20_adapter_51.c
    src/fight/vf3_away_batch20_adapter_52.c
    src/fight/vf3_away_batch20_adapter_53.c
    src/fight/vf3_away_batch20_adapter_54.c
    src/fight/vf3_away_batch20_adapter_55.c
    src/fight/vf3_away_batch20_adapter_56.c
    src/fight/vf3_away_batch20_adapter_57.c
    src/fight/vf3_away_batch20_adapter_58.c
    src/fight/vf3_away_batch20_adapter_59.c
    src/fight/vf3_away_batch20_adapter_6.c
    src/fight/vf3_away_batch20_adapter_7.c
    src/fight/vf3_away_batch20_adapter_8.c
    src/fight/vf3_away_batch20_adapter_9.c
    src/fight/vf3_away_batch210_adapter.c
    src/fight/vf3_away_batch210_adapter_0.c
    src/fight/vf3_away_batch210_adapter_1.c
    src/fight/vf3_away_batch210_adapter_2.c
    src/fight/vf3_away_batch210_adapter_3.c
    src/fight/vf3_away_batch210_adapter_4.c
    src/fight/vf3_away_batch210_adapter_5.c
    src/fight/vf3_away_batch210_adapter_6.c
    src/fight/vf3_away_batch210_adapter_7.c
    src/fight/vf3_away_batch211_adapter.c
    src/fight/vf3_away_batch211_adapter_0.c
    src/fight/vf3_away_batch211_adapter_1.c
    src/fight/vf3_away_batch211_adapter_2.c
    src/fight/vf3_away_batch211_adapter_3.c
    src/fight/vf3_away_batch212_adapter.c
    src/fight/vf3_away_batch212_adapter_0.c
    src/fight/vf3_away_batch212_adapter_1.c
    src/fight/vf3_away_batch213_adapter.c
    src/fight/vf3_away_batch213_adapter_0.c
    src/fight/vf3_away_batch213_adapter_1.c
    src/fight/vf3_away_batch214_adapter.c
    src/fight/vf3_away_batch214_adapter_0.c
    src/fight/vf3_away_batch214_adapter_1.c
    src/fight/vf3_away_batch215_adapter.c
    src/fight/vf3_away_batch215_adapter_0.c
    src/fight/vf3_away_batch215_adapter_1.c
    src/fight/vf3_away_batch216_adapter.c
    src/fight/vf3_away_batch216_adapter_0.c
    src/fight/vf3_away_batch217_adapter.c
    src/fight/vf3_away_batch217_adapter_0.c
    src/fight/vf3_away_batch217_adapter_1.c
    src/fight/vf3_away_batch217_adapter_2.c
    src/fight/vf3_away_batch217_adapter_3.c
    src/fight/vf3_away_batch218_adapter.c
    src/fight/vf3_away_batch218_adapter_0.c
    src/fight/vf3_away_batch219_adapter.c
    src/fight/vf3_away_batch219_adapter_0.c
    src/fight/vf3_away_batch219_adapter_1.c
    src/fight/vf3_away_batch21_adapter.c
    src/fight/vf3_away_batch21_adapter_0.c
    src/fight/vf3_away_batch21_adapter_1.c
    src/fight/vf3_away_batch21_adapter_10.c
    src/fight/vf3_away_batch21_adapter_11.c
    src/fight/vf3_away_batch21_adapter_12.c
    src/fight/vf3_away_batch21_adapter_13.c
    src/fight/vf3_away_batch21_adapter_14.c
    src/fight/vf3_away_batch21_adapter_15.c
    src/fight/vf3_away_batch21_adapter_16.c
    src/fight/vf3_away_batch21_adapter_17.c
    src/fight/vf3_away_batch21_adapter_18.c
    src/fight/vf3_away_batch21_adapter_19.c
    src/fight/vf3_away_batch21_adapter_2.c
    src/fight/vf3_away_batch21_adapter_20.c
    src/fight/vf3_away_batch21_adapter_21.c
    src/fight/vf3_away_batch21_adapter_22.c
    src/fight/vf3_away_batch21_adapter_23.c
    src/fight/vf3_away_batch21_adapter_24.c
    src/fight/vf3_away_batch21_adapter_25.c
    src/fight/vf3_away_batch21_adapter_26.c
    src/fight/vf3_away_batch21_adapter_27.c
    src/fight/vf3_away_batch21_adapter_28.c
    src/fight/vf3_away_batch21_adapter_29.c
    src/fight/vf3_away_batch21_adapter_3.c
    src/fight/vf3_away_batch21_adapter_4.c
    src/fight/vf3_away_batch21_adapter_5.c
    src/fight/vf3_away_batch21_adapter_6.c
    src/fight/vf3_away_batch21_adapter_7.c
    src/fight/vf3_away_batch21_adapter_8.c
    src/fight/vf3_away_batch21_adapter_9.c
    src/fight/vf3_away_batch220_adapter.c
    src/fight/vf3_away_batch220_adapter_0.c
    src/fight/vf3_away_batch220_adapter_1.c
    src/fight/vf3_away_batch221_adapter.c
    src/fight/vf3_away_batch221_adapter_0.c
    src/fight/vf3_away_batch221_adapter_1.c
    src/fight/vf3_away_batch221_adapter_2.c
    src/fight/vf3_away_batch221_adapter_3.c
    src/fight/vf3_away_batch221_adapter_4.c
    src/fight/vf3_away_batch221_adapter_5.c
    src/fight/vf3_away_batch221_adapter_6.c
    src/fight/vf3_away_batch221_adapter_7.c
    src/fight/vf3_away_batch222_adapter.c
    src/fight/vf3_away_batch222_adapter_0.c
    src/fight/vf3_away_batch223_adapter.c
    src/fight/vf3_away_batch223_adapter_0.c
    src/fight/vf3_away_batch223_adapter_1.c
    src/fight/vf3_away_batch224_adapter.c
    src/fight/vf3_away_batch224_adapter_0.c
    src/fight/vf3_away_batch224_adapter_1.c
    src/fight/vf3_away_batch225_adapter.c
    src/fight/vf3_away_batch225_adapter_0.c
    src/fight/vf3_away_batch225_adapter_1.c
    src/fight/vf3_away_batch226_adapter.c
    src/fight/vf3_away_batch226_adapter_0.c
    src/fight/vf3_away_batch226_adapter_1.c
    src/fight/vf3_away_batch227_adapter.c
    src/fight/vf3_away_batch227_adapter_0.c
    src/fight/vf3_away_batch227_adapter_1.c
    src/fight/vf3_away_batch228_adapter.c
    src/fight/vf3_away_batch228_adapter_0.c
    src/fight/vf3_away_batch228_adapter_1.c
    src/fight/vf3_away_batch229_adapter.c
    src/fight/vf3_away_batch229_adapter_0.c
    src/fight/vf3_away_batch229_adapter_1.c
    src/fight/vf3_away_batch22_adapter.c
    src/fight/vf3_away_batch22_adapter_0.c
    src/fight/vf3_away_batch22_adapter_1.c
    src/fight/vf3_away_batch22_adapter_10.c
    src/fight/vf3_away_batch22_adapter_11.c
    src/fight/vf3_away_batch22_adapter_12.c
    src/fight/vf3_away_batch22_adapter_2.c
    src/fight/vf3_away_batch22_adapter_3.c
    src/fight/vf3_away_batch22_adapter_4.c
    src/fight/vf3_away_batch22_adapter_5.c
    src/fight/vf3_away_batch22_adapter_6.c
    src/fight/vf3_away_batch22_adapter_7.c
    src/fight/vf3_away_batch22_adapter_8.c
    src/fight/vf3_away_batch22_adapter_9.c
    src/fight/vf3_away_batch230_adapter.c
    src/fight/vf3_away_batch230_adapter_0.c
    src/fight/vf3_away_batch230_adapter_1.c
    src/fight/vf3_away_batch231_adapter.c
    src/fight/vf3_away_batch231_adapter_0.c
    src/fight/vf3_away_batch231_adapter_1.c
    src/fight/vf3_away_batch232_adapter.c
    src/fight/vf3_away_batch232_adapter_0.c
    src/fight/vf3_away_batch232_adapter_1.c
    src/fight/vf3_away_batch233_adapter.c
    src/fight/vf3_away_batch233_adapter_0.c
    src/fight/vf3_away_batch233_adapter_1.c
    src/fight/vf3_away_batch234_adapter.c
    src/fight/vf3_away_batch234_adapter_0.c
    src/fight/vf3_away_batch234_adapter_1.c
    src/fight/vf3_away_batch235_adapter.c
    src/fight/vf3_away_batch235_adapter_0.c
    src/fight/vf3_away_batch235_adapter_1.c
    src/fight/vf3_away_batch236_adapter.c
    src/fight/vf3_away_batch236_adapter_0.c
    src/fight/vf3_away_batch236_adapter_1.c
    src/fight/vf3_away_batch237_adapter.c
    src/fight/vf3_away_batch237_adapter_0.c
    src/fight/vf3_away_batch237_adapter_1.c
    src/fight/vf3_away_batch237_adapter_2.c
    src/fight/vf3_away_batch237_adapter_3.c
    src/fight/vf3_away_batch237_adapter_4.c
    src/fight/vf3_away_batch237_adapter_5.c
    src/fight/vf3_away_batch237_adapter_6.c
    src/fight/vf3_away_batch237_adapter_7.c
    src/fight/vf3_away_batch237_adapter_8.c
    src/fight/vf3_away_batch238_adapter.c
    src/fight/vf3_away_batch238_adapter_0.c
    src/fight/vf3_away_batch238_adapter_1.c
    src/fight/vf3_away_batch238_adapter_2.c
    src/fight/vf3_away_batch238_adapter_3.c
    src/fight/vf3_away_batch238_adapter_4.c
    src/fight/vf3_away_batch238_adapter_5.c
    src/fight/vf3_away_batch239_adapter.c
    src/fight/vf3_away_batch239_adapter_0.c
    src/fight/vf3_away_batch239_adapter_1.c
    src/fight/vf3_away_batch23_adapter.c
    src/fight/vf3_away_batch23_adapter_0.c
    src/fight/vf3_away_batch23_adapter_1.c
    src/fight/vf3_away_batch23_adapter_10.c
    src/fight/vf3_away_batch23_adapter_11.c
    src/fight/vf3_away_batch23_adapter_12.c
    src/fight/vf3_away_batch23_adapter_13.c
    src/fight/vf3_away_batch23_adapter_14.c
    src/fight/vf3_away_batch23_adapter_15.c
    src/fight/vf3_away_batch23_adapter_16.c
    src/fight/vf3_away_batch23_adapter_17.c
    src/fight/vf3_away_batch23_adapter_18.c
    src/fight/vf3_away_batch23_adapter_19.c
    src/fight/vf3_away_batch23_adapter_2.c
    src/fight/vf3_away_batch23_adapter_20.c
    src/fight/vf3_away_batch23_adapter_21.c
    src/fight/vf3_away_batch23_adapter_22.c
    src/fight/vf3_away_batch23_adapter_23.c
    src/fight/vf3_away_batch23_adapter_3.c
    src/fight/vf3_away_batch23_adapter_4.c
    src/fight/vf3_away_batch23_adapter_5.c
    src/fight/vf3_away_batch23_adapter_6.c
    src/fight/vf3_away_batch23_adapter_7.c
    src/fight/vf3_away_batch23_adapter_8.c
    src/fight/vf3_away_batch23_adapter_9.c
    src/fight/vf3_away_batch240_adapter.c
    src/fight/vf3_away_batch240_adapter_0.c
    src/fight/vf3_away_batch241_adapter.c
    src/fight/vf3_away_batch241_adapter_0.c
    src/fight/vf3_away_batch241_adapter_1.c
    src/fight/vf3_away_batch241_adapter_2.c
    src/fight/vf3_away_batch242_adapter.c
    src/fight/vf3_away_batch242_adapter_0.c
    src/fight/vf3_away_batch242_adapter_1.c
    src/fight/vf3_away_batch242_adapter_2.c
    src/fight/vf3_away_batch243_adapter.c
    src/fight/vf3_away_batch243_adapter_0.c
    src/fight/vf3_away_batch243_adapter_1.c
    src/fight/vf3_away_batch244_adapter.c
    src/fight/vf3_away_batch244_adapter_0.c
    src/fight/vf3_away_batch244_adapter_1.c
    src/fight/vf3_away_batch244_adapter_2.c
    src/fight/vf3_away_batch244_adapter_3.c
    src/fight/vf3_away_batch244_adapter_4.c
    src/fight/vf3_away_batch244_adapter_5.c
    src/fight/vf3_away_batch244_adapter_6.c
    src/fight/vf3_away_batch244_adapter_7.c
    src/fight/vf3_away_batch245_adapter.c
    src/fight/vf3_away_batch245_adapter_0.c
    src/fight/vf3_away_batch245_adapter_1.c
    src/fight/vf3_away_batch245_adapter_2.c
    src/fight/vf3_away_batch245_adapter_3.c
    src/fight/vf3_away_batch246_adapter.c
    src/fight/vf3_away_batch246_adapter_0.c
    src/fight/vf3_away_batch246_adapter_1.c
    src/fight/vf3_away_batch246_adapter_2.c
    src/fight/vf3_away_batch246_adapter_3.c
    src/fight/vf3_away_batch246_adapter_4.c
    src/fight/vf3_away_batch247_adapter.c
    src/fight/vf3_away_batch247_adapter_0.c
    src/fight/vf3_away_batch247_adapter_1.c
    src/fight/vf3_away_batch247_adapter_2.c
    src/fight/vf3_away_batch247_adapter_3.c
    src/fight/vf3_away_batch247_adapter_4.c
    src/fight/vf3_away_batch248_adapter.c
    src/fight/vf3_away_batch248_adapter_0.c
    src/fight/vf3_away_batch248_adapter_1.c
    src/fight/vf3_away_batch248_adapter_2.c
    src/fight/vf3_away_batch248_adapter_3.c
    src/fight/vf3_away_batch248_adapter_4.c
    src/fight/vf3_away_batch249_adapter.c
    src/fight/vf3_away_batch249_adapter_0.c
    src/fight/vf3_away_batch249_adapter_1.c
    src/fight/vf3_away_batch249_adapter_2.c
    src/fight/vf3_away_batch249_adapter_3.c
    src/fight/vf3_away_batch249_adapter_4.c
    src/fight/vf3_away_batch249_adapter_5.c
    src/fight/vf3_away_batch249_adapter_6.c
    src/fight/vf3_away_batch249_adapter_7.c
    src/fight/vf3_away_batch249_adapter_8.c
    src/fight/vf3_away_batch249_adapter_9.c
    src/fight/vf3_away_batch24_adapter.c
    src/fight/vf3_away_batch24_adapter_0.c
    src/fight/vf3_away_batch24_adapter_1.c
    src/fight/vf3_away_batch24_adapter_10.c
    src/fight/vf3_away_batch24_adapter_11.c
    src/fight/vf3_away_batch24_adapter_12.c
    src/fight/vf3_away_batch24_adapter_13.c
    src/fight/vf3_away_batch24_adapter_14.c
    src/fight/vf3_away_batch24_adapter_15.c
    src/fight/vf3_away_batch24_adapter_16.c
    src/fight/vf3_away_batch24_adapter_17.c
    src/fight/vf3_away_batch24_adapter_18.c
    src/fight/vf3_away_batch24_adapter_19.c
    src/fight/vf3_away_batch24_adapter_2.c
    src/fight/vf3_away_batch24_adapter_20.c
    src/fight/vf3_away_batch24_adapter_21.c
    src/fight/vf3_away_batch24_adapter_22.c
    src/fight/vf3_away_batch24_adapter_3.c
    src/fight/vf3_away_batch24_adapter_4.c
    src/fight/vf3_away_batch24_adapter_5.c
    src/fight/vf3_away_batch24_adapter_6.c
    src/fight/vf3_away_batch24_adapter_7.c
    src/fight/vf3_away_batch24_adapter_8.c
    src/fight/vf3_away_batch24_adapter_9.c
    src/fight/vf3_away_batch250_adapter.c
    src/fight/vf3_away_batch250_adapter_0.c
    src/fight/vf3_away_batch250_adapter_1.c
    src/fight/vf3_away_batch250_adapter_10.c
    src/fight/vf3_away_batch250_adapter_11.c
    src/fight/vf3_away_batch250_adapter_12.c
    src/fight/vf3_away_batch250_adapter_13.c
    src/fight/vf3_away_batch250_adapter_14.c
    src/fight/vf3_away_batch250_adapter_15.c
    src/fight/vf3_away_batch250_adapter_16.c
    src/fight/vf3_away_batch250_adapter_17.c
    src/fight/vf3_away_batch250_adapter_18.c
    src/fight/vf3_away_batch250_adapter_19.c
    src/fight/vf3_away_batch250_adapter_2.c
    src/fight/vf3_away_batch250_adapter_20.c
    src/fight/vf3_away_batch250_adapter_21.c
    src/fight/vf3_away_batch250_adapter_22.c
    src/fight/vf3_away_batch250_adapter_23.c
    src/fight/vf3_away_batch250_adapter_24.c
    src/fight/vf3_away_batch250_adapter_25.c
    src/fight/vf3_away_batch250_adapter_26.c
    src/fight/vf3_away_batch250_adapter_27.c
    src/fight/vf3_away_batch250_adapter_28.c
    src/fight/vf3_away_batch250_adapter_3.c
    src/fight/vf3_away_batch250_adapter_4.c
    src/fight/vf3_away_batch250_adapter_5.c
    src/fight/vf3_away_batch250_adapter_6.c
    src/fight/vf3_away_batch250_adapter_7.c
    src/fight/vf3_away_batch250_adapter_8.c
    src/fight/vf3_away_batch250_adapter_9.c
    src/fight/vf3_away_batch251_adapter.c
    src/fight/vf3_away_batch251_adapter_0.c
    src/fight/vf3_away_batch251_adapter_1.c
    src/fight/vf3_away_batch251_adapter_2.c
    src/fight/vf3_away_batch251_adapter_3.c
    src/fight/vf3_away_batch251_adapter_4.c
    src/fight/vf3_away_batch251_adapter_5.c
    src/fight/vf3_away_batch252_adapter.c
    src/fight/vf3_away_batch252_adapter_0.c
    src/fight/vf3_away_batch252_adapter_1.c
    src/fight/vf3_away_batch252_adapter_2.c
    src/fight/vf3_away_batch252_adapter_3.c
    src/fight/vf3_away_batch253_adapter.c
    src/fight/vf3_away_batch253_adapter_0.c
    src/fight/vf3_away_batch254_adapter.c
    src/fight/vf3_away_batch254_adapter_0.c
    src/fight/vf3_away_batch255_adapter.c
    src/fight/vf3_away_batch255_adapter_0.c
    src/fight/vf3_away_batch255_adapter_1.c
    src/fight/vf3_away_batch255_adapter_2.c
    src/fight/vf3_away_batch256_adapter.c
    src/fight/vf3_away_batch256_adapter_0.c
    src/fight/vf3_away_batch256_adapter_1.c
    src/fight/vf3_away_batch257_adapter.c
    src/fight/vf3_away_batch257_adapter_0.c
    src/fight/vf3_away_batch257_adapter_1.c
    src/fight/vf3_away_batch258_adapter.c
    src/fight/vf3_away_batch258_adapter_0.c
    src/fight/vf3_away_batch258_adapter_1.c
    src/fight/vf3_away_batch259_adapter.c
    src/fight/vf3_away_batch259_adapter_0.c
    src/fight/vf3_away_batch25_adapter.c
    src/fight/vf3_away_batch25_adapter_0.c
    src/fight/vf3_away_batch25_adapter_1.c
    src/fight/vf3_away_batch25_adapter_10.c
    src/fight/vf3_away_batch25_adapter_11.c
    src/fight/vf3_away_batch25_adapter_12.c
    src/fight/vf3_away_batch25_adapter_13.c
    src/fight/vf3_away_batch25_adapter_14.c
    src/fight/vf3_away_batch25_adapter_15.c
    src/fight/vf3_away_batch25_adapter_16.c
    src/fight/vf3_away_batch25_adapter_17.c
    src/fight/vf3_away_batch25_adapter_18.c
    src/fight/vf3_away_batch25_adapter_19.c
    src/fight/vf3_away_batch25_adapter_2.c
    src/fight/vf3_away_batch25_adapter_20.c
    src/fight/vf3_away_batch25_adapter_21.c
    src/fight/vf3_away_batch25_adapter_22.c
    src/fight/vf3_away_batch25_adapter_23.c
    src/fight/vf3_away_batch25_adapter_24.c
    src/fight/vf3_away_batch25_adapter_25.c
    src/fight/vf3_away_batch25_adapter_26.c
    src/fight/vf3_away_batch25_adapter_27.c
    src/fight/vf3_away_batch25_adapter_28.c
    src/fight/vf3_away_batch25_adapter_29.c
    src/fight/vf3_away_batch25_adapter_3.c
    src/fight/vf3_away_batch25_adapter_30.c
    src/fight/vf3_away_batch25_adapter_31.c
    src/fight/vf3_away_batch25_adapter_32.c
    src/fight/vf3_away_batch25_adapter_33.c
    src/fight/vf3_away_batch25_adapter_34.c
    src/fight/vf3_away_batch25_adapter_35.c
    src/fight/vf3_away_batch25_adapter_36.c
    src/fight/vf3_away_batch25_adapter_37.c
    src/fight/vf3_away_batch25_adapter_38.c
    src/fight/vf3_away_batch25_adapter_39.c
    src/fight/vf3_away_batch25_adapter_4.c
    src/fight/vf3_away_batch25_adapter_40.c
    src/fight/vf3_away_batch25_adapter_41.c
    src/fight/vf3_away_batch25_adapter_42.c
    src/fight/vf3_away_batch25_adapter_43.c
    src/fight/vf3_away_batch25_adapter_44.c
    src/fight/vf3_away_batch25_adapter_5.c
    src/fight/vf3_away_batch25_adapter_6.c
    src/fight/vf3_away_batch25_adapter_7.c
    src/fight/vf3_away_batch25_adapter_8.c
    src/fight/vf3_away_batch25_adapter_9.c
    src/fight/vf3_away_batch260_adapter.c
    src/fight/vf3_away_batch260_adapter_0.c
    src/fight/vf3_away_batch261_adapter.c
    src/fight/vf3_away_batch261_adapter_0.c
    src/fight/vf3_away_batch262_adapter.c
    src/fight/vf3_away_batch262_adapter_0.c
    src/fight/vf3_away_batch262_adapter_1.c
    src/fight/vf3_away_batch262_adapter_2.c
    src/fight/vf3_away_batch262_adapter_3.c
    src/fight/vf3_away_batch26_adapter.c
    src/fight/vf3_away_batch26_adapter_0.c
    src/fight/vf3_away_batch26_adapter_1.c
    src/fight/vf3_away_batch26_adapter_10.c
    src/fight/vf3_away_batch26_adapter_11.c
    src/fight/vf3_away_batch26_adapter_12.c
    src/fight/vf3_away_batch26_adapter_13.c
    src/fight/vf3_away_batch26_adapter_14.c
    src/fight/vf3_away_batch26_adapter_15.c
    src/fight/vf3_away_batch26_adapter_16.c
    src/fight/vf3_away_batch26_adapter_17.c
    src/fight/vf3_away_batch26_adapter_2.c
    src/fight/vf3_away_batch26_adapter_3.c
    src/fight/vf3_away_batch26_adapter_4.c
    src/fight/vf3_away_batch26_adapter_5.c
    src/fight/vf3_away_batch26_adapter_6.c
    src/fight/vf3_away_batch26_adapter_7.c
    src/fight/vf3_away_batch26_adapter_8.c
    src/fight/vf3_away_batch26_adapter_9.c
    src/fight/vf3_away_batch27_adapter.c
    src/fight/vf3_away_batch27_adapter_0.c
    src/fight/vf3_away_batch27_adapter_1.c
    src/fight/vf3_away_batch27_adapter_2.c
    src/fight/vf3_away_batch27_adapter_3.c
    src/fight/vf3_away_batch27_adapter_4.c
    src/fight/vf3_away_batch27_adapter_5.c
    src/fight/vf3_away_batch27_adapter_6.c
    src/fight/vf3_away_batch27_adapter_7.c
    src/fight/vf3_away_batch28_adapter.c
    src/fight/vf3_away_batch28_adapter_0.c
    src/fight/vf3_away_batch28_adapter_1.c
    src/fight/vf3_away_batch28_adapter_10.c
    src/fight/vf3_away_batch28_adapter_2.c
    src/fight/vf3_away_batch28_adapter_3.c
    src/fight/vf3_away_batch28_adapter_4.c
    src/fight/vf3_away_batch28_adapter_5.c
    src/fight/vf3_away_batch28_adapter_6.c
    src/fight/vf3_away_batch28_adapter_7.c
    src/fight/vf3_away_batch28_adapter_8.c
    src/fight/vf3_away_batch28_adapter_9.c
    src/fight/vf3_away_batch29_adapter.c
    src/fight/vf3_away_batch29_adapter_0.c
    src/fight/vf3_away_batch29_adapter_1.c
    src/fight/vf3_away_batch29_adapter_10.c
    src/fight/vf3_away_batch29_adapter_2.c
    src/fight/vf3_away_batch29_adapter_3.c
    src/fight/vf3_away_batch29_adapter_4.c
    src/fight/vf3_away_batch29_adapter_5.c
    src/fight/vf3_away_batch29_adapter_6.c
    src/fight/vf3_away_batch29_adapter_7.c
    src/fight/vf3_away_batch29_adapter_8.c
    src/fight/vf3_away_batch29_adapter_9.c
    src/fight/vf3_away_batch2_adapter.c
    src/fight/vf3_away_batch2_adapter_0.c
    src/fight/vf3_away_batch2_adapter_1.c
    src/fight/vf3_away_batch2_adapter_10.c
    src/fight/vf3_away_batch2_adapter_11.c
    src/fight/vf3_away_batch2_adapter_12.c
    src/fight/vf3_away_batch2_adapter_13.c
    src/fight/vf3_away_batch2_adapter_14.c
    src/fight/vf3_away_batch2_adapter_15.c
    src/fight/vf3_away_batch2_adapter_16.c
    src/fight/vf3_away_batch2_adapter_17.c
    src/fight/vf3_away_batch2_adapter_18.c
    src/fight/vf3_away_batch2_adapter_19.c
    src/fight/vf3_away_batch2_adapter_2.c
    src/fight/vf3_away_batch2_adapter_20.c
    src/fight/vf3_away_batch2_adapter_3.c
    src/fight/vf3_away_batch2_adapter_4.c
    src/fight/vf3_away_batch2_adapter_5.c
    src/fight/vf3_away_batch2_adapter_6.c
    src/fight/vf3_away_batch2_adapter_7.c
    src/fight/vf3_away_batch2_adapter_8.c
    src/fight/vf3_away_batch2_adapter_9.c
    src/fight/vf3_away_batch30_adapter.c
    src/fight/vf3_away_batch30_adapter_0.c
    src/fight/vf3_away_batch30_adapter_1.c
    src/fight/vf3_away_batch30_adapter_2.c
    src/fight/vf3_away_batch30_adapter_3.c
    src/fight/vf3_away_batch30_adapter_4.c
    src/fight/vf3_away_batch30_adapter_5.c
    src/fight/vf3_away_batch30_adapter_6.c
    src/fight/vf3_away_batch30_adapter_7.c
    src/fight/vf3_away_batch31_adapter.c
    src/fight/vf3_away_batch31_adapter_0.c
    src/fight/vf3_away_batch31_adapter_1.c
    src/fight/vf3_away_batch31_adapter_2.c
    src/fight/vf3_away_batch31_adapter_3.c
    src/fight/vf3_away_batch31_adapter_4.c
    src/fight/vf3_away_batch31_adapter_5.c
    src/fight/vf3_away_batch31_adapter_6.c
    src/fight/vf3_away_batch31_adapter_7.c
    src/fight/vf3_away_batch31_adapter_8.c
    src/fight/vf3_away_batch32_adapter.c
    src/fight/vf3_away_batch32_adapter_0.c
    src/fight/vf3_away_batch32_adapter_1.c
    src/fight/vf3_away_batch32_adapter_2.c
    src/fight/vf3_away_batch32_adapter_3.c
    src/fight/vf3_away_batch32_adapter_4.c
    src/fight/vf3_away_batch33_adapter.c
    src/fight/vf3_away_batch33_adapter_0.c
    src/fight/vf3_away_batch33_adapter_1.c
    src/fight/vf3_away_batch33_adapter_2.c
    src/fight/vf3_away_batch33_adapter_3.c
    src/fight/vf3_away_batch33_adapter_4.c
    src/fight/vf3_away_batch33_adapter_5.c
    src/fight/vf3_away_batch33_adapter_6.c
    src/fight/vf3_away_batch33_adapter_7.c
    src/fight/vf3_away_batch33_adapter_8.c
    src/fight/vf3_away_batch33_adapter_9.c
    src/fight/vf3_away_batch34_adapter.c
    src/fight/vf3_away_batch34_adapter_0.c
    src/fight/vf3_away_batch34_adapter_1.c
    src/fight/vf3_away_batch34_adapter_2.c
    src/fight/vf3_away_batch34_adapter_3.c
    src/fight/vf3_away_batch34_adapter_4.c
    src/fight/vf3_away_batch34_adapter_5.c
    src/fight/vf3_away_batch34_adapter_6.c
    src/fight/vf3_away_batch35_adapter.c
    src/fight/vf3_away_batch35_adapter_0.c
    src/fight/vf3_away_batch35_adapter_1.c
    src/fight/vf3_away_batch35_adapter_2.c
    src/fight/vf3_away_batch35_adapter_3.c
    src/fight/vf3_away_batch35_adapter_4.c
    src/fight/vf3_away_batch35_adapter_5.c
    src/fight/vf3_away_batch35_adapter_6.c
    src/fight/vf3_away_batch36_adapter.c
    src/fight/vf3_away_batch36_adapter_0.c
    src/fight/vf3_away_batch36_adapter_1.c
    src/fight/vf3_away_batch36_adapter_2.c
    src/fight/vf3_away_batch36_adapter_3.c
    src/fight/vf3_away_batch36_adapter_4.c
    src/fight/vf3_away_batch36_adapter_5.c
    src/fight/vf3_away_batch37_adapter.c
    src/fight/vf3_away_batch37_adapter_0.c
    src/fight/vf3_away_batch37_adapter_1.c
    src/fight/vf3_away_batch37_adapter_10.c
    src/fight/vf3_away_batch37_adapter_2.c
    src/fight/vf3_away_batch37_adapter_3.c
    src/fight/vf3_away_batch37_adapter_4.c
    src/fight/vf3_away_batch37_adapter_5.c
    src/fight/vf3_away_batch37_adapter_6.c
    src/fight/vf3_away_batch37_adapter_7.c
    src/fight/vf3_away_batch37_adapter_8.c
    src/fight/vf3_away_batch37_adapter_9.c
    src/fight/vf3_away_batch38_adapter.c
    src/fight/vf3_away_batch38_adapter_0.c
    src/fight/vf3_away_batch38_adapter_1.c
    src/fight/vf3_away_batch38_adapter_10.c
    src/fight/vf3_away_batch38_adapter_11.c
    src/fight/vf3_away_batch38_adapter_12.c
    src/fight/vf3_away_batch38_adapter_2.c
    src/fight/vf3_away_batch38_adapter_3.c
    src/fight/vf3_away_batch38_adapter_4.c
    src/fight/vf3_away_batch38_adapter_5.c
    src/fight/vf3_away_batch38_adapter_6.c
    src/fight/vf3_away_batch38_adapter_7.c
    src/fight/vf3_away_batch38_adapter_8.c
    src/fight/vf3_away_batch38_adapter_9.c
    src/fight/vf3_away_batch39_adapter.c
    src/fight/vf3_away_batch39_adapter_0.c
    src/fight/vf3_away_batch39_adapter_1.c
    src/fight/vf3_away_batch39_adapter_10.c
    src/fight/vf3_away_batch39_adapter_11.c
    src/fight/vf3_away_batch39_adapter_12.c
    src/fight/vf3_away_batch39_adapter_13.c
    src/fight/vf3_away_batch39_adapter_14.c
    src/fight/vf3_away_batch39_adapter_15.c
    src/fight/vf3_away_batch39_adapter_16.c
    src/fight/vf3_away_batch39_adapter_2.c
    src/fight/vf3_away_batch39_adapter_3.c
    src/fight/vf3_away_batch39_adapter_4.c
    src/fight/vf3_away_batch39_adapter_5.c
    src/fight/vf3_away_batch39_adapter_6.c
    src/fight/vf3_away_batch39_adapter_7.c
    src/fight/vf3_away_batch39_adapter_8.c
    src/fight/vf3_away_batch39_adapter_9.c
    src/fight/vf3_away_batch3_adapter.c
    src/fight/vf3_away_batch3_adapter_0.c
    src/fight/vf3_away_batch3_adapter_1.c
    src/fight/vf3_away_batch3_adapter_10.c
    src/fight/vf3_away_batch3_adapter_11.c
    src/fight/vf3_away_batch3_adapter_12.c
    src/fight/vf3_away_batch3_adapter_13.c
    src/fight/vf3_away_batch3_adapter_14.c
    src/fight/vf3_away_batch3_adapter_15.c
    src/fight/vf3_away_batch3_adapter_16.c
    src/fight/vf3_away_batch3_adapter_17.c
    src/fight/vf3_away_batch3_adapter_18.c
    src/fight/vf3_away_batch3_adapter_19.c
    src/fight/vf3_away_batch3_adapter_2.c
    src/fight/vf3_away_batch3_adapter_20.c
    src/fight/vf3_away_batch3_adapter_21.c
    src/fight/vf3_away_batch3_adapter_22.c
    src/fight/vf3_away_batch3_adapter_23.c
    src/fight/vf3_away_batch3_adapter_24.c
    src/fight/vf3_away_batch3_adapter_25.c
    src/fight/vf3_away_batch3_adapter_26.c
    src/fight/vf3_away_batch3_adapter_27.c
    src/fight/vf3_away_batch3_adapter_28.c
    src/fight/vf3_away_batch3_adapter_29.c
    src/fight/vf3_away_batch3_adapter_3.c
    src/fight/vf3_away_batch3_adapter_30.c
    src/fight/vf3_away_batch3_adapter_31.c
    src/fight/vf3_away_batch3_adapter_4.c
    src/fight/vf3_away_batch3_adapter_5.c
    src/fight/vf3_away_batch3_adapter_6.c
    src/fight/vf3_away_batch3_adapter_7.c
    src/fight/vf3_away_batch3_adapter_8.c
    src/fight/vf3_away_batch3_adapter_9.c
    src/fight/vf3_away_batch40_adapter.c
    src/fight/vf3_away_batch40_adapter_0.c
    src/fight/vf3_away_batch40_adapter_1.c
    src/fight/vf3_away_batch40_adapter_2.c
    src/fight/vf3_away_batch40_adapter_3.c
    src/fight/vf3_away_batch40_adapter_4.c
    src/fight/vf3_away_batch41_adapter.c
    src/fight/vf3_away_batch41_adapter_0.c
    src/fight/vf3_away_batch41_adapter_1.c
    src/fight/vf3_away_batch41_adapter_2.c
    src/fight/vf3_away_batch41_adapter_3.c
    src/fight/vf3_away_batch42_adapter.c
    src/fight/vf3_away_batch42_adapter_0.c
    src/fight/vf3_away_batch42_adapter_1.c
    src/fight/vf3_away_batch42_adapter_10.c
    src/fight/vf3_away_batch42_adapter_11.c
    src/fight/vf3_away_batch42_adapter_12.c
    src/fight/vf3_away_batch42_adapter_13.c
    src/fight/vf3_away_batch42_adapter_14.c
    src/fight/vf3_away_batch42_adapter_15.c
    src/fight/vf3_away_batch42_adapter_16.c
    src/fight/vf3_away_batch42_adapter_17.c
    src/fight/vf3_away_batch42_adapter_18.c
    src/fight/vf3_away_batch42_adapter_19.c
    src/fight/vf3_away_batch42_adapter_2.c
    src/fight/vf3_away_batch42_adapter_20.c
    src/fight/vf3_away_batch42_adapter_21.c
    src/fight/vf3_away_batch42_adapter_22.c
    src/fight/vf3_away_batch42_adapter_23.c
    src/fight/vf3_away_batch42_adapter_24.c
    src/fight/vf3_away_batch42_adapter_25.c
    src/fight/vf3_away_batch42_adapter_3.c
    src/fight/vf3_away_batch42_adapter_4.c
    src/fight/vf3_away_batch42_adapter_5.c
    src/fight/vf3_away_batch42_adapter_6.c
    src/fight/vf3_away_batch42_adapter_7.c
    src/fight/vf3_away_batch42_adapter_8.c
    src/fight/vf3_away_batch42_adapter_9.c
    src/fight/vf3_away_batch43_adapter.c
    src/fight/vf3_away_batch43_adapter_0.c
    src/fight/vf3_away_batch43_adapter_1.c
    src/fight/vf3_away_batch43_adapter_10.c
    src/fight/vf3_away_batch43_adapter_11.c
    src/fight/vf3_away_batch43_adapter_12.c
    src/fight/vf3_away_batch43_adapter_13.c
    src/fight/vf3_away_batch43_adapter_14.c
    src/fight/vf3_away_batch43_adapter_15.c
    src/fight/vf3_away_batch43_adapter_16.c
    src/fight/vf3_away_batch43_adapter_17.c
    src/fight/vf3_away_batch43_adapter_18.c
    src/fight/vf3_away_batch43_adapter_19.c
    src/fight/vf3_away_batch43_adapter_2.c
    src/fight/vf3_away_batch43_adapter_20.c
    src/fight/vf3_away_batch43_adapter_21.c
    src/fight/vf3_away_batch43_adapter_22.c
    src/fight/vf3_away_batch43_adapter_23.c
    src/fight/vf3_away_batch43_adapter_24.c
    src/fight/vf3_away_batch43_adapter_25.c
    src/fight/vf3_away_batch43_adapter_26.c
    src/fight/vf3_away_batch43_adapter_27.c
    src/fight/vf3_away_batch43_adapter_28.c
    src/fight/vf3_away_batch43_adapter_29.c
    src/fight/vf3_away_batch43_adapter_3.c
    src/fight/vf3_away_batch43_adapter_4.c
    src/fight/vf3_away_batch43_adapter_5.c
    src/fight/vf3_away_batch43_adapter_6.c
    src/fight/vf3_away_batch43_adapter_7.c
    src/fight/vf3_away_batch43_adapter_8.c
    src/fight/vf3_away_batch43_adapter_9.c
    src/fight/vf3_away_batch44_adapter.c
    src/fight/vf3_away_batch44_adapter_0.c
    src/fight/vf3_away_batch44_adapter_1.c
    src/fight/vf3_away_batch44_adapter_10.c
    src/fight/vf3_away_batch44_adapter_11.c
    src/fight/vf3_away_batch44_adapter_12.c
    src/fight/vf3_away_batch44_adapter_13.c
    src/fight/vf3_away_batch44_adapter_14.c
    src/fight/vf3_away_batch44_adapter_15.c
    src/fight/vf3_away_batch44_adapter_16.c
    src/fight/vf3_away_batch44_adapter_17.c
    src/fight/vf3_away_batch44_adapter_18.c
    src/fight/vf3_away_batch44_adapter_19.c
    src/fight/vf3_away_batch44_adapter_2.c
    src/fight/vf3_away_batch44_adapter_20.c
    src/fight/vf3_away_batch44_adapter_21.c
    src/fight/vf3_away_batch44_adapter_22.c
    src/fight/vf3_away_batch44_adapter_23.c
    src/fight/vf3_away_batch44_adapter_24.c
    src/fight/vf3_away_batch44_adapter_25.c
    src/fight/vf3_away_batch44_adapter_26.c
    src/fight/vf3_away_batch44_adapter_27.c
    src/fight/vf3_away_batch44_adapter_28.c
    src/fight/vf3_away_batch44_adapter_29.c
    src/fight/vf3_away_batch44_adapter_3.c
    src/fight/vf3_away_batch44_adapter_30.c
    src/fight/vf3_away_batch44_adapter_4.c
    src/fight/vf3_away_batch44_adapter_5.c
    src/fight/vf3_away_batch44_adapter_6.c
    src/fight/vf3_away_batch44_adapter_7.c
    src/fight/vf3_away_batch44_adapter_8.c
    src/fight/vf3_away_batch44_adapter_9.c
    src/fight/vf3_away_batch45_adapter.c
    src/fight/vf3_away_batch45_adapter_0.c
    src/fight/vf3_away_batch45_adapter_1.c
    src/fight/vf3_away_batch45_adapter_10.c
    src/fight/vf3_away_batch45_adapter_11.c
    src/fight/vf3_away_batch45_adapter_12.c
    src/fight/vf3_away_batch45_adapter_13.c
    src/fight/vf3_away_batch45_adapter_2.c
    src/fight/vf3_away_batch45_adapter_3.c
    src/fight/vf3_away_batch45_adapter_4.c
    src/fight/vf3_away_batch45_adapter_5.c
    src/fight/vf3_away_batch45_adapter_6.c
    src/fight/vf3_away_batch45_adapter_7.c
    src/fight/vf3_away_batch45_adapter_8.c
    src/fight/vf3_away_batch45_adapter_9.c
    src/fight/vf3_away_batch46_adapter.c
    src/fight/vf3_away_batch46_adapter_0.c
    src/fight/vf3_away_batch46_adapter_1.c
    src/fight/vf3_away_batch46_adapter_2.c
    src/fight/vf3_away_batch46_adapter_3.c
    src/fight/vf3_away_batch46_adapter_4.c
    src/fight/vf3_away_batch46_adapter_5.c
    src/fight/vf3_away_batch46_adapter_6.c
    src/fight/vf3_away_batch47_adapter.c
    src/fight/vf3_away_batch47_adapter_0.c
    src/fight/vf3_away_batch47_adapter_1.c
    src/fight/vf3_away_batch48_adapter.c
    src/fight/vf3_away_batch48_adapter_0.c
    src/fight/vf3_away_batch48_adapter_1.c
    src/fight/vf3_away_batch48_adapter_2.c
    src/fight/vf3_away_batch48_adapter_3.c
    src/fight/vf3_away_batch48_adapter_4.c
    src/fight/vf3_away_batch48_adapter_5.c
    src/fight/vf3_away_batch48_adapter_6.c
    src/fight/vf3_away_batch48_adapter_7.c
    src/fight/vf3_away_batch49_adapter.c
    src/fight/vf3_away_batch49_adapter_0.c
    src/fight/vf3_away_batch49_adapter_1.c
    src/fight/vf3_away_batch49_adapter_2.c
    src/fight/vf3_away_batch49_adapter_3.c
    src/fight/vf3_away_batch49_adapter_4.c
    src/fight/vf3_away_batch49_adapter_5.c
    src/fight/vf3_away_batch49_adapter_6.c
    src/fight/vf3_away_batch4_adapter.c
    src/fight/vf3_away_batch4_adapter_0.c
    src/fight/vf3_away_batch4_adapter_1.c
    src/fight/vf3_away_batch4_adapter_10.c
    src/fight/vf3_away_batch4_adapter_11.c
    src/fight/vf3_away_batch4_adapter_12.c
    src/fight/vf3_away_batch4_adapter_13.c
    src/fight/vf3_away_batch4_adapter_14.c
    src/fight/vf3_away_batch4_adapter_15.c
    src/fight/vf3_away_batch4_adapter_16.c
    src/fight/vf3_away_batch4_adapter_17.c
    src/fight/vf3_away_batch4_adapter_18.c
    src/fight/vf3_away_batch4_adapter_19.c
    src/fight/vf3_away_batch4_adapter_2.c
    src/fight/vf3_away_batch4_adapter_20.c
    src/fight/vf3_away_batch4_adapter_21.c
    src/fight/vf3_away_batch4_adapter_22.c
    src/fight/vf3_away_batch4_adapter_23.c
    src/fight/vf3_away_batch4_adapter_24.c
    src/fight/vf3_away_batch4_adapter_25.c
    src/fight/vf3_away_batch4_adapter_3.c
    src/fight/vf3_away_batch4_adapter_4.c
    src/fight/vf3_away_batch4_adapter_5.c
    src/fight/vf3_away_batch4_adapter_6.c
    src/fight/vf3_away_batch4_adapter_7.c
    src/fight/vf3_away_batch4_adapter_8.c
    src/fight/vf3_away_batch4_adapter_9.c
    src/fight/vf3_away_batch50_adapter.c
    src/fight/vf3_away_batch50_adapter_0.c
    src/fight/vf3_away_batch50_adapter_1.c
    src/fight/vf3_away_batch50_adapter_2.c
    src/fight/vf3_away_batch50_adapter_3.c
    src/fight/vf3_away_batch50_adapter_4.c
    src/fight/vf3_away_batch50_adapter_5.c
    src/fight/vf3_away_batch50_adapter_6.c
    src/fight/vf3_away_batch50_adapter_7.c
    src/fight/vf3_away_batch50_adapter_8.c
    src/fight/vf3_away_batch50_adapter_9.c
    src/fight/vf3_away_batch51_adapter.c
    src/fight/vf3_away_batch51_adapter_0.c
    src/fight/vf3_away_batch51_adapter_1.c
    src/fight/vf3_away_batch51_adapter_2.c
    src/fight/vf3_away_batch51_adapter_3.c
    src/fight/vf3_away_batch51_adapter_4.c
    src/fight/vf3_away_batch51_adapter_5.c
    src/fight/vf3_away_batch52_adapter.c
    src/fight/vf3_away_batch52_adapter_0.c
    src/fight/vf3_away_batch52_adapter_1.c
    src/fight/vf3_away_batch52_adapter_2.c
    src/fight/vf3_away_batch52_adapter_3.c
    src/fight/vf3_away_batch52_adapter_4.c
    src/fight/vf3_away_batch53_adapter.c
    src/fight/vf3_away_batch53_adapter_0.c
    src/fight/vf3_away_batch53_adapter_1.c
    src/fight/vf3_away_batch53_adapter_10.c
    src/fight/vf3_away_batch53_adapter_2.c
    src/fight/vf3_away_batch53_adapter_3.c
    src/fight/vf3_away_batch53_adapter_4.c
    src/fight/vf3_away_batch53_adapter_5.c
    src/fight/vf3_away_batch53_adapter_6.c
    src/fight/vf3_away_batch53_adapter_7.c
    src/fight/vf3_away_batch53_adapter_8.c
    src/fight/vf3_away_batch53_adapter_9.c
    src/fight/vf3_away_batch54_adapter.c
    src/fight/vf3_away_batch54_adapter_0.c
    src/fight/vf3_away_batch54_adapter_1.c
    src/fight/vf3_away_batch54_adapter_2.c
    src/fight/vf3_away_batch54_adapter_3.c
    src/fight/vf3_away_batch54_adapter_4.c
    src/fight/vf3_away_batch54_adapter_5.c
    src/fight/vf3_away_batch55_adapter.c
    src/fight/vf3_away_batch55_adapter_0.c
    src/fight/vf3_away_batch55_adapter_1.c
    src/fight/vf3_away_batch55_adapter_2.c
    src/fight/vf3_away_batch55_adapter_3.c
    src/fight/vf3_away_batch55_adapter_4.c
    src/fight/vf3_away_batch55_adapter_5.c
    src/fight/vf3_away_batch55_adapter_6.c
    src/fight/vf3_away_batch56_adapter.c
    src/fight/vf3_away_batch56_adapter_0.c
    src/fight/vf3_away_batch56_adapter_1.c
    src/fight/vf3_away_batch56_adapter_2.c
    src/fight/vf3_away_batch56_adapter_3.c
    src/fight/vf3_away_batch56_adapter_4.c
    src/fight/vf3_away_batch56_adapter_5.c
    src/fight/vf3_away_batch56_adapter_6.c
    src/fight/vf3_away_batch57_adapter.c
    src/fight/vf3_away_batch57_adapter_0.c
    src/fight/vf3_away_batch57_adapter_1.c
    src/fight/vf3_away_batch57_adapter_2.c
    src/fight/vf3_away_batch57_adapter_3.c
    src/fight/vf3_away_batch57_adapter_4.c
    src/fight/vf3_away_batch57_adapter_5.c
    src/fight/vf3_away_batch57_adapter_6.c
    src/fight/vf3_away_batch58_adapter.c
    src/fight/vf3_away_batch58_adapter_0.c
    src/fight/vf3_away_batch58_adapter_1.c
    src/fight/vf3_away_batch58_adapter_2.c
    src/fight/vf3_away_batch59_adapter.c
    src/fight/vf3_away_batch59_adapter_0.c
    src/fight/vf3_away_batch59_adapter_1.c
    src/fight/vf3_away_batch59_adapter_2.c
    src/fight/vf3_away_batch5_adapter.c
    src/fight/vf3_away_batch5_adapter_0.c
    src/fight/vf3_away_batch5_adapter_1.c
    src/fight/vf3_away_batch5_adapter_10.c
    src/fight/vf3_away_batch5_adapter_11.c
    src/fight/vf3_away_batch5_adapter_12.c
    src/fight/vf3_away_batch5_adapter_13.c
    src/fight/vf3_away_batch5_adapter_14.c
    src/fight/vf3_away_batch5_adapter_15.c
    src/fight/vf3_away_batch5_adapter_16.c
    src/fight/vf3_away_batch5_adapter_17.c
    src/fight/vf3_away_batch5_adapter_18.c
    src/fight/vf3_away_batch5_adapter_19.c
    src/fight/vf3_away_batch5_adapter_2.c
    src/fight/vf3_away_batch5_adapter_20.c
    src/fight/vf3_away_batch5_adapter_21.c
    src/fight/vf3_away_batch5_adapter_22.c
    src/fight/vf3_away_batch5_adapter_23.c
    src/fight/vf3_away_batch5_adapter_24.c
    src/fight/vf3_away_batch5_adapter_25.c
    src/fight/vf3_away_batch5_adapter_3.c
    src/fight/vf3_away_batch5_adapter_4.c
    src/fight/vf3_away_batch5_adapter_5.c
    src/fight/vf3_away_batch5_adapter_6.c
    src/fight/vf3_away_batch5_adapter_7.c
    src/fight/vf3_away_batch5_adapter_8.c
    src/fight/vf3_away_batch5_adapter_9.c
    src/fight/vf3_away_batch60_adapter.c
    src/fight/vf3_away_batch60_adapter_0.c
    src/fight/vf3_away_batch60_adapter_1.c
    src/fight/vf3_away_batch61_adapter.c
    src/fight/vf3_away_batch61_adapter_0.c
    src/fight/vf3_away_batch61_adapter_1.c
    src/fight/vf3_away_batch61_adapter_2.c
    src/fight/vf3_away_batch62_adapter.c
    src/fight/vf3_away_batch62_adapter_0.c
    src/fight/vf3_away_batch62_adapter_1.c
    src/fight/vf3_away_batch62_adapter_2.c
    src/fight/vf3_away_batch62_adapter_3.c
    src/fight/vf3_away_batch62_adapter_4.c
    src/fight/vf3_away_batch62_adapter_5.c
    src/fight/vf3_away_batch62_adapter_6.c
    src/fight/vf3_away_batch62_adapter_7.c
    src/fight/vf3_away_batch63_adapter.c
    src/fight/vf3_away_batch63_adapter_0.c
    src/fight/vf3_away_batch63_adapter_1.c
    src/fight/vf3_away_batch63_adapter_10.c
    src/fight/vf3_away_batch63_adapter_11.c
    src/fight/vf3_away_batch63_adapter_2.c
    src/fight/vf3_away_batch63_adapter_3.c
    src/fight/vf3_away_batch63_adapter_4.c
    src/fight/vf3_away_batch63_adapter_5.c
    src/fight/vf3_away_batch63_adapter_6.c
    src/fight/vf3_away_batch63_adapter_7.c
    src/fight/vf3_away_batch63_adapter_8.c
    src/fight/vf3_away_batch63_adapter_9.c
    src/fight/vf3_away_batch64_adapter.c
    src/fight/vf3_away_batch64_adapter_0.c
    src/fight/vf3_away_batch64_adapter_1.c
    src/fight/vf3_away_batch64_adapter_2.c
    src/fight/vf3_away_batch64_adapter_3.c
    src/fight/vf3_away_batch64_adapter_4.c
    src/fight/vf3_away_batch64_adapter_5.c
    src/fight/vf3_away_batch64_adapter_6.c
    src/fight/vf3_away_batch64_adapter_7.c
    src/fight/vf3_away_batch65_adapter.c
    src/fight/vf3_away_batch65_adapter_0.c
    src/fight/vf3_away_batch65_adapter_1.c
    src/fight/vf3_away_batch65_adapter_2.c
    src/fight/vf3_away_batch65_adapter_3.c
    src/fight/vf3_away_batch65_adapter_4.c
    src/fight/vf3_away_batch65_adapter_5.c
    src/fight/vf3_away_batch65_adapter_6.c
    src/fight/vf3_away_batch65_adapter_7.c
    src/fight/vf3_away_batch66_adapter.c
    src/fight/vf3_away_batch66_adapter_0.c
    src/fight/vf3_away_batch66_adapter_1.c
    src/fight/vf3_away_batch66_adapter_2.c
    src/fight/vf3_away_batch66_adapter_3.c
    src/fight/vf3_away_batch66_adapter_4.c
    src/fight/vf3_away_batch67_adapter.c
    src/fight/vf3_away_batch67_adapter_0.c
    src/fight/vf3_away_batch67_adapter_1.c
    src/fight/vf3_away_batch67_adapter_2.c
    src/fight/vf3_away_batch67_adapter_3.c
    src/fight/vf3_away_batch67_adapter_4.c
    src/fight/vf3_away_batch68_adapter.c
    src/fight/vf3_away_batch68_adapter_0.c
    src/fight/vf3_away_batch68_adapter_1.c
    src/fight/vf3_away_batch68_adapter_2.c
    src/fight/vf3_away_batch68_adapter_3.c
    src/fight/vf3_away_batch68_adapter_4.c
    src/fight/vf3_away_batch68_adapter_5.c
    src/fight/vf3_away_batch69_adapter.c
    src/fight/vf3_away_batch69_adapter_0.c
    src/fight/vf3_away_batch69_adapter_1.c
    src/fight/vf3_away_batch69_adapter_10.c
    src/fight/vf3_away_batch69_adapter_11.c
    src/fight/vf3_away_batch69_adapter_12.c
    src/fight/vf3_away_batch69_adapter_13.c
    src/fight/vf3_away_batch69_adapter_14.c
    src/fight/vf3_away_batch69_adapter_15.c
    src/fight/vf3_away_batch69_adapter_16.c
    src/fight/vf3_away_batch69_adapter_17.c
    src/fight/vf3_away_batch69_adapter_18.c
    src/fight/vf3_away_batch69_adapter_19.c
    src/fight/vf3_away_batch69_adapter_2.c
    src/fight/vf3_away_batch69_adapter_20.c
    src/fight/vf3_away_batch69_adapter_21.c
    src/fight/vf3_away_batch69_adapter_22.c
    src/fight/vf3_away_batch69_adapter_23.c
    src/fight/vf3_away_batch69_adapter_24.c
    src/fight/vf3_away_batch69_adapter_25.c
    src/fight/vf3_away_batch69_adapter_3.c
    src/fight/vf3_away_batch69_adapter_4.c
    src/fight/vf3_away_batch69_adapter_5.c
    src/fight/vf3_away_batch69_adapter_6.c
    src/fight/vf3_away_batch69_adapter_7.c
    src/fight/vf3_away_batch69_adapter_8.c
    src/fight/vf3_away_batch69_adapter_9.c
    src/fight/vf3_away_batch6_adapter.c
    src/fight/vf3_away_batch6_adapter_0.c
    src/fight/vf3_away_batch6_adapter_1.c
    src/fight/vf3_away_batch6_adapter_10.c
    src/fight/vf3_away_batch6_adapter_11.c
    src/fight/vf3_away_batch6_adapter_12.c
    src/fight/vf3_away_batch6_adapter_13.c
    src/fight/vf3_away_batch6_adapter_14.c
    src/fight/vf3_away_batch6_adapter_15.c
    src/fight/vf3_away_batch6_adapter_16.c
    src/fight/vf3_away_batch6_adapter_17.c
    src/fight/vf3_away_batch6_adapter_18.c
    src/fight/vf3_away_batch6_adapter_19.c
    src/fight/vf3_away_batch6_adapter_2.c
    src/fight/vf3_away_batch6_adapter_20.c
    src/fight/vf3_away_batch6_adapter_21.c
    src/fight/vf3_away_batch6_adapter_22.c
    src/fight/vf3_away_batch6_adapter_23.c
    src/fight/vf3_away_batch6_adapter_24.c
    src/fight/vf3_away_batch6_adapter_25.c
    src/fight/vf3_away_batch6_adapter_26.c
    src/fight/vf3_away_batch6_adapter_27.c
    src/fight/vf3_away_batch6_adapter_28.c
    src/fight/vf3_away_batch6_adapter_3.c
    src/fight/vf3_away_batch6_adapter_4.c
    src/fight/vf3_away_batch6_adapter_5.c
    src/fight/vf3_away_batch6_adapter_6.c
    src/fight/vf3_away_batch6_adapter_7.c
    src/fight/vf3_away_batch6_adapter_8.c
    src/fight/vf3_away_batch6_adapter_9.c
    src/fight/vf3_away_batch70_adapter.c
    src/fight/vf3_away_batch70_adapter_0.c
    src/fight/vf3_away_batch70_adapter_1.c
    src/fight/vf3_away_batch70_adapter_10.c
    src/fight/vf3_away_batch70_adapter_11.c
    src/fight/vf3_away_batch70_adapter_12.c
    src/fight/vf3_away_batch70_adapter_13.c
    src/fight/vf3_away_batch70_adapter_14.c
    src/fight/vf3_away_batch70_adapter_15.c
    src/fight/vf3_away_batch70_adapter_16.c
    src/fight/vf3_away_batch70_adapter_17.c
    src/fight/vf3_away_batch70_adapter_18.c
    src/fight/vf3_away_batch70_adapter_19.c
    src/fight/vf3_away_batch70_adapter_2.c
    src/fight/vf3_away_batch70_adapter_20.c
    src/fight/vf3_away_batch70_adapter_21.c
    src/fight/vf3_away_batch70_adapter_22.c
    src/fight/vf3_away_batch70_adapter_23.c
    src/fight/vf3_away_batch70_adapter_24.c
    src/fight/vf3_away_batch70_adapter_25.c
    src/fight/vf3_away_batch70_adapter_26.c
    src/fight/vf3_away_batch70_adapter_27.c
    src/fight/vf3_away_batch70_adapter_28.c
    src/fight/vf3_away_batch70_adapter_29.c
    src/fight/vf3_away_batch70_adapter_3.c
    src/fight/vf3_away_batch70_adapter_30.c
    src/fight/vf3_away_batch70_adapter_31.c
    src/fight/vf3_away_batch70_adapter_32.c
    src/fight/vf3_away_batch70_adapter_33.c
    src/fight/vf3_away_batch70_adapter_34.c
    src/fight/vf3_away_batch70_adapter_35.c
    src/fight/vf3_away_batch70_adapter_36.c
    src/fight/vf3_away_batch70_adapter_37.c
    src/fight/vf3_away_batch70_adapter_38.c
    src/fight/vf3_away_batch70_adapter_39.c
    src/fight/vf3_away_batch70_adapter_4.c
    src/fight/vf3_away_batch70_adapter_5.c
    src/fight/vf3_away_batch70_adapter_6.c
    src/fight/vf3_away_batch70_adapter_7.c
    src/fight/vf3_away_batch70_adapter_8.c
    src/fight/vf3_away_batch70_adapter_9.c
    src/fight/vf3_away_batch71_adapter.c
    src/fight/vf3_away_batch71_adapter_0.c
    src/fight/vf3_away_batch71_adapter_1.c
    src/fight/vf3_away_batch71_adapter_10.c
    src/fight/vf3_away_batch71_adapter_11.c
    src/fight/vf3_away_batch71_adapter_12.c
    src/fight/vf3_away_batch71_adapter_13.c
    src/fight/vf3_away_batch71_adapter_14.c
    src/fight/vf3_away_batch71_adapter_15.c
    src/fight/vf3_away_batch71_adapter_16.c
    src/fight/vf3_away_batch71_adapter_17.c
    src/fight/vf3_away_batch71_adapter_18.c
    src/fight/vf3_away_batch71_adapter_19.c
    src/fight/vf3_away_batch71_adapter_2.c
    src/fight/vf3_away_batch71_adapter_20.c
    src/fight/vf3_away_batch71_adapter_21.c
    src/fight/vf3_away_batch71_adapter_22.c
    src/fight/vf3_away_batch71_adapter_23.c
    src/fight/vf3_away_batch71_adapter_24.c
    src/fight/vf3_away_batch71_adapter_25.c
    src/fight/vf3_away_batch71_adapter_26.c
    src/fight/vf3_away_batch71_adapter_27.c
    src/fight/vf3_away_batch71_adapter_28.c
    src/fight/vf3_away_batch71_adapter_29.c
    src/fight/vf3_away_batch71_adapter_3.c
    src/fight/vf3_away_batch71_adapter_30.c
    src/fight/vf3_away_batch71_adapter_31.c
    src/fight/vf3_away_batch71_adapter_32.c
    src/fight/vf3_away_batch71_adapter_33.c
    src/fight/vf3_away_batch71_adapter_34.c
    src/fight/vf3_away_batch71_adapter_35.c
    src/fight/vf3_away_batch71_adapter_36.c
    src/fight/vf3_away_batch71_adapter_37.c
    src/fight/vf3_away_batch71_adapter_38.c
    src/fight/vf3_away_batch71_adapter_39.c
    src/fight/vf3_away_batch71_adapter_4.c
    src/fight/vf3_away_batch71_adapter_40.c
    src/fight/vf3_away_batch71_adapter_41.c
    src/fight/vf3_away_batch71_adapter_42.c
    src/fight/vf3_away_batch71_adapter_43.c
    src/fight/vf3_away_batch71_adapter_44.c
    src/fight/vf3_away_batch71_adapter_45.c
    src/fight/vf3_away_batch71_adapter_46.c
    src/fight/vf3_away_batch71_adapter_47.c
    src/fight/vf3_away_batch71_adapter_48.c
    src/fight/vf3_away_batch71_adapter_49.c
    src/fight/vf3_away_batch71_adapter_5.c
    src/fight/vf3_away_batch71_adapter_50.c
    src/fight/vf3_away_batch71_adapter_51.c
    src/fight/vf3_away_batch71_adapter_6.c
    src/fight/vf3_away_batch71_adapter_7.c
    src/fight/vf3_away_batch71_adapter_8.c
    src/fight/vf3_away_batch71_adapter_9.c
    src/fight/vf3_away_batch72_adapter.c
    src/fight/vf3_away_batch72_adapter_0.c
    src/fight/vf3_away_batch72_adapter_1.c
    src/fight/vf3_away_batch72_adapter_10.c
    src/fight/vf3_away_batch72_adapter_11.c
    src/fight/vf3_away_batch72_adapter_12.c
    src/fight/vf3_away_batch72_adapter_13.c
    src/fight/vf3_away_batch72_adapter_14.c
    src/fight/vf3_away_batch72_adapter_15.c
    src/fight/vf3_away_batch72_adapter_16.c
    src/fight/vf3_away_batch72_adapter_17.c
    src/fight/vf3_away_batch72_adapter_18.c
    src/fight/vf3_away_batch72_adapter_19.c
    src/fight/vf3_away_batch72_adapter_2.c
    src/fight/vf3_away_batch72_adapter_20.c
    src/fight/vf3_away_batch72_adapter_21.c
    src/fight/vf3_away_batch72_adapter_22.c
    src/fight/vf3_away_batch72_adapter_23.c
    src/fight/vf3_away_batch72_adapter_24.c
    src/fight/vf3_away_batch72_adapter_25.c
    src/fight/vf3_away_batch72_adapter_26.c
    src/fight/vf3_away_batch72_adapter_27.c
    src/fight/vf3_away_batch72_adapter_28.c
    src/fight/vf3_away_batch72_adapter_29.c
    src/fight/vf3_away_batch72_adapter_3.c
    src/fight/vf3_away_batch72_adapter_30.c
    src/fight/vf3_away_batch72_adapter_31.c
    src/fight/vf3_away_batch72_adapter_32.c
    src/fight/vf3_away_batch72_adapter_33.c
    src/fight/vf3_away_batch72_adapter_34.c
    src/fight/vf3_away_batch72_adapter_35.c
    src/fight/vf3_away_batch72_adapter_36.c
    src/fight/vf3_away_batch72_adapter_37.c
    src/fight/vf3_away_batch72_adapter_4.c
    src/fight/vf3_away_batch72_adapter_5.c
    src/fight/vf3_away_batch72_adapter_6.c
    src/fight/vf3_away_batch72_adapter_7.c
    src/fight/vf3_away_batch72_adapter_8.c
    src/fight/vf3_away_batch72_adapter_9.c
    src/fight/vf3_away_batch73_adapter.c
    src/fight/vf3_away_batch73_adapter_0.c
    src/fight/vf3_away_batch73_adapter_1.c
    src/fight/vf3_away_batch73_adapter_10.c
    src/fight/vf3_away_batch73_adapter_11.c
    src/fight/vf3_away_batch73_adapter_12.c
    src/fight/vf3_away_batch73_adapter_13.c
    src/fight/vf3_away_batch73_adapter_14.c
    src/fight/vf3_away_batch73_adapter_15.c
    src/fight/vf3_away_batch73_adapter_16.c
    src/fight/vf3_away_batch73_adapter_17.c
    src/fight/vf3_away_batch73_adapter_18.c
    src/fight/vf3_away_batch73_adapter_19.c
    src/fight/vf3_away_batch73_adapter_2.c
    src/fight/vf3_away_batch73_adapter_20.c
    src/fight/vf3_away_batch73_adapter_21.c
    src/fight/vf3_away_batch73_adapter_22.c
    src/fight/vf3_away_batch73_adapter_23.c
    src/fight/vf3_away_batch73_adapter_24.c
    src/fight/vf3_away_batch73_adapter_25.c
    src/fight/vf3_away_batch73_adapter_26.c
    src/fight/vf3_away_batch73_adapter_3.c
    src/fight/vf3_away_batch73_adapter_4.c
    src/fight/vf3_away_batch73_adapter_5.c
    src/fight/vf3_away_batch73_adapter_6.c
    src/fight/vf3_away_batch73_adapter_7.c
    src/fight/vf3_away_batch73_adapter_8.c
    src/fight/vf3_away_batch73_adapter_9.c
    src/fight/vf3_away_batch74_adapter.c
    src/fight/vf3_away_batch74_adapter_0.c
    src/fight/vf3_away_batch74_adapter_1.c
    src/fight/vf3_away_batch74_adapter_2.c
    src/fight/vf3_away_batch75_adapter.c
    src/fight/vf3_away_batch75_adapter_0.c
    src/fight/vf3_away_batch75_adapter_1.c
    src/fight/vf3_away_batch75_adapter_10.c
    src/fight/vf3_away_batch75_adapter_2.c
    src/fight/vf3_away_batch75_adapter_3.c
    src/fight/vf3_away_batch75_adapter_4.c
    src/fight/vf3_away_batch75_adapter_5.c
    src/fight/vf3_away_batch75_adapter_6.c
    src/fight/vf3_away_batch75_adapter_7.c
    src/fight/vf3_away_batch75_adapter_8.c
    src/fight/vf3_away_batch75_adapter_9.c
    src/fight/vf3_away_batch76_adapter.c
    src/fight/vf3_away_batch76_adapter_0.c
    src/fight/vf3_away_batch76_adapter_1.c
    src/fight/vf3_away_batch76_adapter_2.c
    src/fight/vf3_away_batch76_adapter_3.c
    src/fight/vf3_away_batch76_adapter_4.c
    src/fight/vf3_away_batch76_adapter_5.c
    src/fight/vf3_away_batch76_adapter_6.c
    src/fight/vf3_away_batch77_adapter.c
    src/fight/vf3_away_batch77_adapter_0.c
    src/fight/vf3_away_batch77_adapter_1.c
    src/fight/vf3_away_batch77_adapter_10.c
    src/fight/vf3_away_batch77_adapter_11.c
    src/fight/vf3_away_batch77_adapter_12.c
    src/fight/vf3_away_batch77_adapter_13.c
    src/fight/vf3_away_batch77_adapter_14.c
    src/fight/vf3_away_batch77_adapter_15.c
    src/fight/vf3_away_batch77_adapter_2.c
    src/fight/vf3_away_batch77_adapter_3.c
    src/fight/vf3_away_batch77_adapter_4.c
    src/fight/vf3_away_batch77_adapter_5.c
    src/fight/vf3_away_batch77_adapter_6.c
    src/fight/vf3_away_batch77_adapter_7.c
    src/fight/vf3_away_batch77_adapter_8.c
    src/fight/vf3_away_batch77_adapter_9.c
    src/fight/vf3_away_batch78_adapter.c
    src/fight/vf3_away_batch78_adapter_0.c
    src/fight/vf3_away_batch78_adapter_1.c
    src/fight/vf3_away_batch78_adapter_10.c
    src/fight/vf3_away_batch78_adapter_11.c
    src/fight/vf3_away_batch78_adapter_12.c
    src/fight/vf3_away_batch78_adapter_13.c
    src/fight/vf3_away_batch78_adapter_2.c
    src/fight/vf3_away_batch78_adapter_3.c
    src/fight/vf3_away_batch78_adapter_4.c
    src/fight/vf3_away_batch78_adapter_5.c
    src/fight/vf3_away_batch78_adapter_6.c
    src/fight/vf3_away_batch78_adapter_7.c
    src/fight/vf3_away_batch78_adapter_8.c
    src/fight/vf3_away_batch78_adapter_9.c
    src/fight/vf3_away_batch79_adapter.c
    src/fight/vf3_away_batch79_adapter_0.c
    src/fight/vf3_away_batch79_adapter_1.c
    src/fight/vf3_away_batch79_adapter_2.c
    src/fight/vf3_away_batch79_adapter_3.c
    src/fight/vf3_away_batch7_adapter.c
    src/fight/vf3_away_batch7_adapter_0.c
    src/fight/vf3_away_batch7_adapter_1.c
    src/fight/vf3_away_batch7_adapter_10.c
    src/fight/vf3_away_batch7_adapter_11.c
    src/fight/vf3_away_batch7_adapter_12.c
    src/fight/vf3_away_batch7_adapter_13.c
    src/fight/vf3_away_batch7_adapter_14.c
    src/fight/vf3_away_batch7_adapter_15.c
    src/fight/vf3_away_batch7_adapter_16.c
    src/fight/vf3_away_batch7_adapter_17.c
    src/fight/vf3_away_batch7_adapter_18.c
    src/fight/vf3_away_batch7_adapter_19.c
    src/fight/vf3_away_batch7_adapter_2.c
    src/fight/vf3_away_batch7_adapter_20.c
    src/fight/vf3_away_batch7_adapter_21.c
    src/fight/vf3_away_batch7_adapter_22.c
    src/fight/vf3_away_batch7_adapter_23.c
    src/fight/vf3_away_batch7_adapter_24.c
    src/fight/vf3_away_batch7_adapter_25.c
    src/fight/vf3_away_batch7_adapter_3.c
    src/fight/vf3_away_batch7_adapter_4.c
    src/fight/vf3_away_batch7_adapter_5.c
    src/fight/vf3_away_batch7_adapter_6.c
    src/fight/vf3_away_batch7_adapter_7.c
    src/fight/vf3_away_batch7_adapter_8.c
    src/fight/vf3_away_batch7_adapter_9.c
    src/fight/vf3_away_batch80_adapter.c
    src/fight/vf3_away_batch80_adapter_0.c
    src/fight/vf3_away_batch80_adapter_1.c
    src/fight/vf3_away_batch80_adapter_10.c
    src/fight/vf3_away_batch80_adapter_11.c
    src/fight/vf3_away_batch80_adapter_12.c
    src/fight/vf3_away_batch80_adapter_13.c
    src/fight/vf3_away_batch80_adapter_14.c
    src/fight/vf3_away_batch80_adapter_15.c
    src/fight/vf3_away_batch80_adapter_16.c
    src/fight/vf3_away_batch80_adapter_17.c
    src/fight/vf3_away_batch80_adapter_18.c
    src/fight/vf3_away_batch80_adapter_19.c
    src/fight/vf3_away_batch80_adapter_2.c
    src/fight/vf3_away_batch80_adapter_20.c
    src/fight/vf3_away_batch80_adapter_21.c
    src/fight/vf3_away_batch80_adapter_22.c
    src/fight/vf3_away_batch80_adapter_23.c
    src/fight/vf3_away_batch80_adapter_24.c
    src/fight/vf3_away_batch80_adapter_25.c
    src/fight/vf3_away_batch80_adapter_26.c
    src/fight/vf3_away_batch80_adapter_27.c
    src/fight/vf3_away_batch80_adapter_28.c
    src/fight/vf3_away_batch80_adapter_29.c
    src/fight/vf3_away_batch80_adapter_3.c
    src/fight/vf3_away_batch80_adapter_30.c
    src/fight/vf3_away_batch80_adapter_4.c
    src/fight/vf3_away_batch80_adapter_5.c
    src/fight/vf3_away_batch80_adapter_6.c
    src/fight/vf3_away_batch80_adapter_7.c
    src/fight/vf3_away_batch80_adapter_8.c
    src/fight/vf3_away_batch80_adapter_9.c
    src/fight/vf3_away_batch81_adapter.c
    src/fight/vf3_away_batch81_adapter_0.c
    src/fight/vf3_away_batch81_adapter_1.c
    src/fight/vf3_away_batch81_adapter_10.c
    src/fight/vf3_away_batch81_adapter_11.c
    src/fight/vf3_away_batch81_adapter_12.c
    src/fight/vf3_away_batch81_adapter_13.c
    src/fight/vf3_away_batch81_adapter_14.c
    src/fight/vf3_away_batch81_adapter_2.c
    src/fight/vf3_away_batch81_adapter_3.c
    src/fight/vf3_away_batch81_adapter_4.c
    src/fight/vf3_away_batch81_adapter_5.c
    src/fight/vf3_away_batch81_adapter_6.c
    src/fight/vf3_away_batch81_adapter_7.c
    src/fight/vf3_away_batch81_adapter_8.c
    src/fight/vf3_away_batch81_adapter_9.c
    src/fight/vf3_away_batch82_adapter.c
    src/fight/vf3_away_batch82_adapter_0.c
    src/fight/vf3_away_batch82_adapter_1.c
    src/fight/vf3_away_batch82_adapter_2.c
    src/fight/vf3_away_batch82_adapter_3.c
    src/fight/vf3_away_batch82_adapter_4.c
    src/fight/vf3_away_batch83_adapter.c
    src/fight/vf3_away_batch83_adapter_0.c
    src/fight/vf3_away_batch83_adapter_1.c
    src/fight/vf3_away_batch83_adapter_2.c
    src/fight/vf3_away_batch83_adapter_3.c
    src/fight/vf3_away_batch83_adapter_4.c
    src/fight/vf3_away_batch83_adapter_5.c
    src/fight/vf3_away_batch83_adapter_6.c
    src/fight/vf3_away_batch83_adapter_7.c
    src/fight/vf3_away_batch83_adapter_8.c
    src/fight/vf3_away_batch83_adapter_9.c
    src/fight/vf3_away_batch84_adapter.c
    src/fight/vf3_away_batch84_adapter_0.c
    src/fight/vf3_away_batch84_adapter_1.c
    src/fight/vf3_away_batch84_adapter_10.c
    src/fight/vf3_away_batch84_adapter_11.c
    src/fight/vf3_away_batch84_adapter_2.c
    src/fight/vf3_away_batch84_adapter_3.c
    src/fight/vf3_away_batch84_adapter_4.c
    src/fight/vf3_away_batch84_adapter_5.c
    src/fight/vf3_away_batch84_adapter_6.c
    src/fight/vf3_away_batch84_adapter_7.c
    src/fight/vf3_away_batch84_adapter_8.c
    src/fight/vf3_away_batch84_adapter_9.c
    src/fight/vf3_away_batch85_adapter.c
    src/fight/vf3_away_batch85_adapter_0.c
    src/fight/vf3_away_batch85_adapter_1.c
    src/fight/vf3_away_batch85_adapter_2.c
    src/fight/vf3_away_batch85_adapter_3.c
    src/fight/vf3_away_batch85_adapter_4.c
    src/fight/vf3_away_batch86_adapter.c
    src/fight/vf3_away_batch86_adapter_0.c
    src/fight/vf3_away_batch86_adapter_1.c
    src/fight/vf3_away_batch86_adapter_2.c
    src/fight/vf3_away_batch87_adapter.c
    src/fight/vf3_away_batch87_adapter_0.c
    src/fight/vf3_away_batch87_adapter_1.c
    src/fight/vf3_away_batch87_adapter_2.c
    src/fight/vf3_away_batch87_adapter_3.c
    src/fight/vf3_away_batch88_adapter.c
    src/fight/vf3_away_batch88_adapter_0.c
    src/fight/vf3_away_batch88_adapter_1.c
    src/fight/vf3_away_batch88_adapter_2.c
    src/fight/vf3_away_batch89_adapter.c
    src/fight/vf3_away_batch89_adapter_0.c
    src/fight/vf3_away_batch89_adapter_1.c
    src/fight/vf3_away_batch89_adapter_2.c
    src/fight/vf3_away_batch89_adapter_3.c
    src/fight/vf3_away_batch89_adapter_4.c
    src/fight/vf3_away_batch89_adapter_5.c
    src/fight/vf3_away_batch89_adapter_6.c
    src/fight/vf3_away_batch89_adapter_7.c
    src/fight/vf3_away_batch89_adapter_8.c
    src/fight/vf3_away_batch8_adapter.c
    src/fight/vf3_away_batch8_adapter_0.c
    src/fight/vf3_away_batch8_adapter_1.c
    src/fight/vf3_away_batch8_adapter_10.c
    src/fight/vf3_away_batch8_adapter_11.c
    src/fight/vf3_away_batch8_adapter_12.c
    src/fight/vf3_away_batch8_adapter_13.c
    src/fight/vf3_away_batch8_adapter_14.c
    src/fight/vf3_away_batch8_adapter_15.c
    src/fight/vf3_away_batch8_adapter_16.c
    src/fight/vf3_away_batch8_adapter_17.c
    src/fight/vf3_away_batch8_adapter_18.c
    src/fight/vf3_away_batch8_adapter_19.c
    src/fight/vf3_away_batch8_adapter_2.c
    src/fight/vf3_away_batch8_adapter_20.c
    src/fight/vf3_away_batch8_adapter_21.c
    src/fight/vf3_away_batch8_adapter_22.c
    src/fight/vf3_away_batch8_adapter_23.c
    src/fight/vf3_away_batch8_adapter_24.c
    src/fight/vf3_away_batch8_adapter_25.c
    src/fight/vf3_away_batch8_adapter_3.c
    src/fight/vf3_away_batch8_adapter_4.c
    src/fight/vf3_away_batch8_adapter_5.c
    src/fight/vf3_away_batch8_adapter_6.c
    src/fight/vf3_away_batch8_adapter_7.c
    src/fight/vf3_away_batch8_adapter_8.c
    src/fight/vf3_away_batch8_adapter_9.c
    src/fight/vf3_away_batch90_adapter.c
    src/fight/vf3_away_batch90_adapter_0.c
    src/fight/vf3_away_batch90_adapter_1.c
    src/fight/vf3_away_batch90_adapter_2.c
    src/fight/vf3_away_batch90_adapter_3.c
    src/fight/vf3_away_batch90_adapter_4.c
    src/fight/vf3_away_batch91_adapter.c
    src/fight/vf3_away_batch91_adapter_0.c
    src/fight/vf3_away_batch91_adapter_1.c
    src/fight/vf3_away_batch91_adapter_2.c
    src/fight/vf3_away_batch91_adapter_3.c
    src/fight/vf3_away_batch91_adapter_4.c
    src/fight/vf3_away_batch92_adapter.c
    src/fight/vf3_away_batch92_adapter_0.c
    src/fight/vf3_away_batch92_adapter_1.c
    src/fight/vf3_away_batch92_adapter_2.c
    src/fight/vf3_away_batch92_adapter_3.c
    src/fight/vf3_away_batch92_adapter_4.c
    src/fight/vf3_away_batch93_adapter.c
    src/fight/vf3_away_batch93_adapter_0.c
    src/fight/vf3_away_batch93_adapter_1.c
    src/fight/vf3_away_batch93_adapter_2.c
    src/fight/vf3_away_batch93_adapter_3.c
    src/fight/vf3_away_batch93_adapter_4.c
    src/fight/vf3_away_batch94_adapter.c
    src/fight/vf3_away_batch94_adapter_0.c
    src/fight/vf3_away_batch94_adapter_1.c
    src/fight/vf3_away_batch94_adapter_2.c
    src/fight/vf3_away_batch94_adapter_3.c
    src/fight/vf3_away_batch94_adapter_4.c
    src/fight/vf3_away_batch95_adapter.c
    src/fight/vf3_away_batch95_adapter_0.c
    src/fight/vf3_away_batch95_adapter_1.c
    src/fight/vf3_away_batch95_adapter_10.c
    src/fight/vf3_away_batch95_adapter_2.c
    src/fight/vf3_away_batch95_adapter_3.c
    src/fight/vf3_away_batch95_adapter_4.c
    src/fight/vf3_away_batch95_adapter_5.c
    src/fight/vf3_away_batch95_adapter_6.c
    src/fight/vf3_away_batch95_adapter_7.c
    src/fight/vf3_away_batch95_adapter_8.c
    src/fight/vf3_away_batch95_adapter_9.c
    src/fight/vf3_away_batch96_adapter.c
    src/fight/vf3_away_batch96_adapter_0.c
    src/fight/vf3_away_batch96_adapter_1.c
    src/fight/vf3_away_batch96_adapter_2.c
    src/fight/vf3_away_batch97_adapter.c
    src/fight/vf3_away_batch97_adapter_0.c
    src/fight/vf3_away_batch97_adapter_1.c
    src/fight/vf3_away_batch97_adapter_2.c
    src/fight/vf3_away_batch97_adapter_3.c
    src/fight/vf3_away_batch97_adapter_4.c
    src/fight/vf3_away_batch97_adapter_5.c
    src/fight/vf3_away_batch98_adapter.c
    src/fight/vf3_away_batch98_adapter_0.c
    src/fight/vf3_away_batch98_adapter_1.c
    src/fight/vf3_away_batch98_adapter_10.c
    src/fight/vf3_away_batch98_adapter_11.c
    src/fight/vf3_away_batch98_adapter_12.c
    src/fight/vf3_away_batch98_adapter_2.c
    src/fight/vf3_away_batch98_adapter_3.c
    src/fight/vf3_away_batch98_adapter_4.c
    src/fight/vf3_away_batch98_adapter_5.c
    src/fight/vf3_away_batch98_adapter_6.c
    src/fight/vf3_away_batch98_adapter_7.c
    src/fight/vf3_away_batch98_adapter_8.c
    src/fight/vf3_away_batch98_adapter_9.c
    src/fight/vf3_away_batch99_adapter.c
    src/fight/vf3_away_batch99_adapter_0.c
    src/fight/vf3_away_batch99_adapter_1.c
    src/fight/vf3_away_batch99_adapter_2.c
    src/fight/vf3_away_batch99_adapter_3.c
    src/fight/vf3_away_batch99_adapter_4.c
    src/fight/vf3_away_batch99_adapter_5.c
    src/fight/vf3_away_batch9_adapter.c
    src/fight/vf3_away_batch9_adapter_0.c
    src/fight/vf3_away_batch9_adapter_1.c
    src/fight/vf3_away_batch9_adapter_10.c
    src/fight/vf3_away_batch9_adapter_11.c
    src/fight/vf3_away_batch9_adapter_12.c
    src/fight/vf3_away_batch9_adapter_13.c
    src/fight/vf3_away_batch9_adapter_14.c
    src/fight/vf3_away_batch9_adapter_15.c
    src/fight/vf3_away_batch9_adapter_16.c
    src/fight/vf3_away_batch9_adapter_17.c
    src/fight/vf3_away_batch9_adapter_18.c
    src/fight/vf3_away_batch9_adapter_19.c
    src/fight/vf3_away_batch9_adapter_2.c
    src/fight/vf3_away_batch9_adapter_20.c
    src/fight/vf3_away_batch9_adapter_21.c
    src/fight/vf3_away_batch9_adapter_22.c
    src/fight/vf3_away_batch9_adapter_23.c
    src/fight/vf3_away_batch9_adapter_3.c
    src/fight/vf3_away_batch9_adapter_4.c
    src/fight/vf3_away_batch9_adapter_5.c
    src/fight/vf3_away_batch9_adapter_6.c
    src/fight/vf3_away_batch9_adapter_7.c
    src/fight/vf3_away_batch9_adapter_8.c
    src/fight/vf3_away_batch9_adapter_9.c
src/fight/vf3_boot_adapter.c
    src/fight/boot_rte.c
    src/fight/advance_05b20e_adapters.c
    src/fight/tenpp_leaf_adapters.c
    src/fight/tenpp_leaf_adapters_0.c
    src/fight/tenpp_leaf_adapters_1.c
    src/fight/tenpp_leaf_adapters_2.c
    src/fight/tenpp_leaf_adapters_3.c
    src/fight/tenpp_survey_adapters.c
    src/fight/tenpp_survey_adapters_0.c
    src/fight/tenpp_survey_adapters_1.c
    src/fight/tenpp_survey_adapters_2.c
    src/fight/tenpp_survey_adapters_3.c
    src/fight/tenpp_survey_adapters_4.c
    src/fight/vf3_aica_stub_adapter.c
    src/fight/phase1_adapters.c
    src/fight/phase1_adapters_0.c
    src/fight/phase2_adapters.c
    src/fight/phase2_adapters_0.c
    src/fight/fifth_adapters_0.c
    src/fight/fifth_adapters_1.c
    src/fight/fifth_adapters_2.c
    src/fight/fifth_adapters_3.c
    src/fight/fifth_leaf_adapters.c
    src/fight/fifth_leaf_adapters_0.c
    src/fight/fifth_leaf_adapters_1.c
    src/fight/f9f354.c
    src/fight/f9f9a8.c
    src/fight/f9f6fc.c
    src/fight/f9f6dc.c
    src/fight/cc148.c
    src/fight/c5dbe.c
    src/fight/b10aa.c
    src/fight/c6ec4.c
    src/fight/g06f6f8.c
    src/fight/walker.c
    src/fight/walker2.c
    src/fight/scene_predicate.c
    src/fight/sd_slot_lookup.c
    src/fight/state_index.c
    src/fight/task_run_c.c
    src/fight/task_vm.c
    src/media/aica_adpcm.c
    src/media/driver_queue.c
    src/media/dtpk.c
    src/media/mt.c
    src/media/pol.c
    src/sys/gdfs.c
    src/sys/hal.c
    src/sys/mainloop.c
    src/lib/sh4rt.c
    src/sys/taskvm.c
    src/sys/soundcmd.c
    src/render/dl.c
)
target_include_directories(vf3core PUBLIC src)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(src/fight/sh4_fpu.c PROPERTIES
      COMPILE_OPTIONS "-frounding-math;-ffp-contract=off")
  set_source_files_properties(src/fight/actor_table_apply.c PROPERTIES
      COMPILE_OPTIONS "-O0;-frounding-math;-ffp-contract=off")
  # Explicit ABI control flow is large; algorithm kernels retain Release
  # optimization while adapter builds stay fast enough for batch iteration.
  set_source_files_properties(src/fight/matrix_adapters.c src/fight/fight_adapters.c
      src/fight/fight_adapters_0.c src/fight/fight_adapters_1.c
      src/fight/fight_adapters_2.c src/fight/fight_adapters_3.c
      src/fight/motion_adapters.c src/fight/motion_adapters_0.c
      src/fight/motion_adapters_1.c src/fight/motion_adapters_2.c
      src/fight/motion_adapters_3.c
      src/fight/next_adapters.c src/fight/next_adapters_0.c
      src/fight/next_adapters_1.c src/fight/next_adapters_2.c
      src/fight/next_adapters_3.c
      src/fight/device_adapters.c src/fight/device_adapters_0.c
      src/fight/device_adapters_1.c
      src/fight/fifth_adapters.c
      src/fight/sixth_loader_adapters.c
      src/fight/seventh_adapters.c
      src/fight/seventh_c_adapters.c
      src/fight/seventh_c3_adapters.c
      src/fight/seventh_c4_adapters.c
      src/fight/seventh_c5_adapters.c
      src/fight/seventh_c6_adapters.c
      src/fight/seventh_c7_adapters.c
      src/fight/seventh_c8_adapters.c
      src/fight/seventh_c9_adapters.c
      src/fight/seventh_c10_adapters.c
      src/fight/seventh_c11_adapters.c
      src/fight/seventh_c12_adapters.c
      src/fight/seventh_c13_adapters.c
      src/fight/seventh_c14_adapters.c
      src/fight/eighth_adapters.c
      src/fight/vf3_motion_final_adapter.c
      src/fight/vf3_fifth_leaf_unowned_adapter.c
      src/fight/vf3_motion_unowned_extra_adapter.c
      src/fight/vf3_fifth_leaf_extra_adapter.c
      src/fight/vf3_ultimate_adapter.c
      src/fight/tickgap_adapters.c
      src/fight/tenpp_asset_adapters.c
      src/fight/tenpp_complex_adapters.c
      src/fight/tenpp_expanded_adapters.c
      src/fight/advance_closure_adapters.c
      src/fight/advance_worker_adapters.c
      src/fight/advance_leaf_ranked_more_adapters.c
      src/fight/vf3_9970a_adapter.c
      src/fight/vf3_09b_adapter.c
      src/fight/vf3_0a67_adapter.c
      src/fight/vf3_03ae_adapter.c
      src/fight/vf3_0c4d_adapter.c
      src/fight/vf3_0898_adapter.c
      src/fight/vf3_c80_adapter.c
      src/fight/vf3_c81_adapter.c
      src/fight/vf3_c82_adapter.c
      src/fight/vf3_c90_adapter.c
      src/fight/vf3_c90b_adapter.c
      src/fight/camera_dispatch_recovery_adapter.c
      src/fight/camera_mode23_recovery_adapter.c
      src/fight/vf3_c90d_adapter.c
      src/fight/vf3_c90e_adapter.c
      src/fight/vf3_c90f_adapter.c
      src/fight/vf3_c91_adapter.c
      src/fight/vf3_c92_adapter.c
      src/fight/vf3_c93_adapter.c
      src/fight/vf3_c94_adapter.c
      src/fight/vf3_c95_adapter.c
  src/fight/vf3_c96_adapter.c
      src/fight/vf3_c97_adapter.c
    src/fight/vf3_c98_adapter.c
    src/fight/vf3_c99_adapter.c
    src/fight/vf3_c101_adapter.c
    src/fight/vf3_c102_adapter.c
  src/fight/vf3_c103_adapter.c
  src/fight/vf3_c105_adapter.c
      src/fight/tenpp_leaf_adapters.c
      src/fight/tenpp_leaf_adapters_0.c
      src/fight/tenpp_leaf_adapters_1.c
      src/fight/tenpp_leaf_adapters_2.c
      src/fight/tenpp_leaf_adapters_3.c
      src/fight/tenpp_survey_adapters.c
      src/fight/tenpp_survey_adapters_0.c
      src/fight/tenpp_survey_adapters_1.c
      src/fight/tenpp_survey_adapters_2.c
      src/fight/tenpp_survey_adapters_3.c
      src/fight/tenpp_survey_adapters_4.c
      src/fight/vf3_aica_stub_adapter.c
      src/fight/fifth_adapters_0.c
      src/fight/fifth_adapters_1.c
      src/fight/fifth_adapters_2.c
      src/fight/fifth_adapters_3.c
      src/fight/fifth_leaf_adapters.c
      src/fight/fifth_leaf_adapters_0.c
      src/fight/fifth_leaf_adapters_1.c PROPERTIES
      COMPILE_OPTIONS "-O0;-frounding-math;-ffp-contract=off")
  # The native fight tick has to run 60 times a second, and these are the
  # generated files of the list above that a profiled Normal Mode fight spends
  # time in: -O0 gives 54 ticks/s, -O2 85, with identical RAM.  This overrides
  # the setting above in optimised builds only.
  if(CMAKE_BUILD_TYPE MATCHES "Rel")
    set_source_files_properties(
        src/fight/advance_worker_adapters.c src/fight/device_adapters.c
        src/fight/device_adapters_0.c src/fight/device_adapters_1.c
        src/fight/eighth_adapters.c src/fight/fifth_leaf_adapters_0.c
        src/fight/fight_adapters.c src/fight/fight_adapters_0.c
        src/fight/fight_adapters_1.c src/fight/fight_adapters_2.c
        src/fight/fight_adapters_3.c src/fight/matrix_adapters.c
        src/fight/motion_adapters_0.c src/fight/motion_adapters_1.c
        src/fight/motion_adapters_2.c src/fight/next_adapters_0.c
        src/fight/next_adapters_1.c src/fight/tenpp_expanded_adapters.c
        src/fight/tickgap_adapters.c src/fight/vf3_c90f_adapter.c
        src/fight/vf3_fifth_leaf_unowned_adapter.c
        src/fight/vf3_ultimate_adapter.c PROPERTIES
        COMPILE_OPTIONS "-O2;-frounding-math;-ffp-contract=off")
  endif()
endif()

add_executable(vf3 src/main.c)
target_link_libraries(vf3 PRIVATE vf3core)

# Optional legacy research-host bundle. It contains boot.state + disc.vf3 for
# vf3sdl experiments; the standalone source-level port reads only the VFA
# archive below. Keep this opt-in so the normal build never repacks the disc.
option(VF3_NATIVE_ASSETS "Build the legacy vf3sdl boot/disc bundle" OFF)
add_custom_target(vf3assets)
if (VF3_NATIVE_ASSETS)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(VF3_ASSET_IMAGE "${CMAKE_SOURCE_DIR}/extract/gamedata/1ST_READ.BIN")
    set(VF3_ASSET_GDI   "${CMAKE_SOURCE_DIR}/rom/vf3.gdi")
    set(VF3_ASSET_TRACK "${CMAKE_SOURCE_DIR}/rom/track03.bin")
    set(VF3_ASSET_DIR   "${CMAKE_BINARY_DIR}/vf3_assets")
    if (Python3_Interpreter_FOUND AND EXISTS "${VF3_ASSET_IMAGE}"
        AND EXISTS "${VF3_ASSET_GDI}" AND EXISTS "${VF3_ASSET_TRACK}")
        add_custom_command(
            OUTPUT "${VF3_ASSET_DIR}/manifest.json"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/make_native_assets.py"
                    --gdi "${VF3_ASSET_GDI}" --image "${VF3_ASSET_IMAGE}"
                    --out "${VF3_ASSET_DIR}"
            DEPENDS "${CMAKE_SOURCE_DIR}/tools/make_native_assets.py"
                    "${CMAKE_SOURCE_DIR}/tools/make_boot_state.py"
                    "${VF3_ASSET_IMAGE}" "${VF3_ASSET_GDI}" "${VF3_ASSET_TRACK}"
            COMMENT "Packing the native asset bundle (boot.state + disc.vf3)"
            VERBATIM)
        add_custom_target(vf3assets-build DEPENDS "${VF3_ASSET_DIR}/manifest.json")
        add_dependencies(vf3assets vf3assets-build)
    else()
        message(STATUS "VF3 native assets: disc data not found; the bundle is not built")
    endif()
endif()

# SDL3 is optional for replay/library builds. Keep the guest research host and
# the standalone native port on independent switches.
option(VF3_NATIVE_PORT "Build the playable native game (vf3port)" OFF)
option(VF3_SDL3 "Build the guest-based SDL3 research host (vf3sdl)" OFF)
# Link the RAM executor (dream-recomp's dev interpreter) into vf3sdl and arm
# the IRQ delivery route through the real SH-4 vector (docs/re/dma2_irq_delivery.md).
# Point VF3_DREAM_RECOMP at the patched dream-recomp checkout whose archives
# tools/recomp/probe_ram_irq.ps1 links; defaults to refs/dream-recomp.
set(VF3_DREAM_RECOMP "${CMAKE_SOURCE_DIR}/refs/dream-recomp" CACHE PATH
    "dream-recomp checkout with a built dev-interpreter runtime")
option(VF3_EXECUTOR "Link the RAM executor into vf3sdl for vector IRQ delivery" OFF)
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

if (VF3_NATIVE_PORT AND NOT TARGET SDL3::SDL3-static)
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

if (VF3_SDL3)
    set(VF3SDL_SOURCES src/host/sdl3_host.c src/host/sdl3_input.c src/host/pad_script.c src/host/sdl3_options.c
        src/host/sdl3_audio.c src/render/pvr2.c src/render/pvr2_device.c
        src/render/pvr2_texture.c src/render/ta.c src/sys/frame_events.c src/host/irq_host.c)
    add_executable(vf3sdl ${VF3SDL_SOURCES})
    target_link_libraries(vf3sdl PRIVATE vf3core SDL3::SDL3)
    add_dependencies(vf3sdl vf3assets)

    if (VF3_EXECUTOR)
        # The executor bridge: the C runner shim plus dream-recomp's dev
        # interpreter, exactly the archive set tools/recomp/probe_ram_irq.ps1
        # links (mirror the probe's flags: -DDREAM_DEV_INTERPRETER=1, C++20,
        # runtime include path).
        set(VF3_DR "${VF3_DREAM_RECOMP}")
        set(VF3_DR_BUILD "${VF3_DR}/build")
        set(VF3_DR_ARCHIVES
            "${VF3_DR_BUILD}/runtime/libdream_runtime.a"
            "${VF3_DR_BUILD}/third_party/libchdr/libchdr-static.a"
            "${VF3_DR_BUILD}/third_party/libchdr/deps/lzma-26.02/libchdr-lzma.a"
            "${VF3_DR_BUILD}/third_party/libchdr/deps/miniz-3.1.2/libminiz.a"
            "${VF3_DR_BUILD}/third_party/libchdr/deps/zstd-1.5.7/libzstd.a"
            "${VF3_DR_BUILD}/translator/libdream_sh4_decoder.a")
        target_sources(vf3sdl PRIVATE
            src/host/ram_exec_runner.c
            "${CMAKE_SOURCE_DIR}/tools/recomp/ram_executor.cpp")
        target_compile_definitions(vf3sdl PRIVATE VF3_EXECUTOR=1 DREAM_DEV_INTERPRETER=1)
        target_compile_features(vf3sdl PRIVATE cxx_std_20)
        target_include_directories(vf3sdl PRIVATE "${VF3_DR}/runtime/include")
        foreach (arc ${VF3_DR_ARCHIVES})
            if (NOT EXISTS "${arc}")
                message(FATAL_ERROR "Missing executor archive: ${arc}. Build dream-recomp (see tools/recomp/probe_ram_irq.ps1) and apply docs/re/patches/dream_recomp_rte_slot.patch.")
            endif()
        endforeach()
        target_link_libraries(vf3sdl PRIVATE ${VF3_DR_ARCHIVES})
    endif()

    # The host's keyboard: the SDL events it turns into the pad's wire format
    # (the wire's own test, tests/maple_input_replay.c, drives the Maple model).
    add_executable(vf3sdlinput tests/sdl3_input_replay.c src/host/sdl3_input.c)
    target_link_libraries(vf3sdlinput PRIVATE vf3core SDL3::SDL3)
endif()

add_executable(vf3tool tools/vf3tool.c)
target_link_libraries(vf3tool PRIVATE vf3core)

# Asset-only runtime boundary for the source-level decomp port.  This archive
# contains extracted game data, never a guest executable, firmware, boot state,
# or optical-disc image.  The reader is independent of vf3core and the RE host.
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
    src/native/matrix.c src/native/motion.c src/media/mt.c src/fight/mt_play.c)
target_include_directories(vf3nativemotion PRIVATE src/native src/media src/fight)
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
add_library(vf3nativedisplay STATIC
    src/native/aim_math.c
    src/native/display_list.c
    src/native/display_bridge.c
    src/native/poly_clip_walk.c
    src/native/triangle_clip_walk.c
    src/native/display_node_m2.c
    src/native/display_node_m3.c)
target_include_directories(vf3nativedisplay PRIVATE src src/native)
target_link_libraries(vf3nativedisplay PRIVATE vf3nativegame)
target_link_libraries(vf3core PRIVATE vf3nativedisplay)
if (VF3_NATIVE_PORT)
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
add_executable(vf3nativemotionaimframe tests/native_motion_aimframe_replay.c)
target_link_libraries(vf3nativemotionaimframe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemotionaimframe PRIVATE src/fight src/native)
add_executable(vf3nativeposecallees tests/native_pose_callees_replay.c)
target_link_libraries(vf3nativeposecallees PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposecallees PRIVATE src/fight src/native)
add_executable(vf3nativeposekind tests/native_pose_kind_replay.c)
target_link_libraries(vf3nativeposekind PRIVATE vf3nativeview)
add_executable(vf3sevenpass tests/seven_pass_native_replay.c)
target_link_libraries(vf3sevenpass PRIVATE vf3core vf3nativeview)
target_include_directories(vf3sevenpass PRIVATE src/fight src/native)
add_executable(vf3nativeposeorch tests/pose_orchestration_native_replay.c)
target_link_libraries(vf3nativeposeorch PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposeorch PRIVATE src/fight src/native)
add_executable(vf3nativeposeturns tests/pose_turns_native_replay.c)
target_link_libraries(vf3nativeposeturns PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposeturns PRIVATE src/fight src/native)
add_executable(vf3nativeringprobe tests/ring_probe_native_replay.c)
target_link_libraries(vf3nativeringprobe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeringprobe PRIVATE src/fight src/native)
add_executable(vf3nativerotpair tests/rot_pair_native_replay.c)
target_link_libraries(vf3nativerotpair PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerotpair PRIVATE src/fight src/native)
add_executable(vf3nativestaterotate tests/state_rotate_native_replay.c)
target_link_libraries(vf3nativestaterotate PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestaterotate PRIVATE src/fight src/native)
add_executable(vf3nativestateresolve tests/state_resolve_native_replay.c)
target_link_libraries(vf3nativestateresolve PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestateresolve PRIVATE src/fight src/native)
add_executable(vf3nativewallband tests/wall_band_native_replay.c)
target_link_libraries(vf3nativewallband PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativewallband PRIVATE src/fight src/native)
add_executable(vf3nativesteerflags tests/steer_flags_native_replay.c)
target_link_libraries(vf3nativesteerflags PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesteerflags PRIVATE src/fight src/native)
add_executable(vf3nativeanimchannels tests/anim_channels_native_replay.c)
target_link_libraries(vf3nativeanimchannels PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeanimchannels PRIVATE src/fight src/native)
add_executable(vf3nativeglyphquad tests/glyph_quad_native_replay.c)
target_link_libraries(vf3nativeglyphquad PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeglyphquad PRIVATE src/fight src/native)
add_executable(vf3nativewallflags tests/wall_flags_native_replay.c)
target_link_libraries(vf3nativewallflags PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativewallflags PRIVATE src/fight src/native)
add_executable(vf3nativerecordselect tests/record_select_native_replay.c)
target_link_libraries(vf3nativerecordselect PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecordselect PRIVATE src/fight src/native)
add_executable(vf3nativerecordsweep tests/record_sweep_native_replay.c)
target_link_libraries(vf3nativerecordsweep PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecordsweep PRIVATE src/fight src/native)
add_executable(vf3nativefighterrefresh tests/fighter_refresh_native_replay.c)
target_link_libraries(vf3nativefighterrefresh PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefighterrefresh PRIVATE src/fight src/native)
add_executable(vf3nativeflush tests/flush_native_replay.c)
target_link_libraries(vf3nativeflush PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeflush PRIVATE src/fight src/native)
add_executable(vf3nativejointchain tests/joint_chain_native_replay.c)
target_link_libraries(vf3nativejointchain PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativejointchain PRIVATE src/fight src/native)
add_executable(vf3nativebonepose tests/bone_pose_native_replay.c)
target_link_libraries(vf3nativebonepose PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebonepose PRIVATE src/fight src/native)
add_executable(vf3nativesubmitobject tests/submit_object_native_replay.c)
target_link_libraries(vf3nativesubmitobject PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesubmitobject PRIVATE src/fight src/native)
add_executable(vf3nativedisplaylist tests/display_list_native_replay.c)
target_link_libraries(vf3nativedisplaylist PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaylist PRIVATE src/fight src/native)
add_executable(vf3nativedisplayftrv tests/display_ftrv_replay.c)
target_link_libraries(vf3nativedisplayftrv PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplayftrv PRIVATE src src/fight src/native)
add_executable(vf3nativedisplaybridge tests/display_list_native_replay.c)
target_compile_definitions(vf3nativedisplaybridge PRIVATE VF3_DISPLAY_BRIDGE_TEST)
target_link_libraries(vf3nativedisplaybridge PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaybridge PRIVATE src src/fight src/native)
add_executable(vf3nativedisplaytick tests/display_list_native_replay.c)
target_compile_definitions(vf3nativedisplaytick PRIVATE VF3_DISPLAY_BRIDGE_TEST VF3_DISPLAY_TICK_TEST)
target_link_libraries(vf3nativedisplaytick PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaytick PRIVATE src src/fight src/native)
add_executable(vf3nativedisplayreal tests/display_real_replay.c)
target_link_libraries(vf3nativedisplayreal PRIVATE vf3core)
target_include_directories(vf3nativedisplayreal PRIVATE src)
add_executable(vf3nativetickdisplayab tests/tick_display_ab.c)
target_link_libraries(vf3nativetickdisplayab PRIVATE vf3core)
target_include_directories(vf3nativetickdisplayab PRIVATE src)
add_executable(vf3nativepolyclipwalk tests/poly_clip_walk_native_replay.c)
target_link_libraries(vf3nativepolyclipwalk PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepolyclipwalk PRIVATE src/fight src/native)
add_executable(vf3nativepolyclipreal tests/poly_clip_real_replay.c)
target_link_libraries(vf3nativepolyclipreal PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepolyclipreal PRIVATE src src/fight src/native)
add_executable(vf3nativetriangleclipwalk tests/triangle_clip_walk_native_replay.c)
target_link_libraries(vf3nativetriangleclipwalk PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetriangleclipwalk PRIVATE src/fight src/native)
add_executable(vf3nativedisplaynodem3 tests/display_node_m3_native_replay.c)
target_link_libraries(vf3nativedisplaynodem3 PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaynodem3 PRIVATE src/fight src/native)
add_executable(vf3nativedisplaynodem2 tests/display_node_m2_native_replay.c)
target_link_libraries(vf3nativedisplaynodem2 PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaynodem2 PRIVATE src/fight src/native)
add_executable(vf3nativedisplaynodeoracle tests/display_node_oracle_replay.c)
target_link_libraries(vf3nativedisplaynodeoracle PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedisplaynodeoracle PRIVATE src)
add_executable(vf3nativetristrip tests/tri_strip_native_replay.c)
target_link_libraries(vf3nativetristrip PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetristrip PRIVATE src/fight src/native)
add_executable(vf3nativepushram tests/push_ram_native_replay.c)
target_link_libraries(vf3nativepushram PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepushram PRIVATE src/fight src/native)
add_executable(vf3nativepointwrap tests/point_wrap_native_replay.c)
target_link_libraries(vf3nativepointwrap PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepointwrap PRIVATE src/fight src/native)
add_executable(vf3nativeposepost tests/pose_post_native_replay.c)
target_link_libraries(vf3nativeposepost PRIVATE vf3core vf3nativeview vf3assetpack)
target_include_directories(vf3nativeposepost PRIVATE src/fight src/native)
add_executable(vf3nativeposechain tests/pose_chain_native_replay.c)
target_link_libraries(vf3nativeposechain PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposechain PRIVATE src/fight src/native)
add_executable(vf3nativeposeblend tests/pose_blend_native_replay.c)
target_link_libraries(vf3nativeposeblend PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposeblend PRIVATE src/fight src/native)
add_executable(vf3nativecapsulechain tests/capsule_chain_native_replay.c)
target_link_libraries(vf3nativecapsulechain PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecapsulechain PRIVATE src/fight src/native)
add_executable(vf3nativebodycapsule tests/body_capsule_native_replay.c)
target_link_libraries(vf3nativebodycapsule PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebodycapsule PRIVATE src/fight src/native)
add_executable(vf3nativehitboxoverlap tests/hitbox_overlap_native_replay.c)
target_link_libraries(vf3nativehitboxoverlap PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativehitboxoverlap PRIVATE src/fight src/native)
add_executable(vf3nativechainframes tests/chain_frames_native_replay.c)
target_link_libraries(vf3nativechainframes PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativechainframes PRIVATE src/fight src/native)
add_executable(vf3nativeglyphcache tests/glyph_cache_native_replay.c)
target_link_libraries(vf3nativeglyphcache PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeglyphcache PRIVATE src/fight src/native)
add_executable(vf3nativemaxwalk tests/max_walk_native_replay.c)
target_link_libraries(vf3nativemaxwalk PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemaxwalk PRIVATE src/fight src/native)
add_executable(vf3nativescenewalk tests/scene_walk_native_replay.c)
target_link_libraries(vf3nativescenewalk PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativescenewalk PRIVATE src/fight src/native)
add_executable(vf3nativeslotclaim tests/slot_claim_native_replay.c)
target_link_libraries(vf3nativeslotclaim PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeslotclaim PRIVATE src/fight src/native)
add_executable(vf3nativetableprobe tests/table_probe_native_replay.c)
target_link_libraries(vf3nativetableprobe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetableprobe PRIVATE src/fight src/native)
add_executable(vf3nativecounterselect tests/counter_select_native_replay.c)
target_link_libraries(vf3nativecounterselect PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecounterselect PRIVATE src/fight src/native)
add_executable(vf3nativebytecolor tests/byte_color_native_replay.c)
target_link_libraries(vf3nativebytecolor PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebytecolor PRIVATE src/fight src/native)
add_executable(vf3nativetenppfill tests/tenpp_fill_native_replay.c)
target_link_libraries(vf3nativetenppfill PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetenppfill PRIVATE src/fight src/native)
add_executable(vf3nativefdiv tests/fdiv_native_replay.c)
target_link_libraries(vf3nativefdiv PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefdiv PRIVATE src/fight src/native)
add_executable(vf3nativevmucmdname tests/vmu_cmd_name_native_replay.c)
target_link_libraries(vf3nativevmucmdname PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevmucmdname PRIVATE src/fight src/native)
add_executable(vf3nativemidpointangles tests/midpoint_angles_native_replay.c)
target_link_libraries(vf3nativemidpointangles PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemidpointangles PRIVATE src/fight src/native)
add_executable(vf3nativebitalloc tests/bit_alloc_native_replay.c)
target_link_libraries(vf3nativebitalloc PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebitalloc PRIVATE src/fight src/native)
add_executable(vf3nativecountleading tests/count_leading_native_replay.c)
target_link_libraries(vf3nativecountleading PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecountleading PRIVATE src/fight src/native)
add_executable(vf3nativewordcopy tests/word_copy_native_replay.c)
target_link_libraries(vf3nativewordcopy PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativewordcopy PRIVATE src/fight src/native)
add_executable(vf3nativenegatecopy tests/negate_copy_native_replay.c)
target_link_libraries(vf3nativenegatecopy PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativenegatecopy PRIVATE src/fight src/native)
add_executable(vf3nativestrlen tests/strlen_native_replay.c)
target_link_libraries(vf3nativestrlen PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestrlen PRIVATE src/fight src/native)
add_executable(vf3nativerecordflag40 tests/record_flag40_native_replay.c)
target_link_libraries(vf3nativerecordflag40 PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecordflag40 PRIVATE src/fight src/native)
add_executable(vf3nativesceneclearflag tests/scene_clear_flag_native_replay.c)
target_link_libraries(vf3nativesceneclearflag PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesceneclearflag PRIVATE src/fight src/native)
add_executable(vf3nativematrixio tests/matrix_io_native_replay.c)
target_link_libraries(vf3nativematrixio PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixio PRIVATE src/fight src/native)
add_executable(vf3nativematrixcopy tests/matrix_copy_native_replay.c)
target_link_libraries(vf3nativematrixcopy PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixcopy PRIVATE src/fight src/native)
add_executable(vf3nativematrixscale tests/matrix_scale_native_replay.c)
target_link_libraries(vf3nativematrixscale PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixscale PRIVATE src/fight src/native)
add_executable(vf3nativematrixpush tests/matrix_push_native_replay.c)
target_link_libraries(vf3nativematrixpush PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixpush PRIVATE src/fight src/native)
add_executable(vf3nativematrixpop tests/matrix_pop_native_replay.c)
target_link_libraries(vf3nativematrixpop PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixpop PRIVATE src/fight src/native)
add_executable(vf3nativematrixloadwxyz tests/matrix_load_wxyz_native_replay.c)
target_link_libraries(vf3nativematrixloadwxyz PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixloadwxyz PRIVATE src/fight src/native)
add_executable(vf3nativememfill tests/mem_fill_native_replay.c)
target_link_libraries(vf3nativememfill PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativememfill PRIVATE src/fight src/native)
add_executable(vf3nativexfstore tests/xf_store_native_replay.c)
target_link_libraries(vf3nativexfstore PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativexfstore PRIVATE src/fight src/native)
add_executable(vf3nativematrixsettranslation tests/matrix_set_translation_native_replay.c)
target_link_libraries(vf3nativematrixsettranslation PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixsettranslation PRIVATE src/fight src/native)
add_executable(vf3nativexmtrxidentity tests/xmtrx_identity_native_replay.c)
target_link_libraries(vf3nativexmtrxidentity PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativexmtrxidentity PRIVATE src/fight src/native)
add_executable(vf3nativexmtrxtranspose tests/xmtrx_transpose_native_replay.c)
target_link_libraries(vf3nativexmtrxtranspose PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativexmtrxtranspose PRIVATE src/fight src/native)
add_executable(vf3nativenegaterun tests/negate_run_native_replay.c)
target_link_libraries(vf3nativenegaterun PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativenegaterun PRIVATE src/fight src/native)
add_executable(vf3nativefloattoshort tests/float_to_short_native_replay.c)
target_link_libraries(vf3nativefloattoshort PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefloattoshort PRIVATE src/fight src/native)
add_executable(vf3nativetriwinding tests/tri_winding_native_replay.c)
target_link_libraries(vf3nativetriwinding PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetriwinding PRIVATE src/fight src/native)
add_executable(vf3nativeterrainquad tests/terrain_quad_test_native_replay.c)
target_link_libraries(vf3nativeterrainquad PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainquad PRIVATE src/fight src/native)
add_executable(vf3nativeopdispatch tests/matrix_op_dispatch_native_replay.c)
target_link_libraries(vf3nativeopdispatch PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeopdispatch PRIVATE src/fight src/native)
add_executable(vf3nativeuncached tests/uncached_call_native_replay.c)
target_link_libraries(vf3nativeuncached PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeuncached PRIVATE src/fight src/native)
add_executable(vf3nativegdstub tests/gd_service_stub_native_replay.c)
target_link_libraries(vf3nativegdstub PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativegdstub PRIVATE src/fight src/native)
add_executable(vf3nativetablegetter tests/table_getter_native_replay.c)
target_link_libraries(vf3nativetablegetter PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetablegetter PRIVATE src/fight src/native)
add_executable(vf3nativenodequery tests/node_query_native_replay.c)
target_link_libraries(vf3nativenodequery PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativenodequery PRIVATE src/fight src/native)
add_executable(vf3nativenodehandler tests/node_handler_native_replay.c)
target_link_libraries(vf3nativenodehandler PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativenodehandler PRIVATE src/fight src/native)
add_executable(vf3nativerecordmatch tests/record_match_native_replay.c)
target_link_libraries(vf3nativerecordmatch PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativerecordmatch PRIVATE src/fight src/native)
add_executable(vf3nativerecordlookup tests/record_lookup_native_replay.c)
target_link_libraries(vf3nativerecordlookup PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativerecordlookup PRIVATE src/fight src/native)
add_executable(vf3nativebytesink tests/byte_sink_native_replay.c)
target_link_libraries(vf3nativebytesink PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativebytesink PRIVATE src/fight src/native)
add_executable(vf3nativegatedispatch tests/gate_dispatch_native_replay.c)
target_link_libraries(vf3nativegatedispatch PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativegatedispatch PRIVATE src/fight src/native)
add_executable(vf3nativeslotpass tests/slot_pass_native_replay.c)
target_link_libraries(vf3nativeslotpass PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeslotpass PRIVATE src/fight src/native)
add_executable(vf3nativeidbytes tests/id_bytes_submit_native_replay.c)
target_link_libraries(vf3nativeidbytes PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeidbytes PRIVATE src/fight src/native)
add_executable(vf3nativetextcursor tests/text_cursor_native_replay.c)
target_link_libraries(vf3nativetextcursor PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetextcursor PRIVATE src/fight src/native)
add_executable(vf3nativenodepass tests/node_pass_native_replay.c)
target_link_libraries(vf3nativenodepass PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativenodepass PRIVATE src/fight src/native)
add_executable(vf3nativescenelink tests/scene_link_native_replay.c)
target_link_libraries(vf3nativescenelink PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativescenelink PRIVATE src/fight src/native)
add_executable(vf3nativeframecall tests/frame_call_native_replay.c)
target_link_libraries(vf3nativeframecall PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeframecall PRIVATE src/fight src/native)
add_executable(vf3nativesceneslot tests/scene_slot_native_replay.c)
target_link_libraries(vf3nativesceneslot PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativesceneslot PRIVATE src/fight src/native)
add_executable(vf3nativehandlerlist tests/handler_list_native_replay.c)
target_link_libraries(vf3nativehandlerlist PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativehandlerlist PRIVATE src/fight src/native)
add_executable(vf3nativetimecode tests/timecode_digits_native_replay.c)
target_link_libraries(vf3nativetimecode PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetimecode PRIVATE src/fight src/native)
add_executable(vf3nativequeueflush tests/queue_flush_native_replay.c)
target_link_libraries(vf3nativequeueflush PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativequeueflush PRIVATE src/fight src/native)
add_executable(vf3nativerecordwalk tests/record_state_walk_native_replay.c)
target_link_libraries(vf3nativerecordwalk PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativerecordwalk PRIVATE src/fight src/native)
add_executable(vf3nativeslotscan tests/slot_scan_native_replay.c)
target_link_libraries(vf3nativeslotscan PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeslotscan PRIVATE src/fight src/native)
add_executable(vf3nativecallstackarg tests/call_stack_arg_native_replay.c)
target_link_libraries(vf3nativecallstackarg PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativecallstackarg PRIVATE src/fight src/native)
add_executable(vf3nativetramp3ecb0 tests/trampoline_3ecb0_native_replay.c)
target_link_libraries(vf3nativetramp3ecb0 PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetramp3ecb0 PRIVATE src/fight src/native)
add_executable(vf3nativetrampa7662 tests/trampoline_a7662_native_replay.c)
target_link_libraries(vf3nativetrampa7662 PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetrampa7662 PRIVATE src/fight src/native)
add_executable(vf3nativegdstatus tests/gd_status_wrapper_native_replay.c)
target_link_libraries(vf3nativegdstatus PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativegdstatus PRIVATE src/fight src/native)
add_executable(vf3nativeloadercheck tests/loader_check_dispatch_native_replay.c)
target_link_libraries(vf3nativeloadercheck PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeloadercheck PRIVATE src/fight src/native)
add_executable(vf3nativeloaderdispatch tests/loader_dispatch_5238_native_replay.c)
target_link_libraries(vf3nativeloaderdispatch PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativeloaderdispatch PRIVATE src/fight src/native)
add_executable(vf3nativegdexec tests/gd_exec_server_wrapper_native_replay.c)
target_link_libraries(vf3nativegdexec PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativegdexec PRIVATE src/fight src/native)
add_executable(vf3nativevtable tests/vtable_trampoline_native_replay.c)
target_link_libraries(vf3nativevtable PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativevtable PRIVATE src/fight src/native)
add_executable(vf3nativetasksched tests/task_sched_native_replay.c)
target_link_libraries(vf3nativetasksched PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetasksched PRIVATE src/fight src/native)
add_executable(vf3nativetickdriver tests/fight_tick_driver_native_replay.c)
target_link_libraries(vf3nativetickdriver PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativetickdriver PRIVATE src/fight src/native)
add_executable(vf3nativemotionstate tests/motion_state_exec_native_replay.c)
target_link_libraries(vf3nativemotionstate PRIVATE vf3core vf3nativeview vf3nativegame)
target_include_directories(vf3nativemotionstate PRIVATE src/fight src/native)
add_executable(vf3nativevecshift tests/vec_shift_native_replay.c)
target_link_libraries(vf3nativevecshift PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevecshift PRIVATE src/fight src/native)
add_executable(vf3nativecolorpack tests/color_pack_native_replay.c)
target_link_libraries(vf3nativecolorpack PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecolorpack PRIVATE src/fight src/native)
add_executable(vf3nativeatanturn tests/atan_turn_native_replay.c)
target_link_libraries(vf3nativeatanturn PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeatanturn PRIVATE src/fight src/native)
add_executable(vf3nativecornerfan tests/corner_fan_native_replay.c)
target_link_libraries(vf3nativecornerfan PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecornerfan PRIVATE src/fight src/native)
add_executable(vf3nativeatantable tests/atan_table_native_replay.c)
target_link_libraries(vf3nativeatantable PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeatantable PRIVATE src/fight src/native)
add_executable(vf3nativesincos tests/sin_cos_native_replay.c)
target_link_libraries(vf3nativesincos PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesincos PRIVATE src/fight src/native)
add_executable(vf3nativevecoffset tests/vec_offset_native_replay.c)
target_link_libraries(vf3nativevecoffset PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevecoffset PRIVATE src/fight src/native)
add_executable(vf3nativevec3sub tests/vec3_sub_native_replay.c)
target_link_libraries(vf3nativevec3sub PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevec3sub PRIVATE src/fight src/native)
add_executable(vf3nativevecaddpair tests/vec_add_pair_native_replay.c)
target_link_libraries(vf3nativevecaddpair PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevecaddpair PRIVATE src/fight src/native)
add_executable(vf3nativeterrainflat tests/terrain_flat_native_replay.c)
target_link_libraries(vf3nativeterrainflat PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainflat PRIVATE src/fight src/native)
add_executable(vf3nativeterrainwrap tests/terrain_wrap_native_replay.c)
target_link_libraries(vf3nativeterrainwrap PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainwrap PRIVATE src/fight src/native)
add_executable(vf3nativescaledvecadd tests/scaled_vec_add_native_replay.c)
target_link_libraries(vf3nativescaledvecadd PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativescaledvecadd PRIVATE src/fight src/native)
add_executable(vf3nativesegmentdelta tests/segment_delta_native_replay.c)
target_link_libraries(vf3nativesegmentdelta PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesegmentdelta PRIVATE src/fight src/native)
add_executable(vf3nativeveclerp21 tests/vec_lerp21_native_replay.c)
target_link_libraries(vf3nativeveclerp21 PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeveclerp21 PRIVATE src/fight src/native)
add_executable(vf3nativeextentflip tests/extent_flip_native_replay.c)
target_link_libraries(vf3nativeextentflip PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeextentflip PRIVATE src/fight src/native)
add_executable(vf3nativeextentlist tests/extent_list_native_replay.c)
target_link_libraries(vf3nativeextentlist PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeextentlist PRIVATE src/fight src/native)
add_executable(vf3nativerecordrun tests/record_run_native_replay.c)
target_link_libraries(vf3nativerecordrun PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecordrun PRIVATE src/fight src/native)
add_executable(vf3nativepassprep tests/pass_prep_native_replay.c)
target_link_libraries(vf3nativepassprep PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepassprep PRIVATE src/fight src/native)
add_executable(vf3nativematrixconcatpair tests/matrix_concat_pair_native_replay.c)
target_link_libraries(vf3nativematrixconcatpair PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixconcatpair PRIVATE src/fight src/native)
add_executable(vf3nativematrixpremul tests/matrix_premul_native_replay.c)
target_link_libraries(vf3nativematrixpremul PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixpremul PRIVATE src/fight src/native)
add_executable(vf3nativematrixconcat tests/matrix_concat_native_replay.c)
target_link_libraries(vf3nativematrixconcat PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixconcat PRIVATE src/fight src/native)
add_executable(vf3nativematrixconcatsave tests/matrix_concat_save_native_replay.c)
target_link_libraries(vf3nativematrixconcatsave PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixconcatsave PRIVATE src/fight src/native)
add_executable(vf3nativerotationxmtrx tests/rotation_xmtrx_native_replay.c)
target_link_libraries(vf3nativerotationxmtrx PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerotationxmtrx PRIVATE src/fight src/native)
add_executable(vf3nativexformvector tests/xform_vector_native_replay.c)
target_link_libraries(vf3nativexformvector PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativexformvector PRIVATE src/fight src/native)
add_executable(vf3nativematrixinvertscaled tests/matrix_invert_scaled_native_replay.c)
target_link_libraries(vf3nativematrixinvertscaled PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixinvertscaled PRIVATE src/fight src/native)
add_executable(vf3nativeworldreset tests/world_reset_native_replay.c)
target_link_libraries(vf3nativeworldreset PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeworldreset PRIVATE src/fight src/native)
add_executable(vf3nativebonetransforms tests/bone_transforms_native_replay.c)
target_link_libraries(vf3nativebonetransforms PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebonetransforms PRIVATE src/fight src/native)
add_executable(vf3nativeaxisangle tests/axis_angle_matrix_native_replay.c)
target_link_libraries(vf3nativeaxisangle PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeaxisangle PRIVATE src/fight src/native)
add_executable(vf3nativeedgeprobe tests/edge_probe_native_replay.c)
target_link_libraries(vf3nativeedgeprobe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeedgeprobe PRIVATE src/fight src/native)
add_executable(vf3nativematrixrotatesc tests/matrix_rotate_sc_native_replay.c)
target_link_libraries(vf3nativematrixrotatesc PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixrotatesc PRIVATE src/fight src/native)
add_executable(vf3nativematrixrotatez tests/matrix_rotate_z_native_replay.c)
target_link_libraries(vf3nativematrixrotatez PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixrotatez PRIVATE src/fight src/native)
add_executable(vf3nativematrixrotatex tests/matrix_rotate_x_native_replay.c)
target_link_libraries(vf3nativematrixrotatex PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixrotatex PRIVATE src/fight src/native)
add_executable(vf3nativematrixrotatey tests/matrix_rotate_y_native_replay.c)
target_link_libraries(vf3nativematrixrotatey PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixrotatey PRIVATE src/fight src/native)
add_executable(vf3nativevertexclassify tests/vertex_classify_native_replay.c)
target_link_libraries(vf3nativevertexclassify PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexclassify PRIVATE src/fight src/native)
add_executable(vf3nativevertexlit tests/vertex_lit_native_replay.c)
target_link_libraries(vf3nativevertexlit PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexlit PRIVATE src/fight src/native)
add_executable(vf3nativestripvertexlit tests/strip_vertex_lit_native_replay.c)
target_link_libraries(vf3nativestripvertexlit PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestripvertexlit PRIVATE src/fight src/native)
add_executable(vf3nativestriplight tests/strip_light_native_replay.c)
target_link_libraries(vf3nativestriplight PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestriplight PRIVATE src/fight src/native)
add_executable(vf3nativematrixtranslateby tests/matrix_translate_by_native_replay.c)
target_link_libraries(vf3nativematrixtranslateby PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixtranslateby PRIVATE src/fight src/native)
add_executable(vf3nativematrixinvertrigid tests/matrix_invert_rigid_native_replay.c)
target_link_libraries(vf3nativematrixinvertrigid PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixinvertrigid PRIVATE src/fight src/native)
add_executable(vf3nativeaxisextract tests/axis_extract_native_replay.c)
target_link_libraries(vf3nativeaxisextract PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeaxisextract PRIVATE src/fight src/native)
add_executable(vf3nativeprojectverts tests/project_verts_native_replay.c)
target_link_libraries(vf3nativeprojectverts PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeprojectverts PRIVATE src/fight src/native)
add_executable(vf3nativecachewbstub tests/cache_wb_stub_native_replay.c)
target_link_libraries(vf3nativecachewbstub PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecachewbstub PRIVATE src/fight src/native)
add_executable(vf3nativeemptyrts tests/empty_rts_native_replay.c)
target_link_libraries(vf3nativeemptyrts PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeemptyrts PRIVATE src/fight src/native)
add_executable(vf3nativematrixframe tests/matrix_frame_native_replay.c)
target_link_libraries(vf3nativematrixframe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixframe PRIVATE src/fight src/native)
add_executable(vf3nativepolyheadersq tests/poly_header_sq_native_replay.c)
target_link_libraries(vf3nativepolyheadersq PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepolyheadersq PRIVATE src/fight src/native)
add_executable(vf3nativequadstrip tests/quad_strip_native_replay.c)
target_link_libraries(vf3nativequadstrip PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativequadstrip PRIVATE src/fight src/native)
add_executable(vf3nativeclipneartriangle tests/clip_near_triangle_native_replay.c)
target_link_libraries(vf3nativeclipneartriangle PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeclipneartriangle PRIVATE src/fight src/native)
add_executable(vf3nativeclipedge tests/clip_edge_native_replay.c)
target_link_libraries(vf3nativeclipedge PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeclipedge PRIVATE src/fight src/native)
add_executable(vf3nativeclipemitslot tests/clip_emit_slot_native_replay.c)
target_link_libraries(vf3nativeclipemitslot PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeclipemitslot PRIVATE src/fight src/native)
add_executable(vf3nativevertexemitring tests/vertex_emit_ring_native_replay.c)
target_link_libraries(vf3nativevertexemitring PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexemitring PRIVATE src/fight src/native)
add_executable(vf3nativeframecounterstep tests/frame_counter_step_native_replay.c)
target_link_libraries(vf3nativeframecounterstep PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeframecounterstep PRIVATE src/fight src/native)
add_executable(vf3nativememmove tests/mem_move_native_replay.c)
target_link_libraries(vf3nativememmove PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativememmove PRIVATE src/fight src/native)
add_executable(vf3nativedivhelpers tests/div_helpers_native_replay.c)
target_link_libraries(vf3nativedivhelpers PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativedivhelpers PRIVATE src/fight src/native)
add_executable(vf3nativeaimstep tests/aim_step_native_replay.c)
target_link_libraries(vf3nativeaimstep PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeaimstep PRIVATE src/fight src/native)
add_executable(vf3nativeformatint tests/format_int_native_replay.c)
target_link_libraries(vf3nativeformatint PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeformatint PRIVATE src/fight src/native)
add_executable(vf3nativequadnode tests/quad_node_native_replay.c)
target_link_libraries(vf3nativequadnode PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativequadnode PRIVATE src/fight src/native)
add_executable(vf3nativemotionstatecheck tests/motion_state_check_native_replay.c)
target_link_libraries(vf3nativemotionstatecheck PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemotionstatecheck PRIVATE src/fight src/native)
add_executable(vf3nativepointerchase tests/pointer_chase_native_replay.c)
target_link_libraries(vf3nativepointerchase PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepointerchase PRIVATE src/fight src/native)
add_executable(vf3nativeclampcell tests/clamp_cell_native_replay.c)
target_link_libraries(vf3nativeclampcell PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeclampcell PRIVATE src/fight src/native)
add_executable(vf3nativequeueops tests/queue_ops_native_replay.c)
target_link_libraries(vf3nativequeueops PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativequeueops PRIVATE src/fight src/native)
add_executable(vf3nativepoolalloc tests/pool_alloc_native_replay.c)
target_link_libraries(vf3nativepoolalloc PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepoolalloc PRIVATE src/fight src/native)
add_executable(vf3nativespriterectb tests/sprite_rect_b_native_replay.c)
target_link_libraries(vf3nativespriterectb PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativespriterectb PRIVATE src/fight src/native)
add_executable(vf3nativespriterecta tests/sprite_rect_a_native_replay.c)
target_link_libraries(vf3nativespriterecta PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativespriterecta PRIVATE src/fight src/native)
add_executable(vf3nativespritequad tests/sprite_quad_native_replay.c)
target_link_libraries(vf3nativespritequad PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativespritequad PRIVATE src/fight src/native)
add_executable(vf3nativetexcelload tests/tex_cell_load_native_replay.c)
target_link_libraries(vf3nativetexcelload PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetexcelload PRIVATE src/fight src/native)
add_executable(vf3nativepushoffset tests/push_offset_native_replay.c)
target_link_libraries(vf3nativepushoffset PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepushoffset PRIVATE src/fight src/native)
add_executable(vf3nativefloatblend tests/float_blend_native_replay.c)
target_link_libraries(vf3nativefloatblend PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefloatblend PRIVATE src/fight src/native)
add_executable(vf3nativerecordstateget tests/record_state_get_native_replay.c)
target_link_libraries(vf3nativerecordstateget PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecordstateget PRIVATE src/fight src/native)
add_executable(vf3nativevertexwriter tests/vertex_writer_native_replay.c)
target_link_libraries(vf3nativevertexwriter PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexwriter PRIVATE src/fight src/native)
add_executable(vf3nativevertexemit tests/vertex_emit_native_replay.c)
target_link_libraries(vf3nativevertexemit PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexemit PRIVATE src/fight src/native)
add_executable(vf3nativevertexemitsq tests/vertex_emit_sq_native_replay.c)
target_link_libraries(vf3nativevertexemitsq PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexemitsq PRIVATE src/fight src/native)
add_executable(vf3nativecolorunpack tests/color_unpack_native_replay.c)
target_link_libraries(vf3nativecolorunpack PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecolorunpack PRIVATE src/fight src/native)
add_executable(vf3nativeterrainplanehit tests/terrain_plane_hit_native_replay.c)
add_executable(vf3nativeterrainregion tests/terrain_region_native_replay.c)
target_link_libraries(vf3nativeterrainregion PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainregion PRIVATE src/fight src/native)
add_executable(vf3nativeterrainext tests/terrain_ext_native_replay.c)
target_link_libraries(vf3nativeterrainext PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainext PRIVATE src/fight src/native)
add_executable(vf3nativesphereresolve tests/sphere_resolve_native_replay.c)
target_link_libraries(vf3nativesphereresolve PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativesphereresolve PRIVATE src/fight src/native)
add_executable(vf3nativespheresegment tests/sphere_segment_native_replay.c)
target_link_libraries(vf3nativespheresegment PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativespheresegment PRIVATE src/fight src/native)
add_executable(vf3nativepointcontact tests/point_contact_native_replay.c)
target_link_libraries(vf3nativepointcontact PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepointcontact PRIVATE src/fight src/native)
add_executable(vf3nativeterrainheight tests/terrain_height_native_replay.c)
target_link_libraries(vf3nativeterrainheight PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainheight PRIVATE src/fight src/native)
add_executable(vf3nativeterrainprobe tests/terrain_probe_native_replay.c)
target_link_libraries(vf3nativeterrainprobe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainprobe PRIVATE src/fight src/native)
add_executable(vf3nativexformpoint tests/xform_point_native_replay.c)
target_link_libraries(vf3nativexformpoint PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativexformpoint PRIVATE src/fight src/native)
add_executable(vf3nativematrixwrappers tests/matrix_wrappers_native_replay.c)
target_link_libraries(vf3nativematrixwrappers PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativematrixwrappers PRIVATE src/fight src/native)
add_executable(vf3nativerotateeuler tests/rotate_euler_native_replay.c)
target_link_libraries(vf3nativerotateeuler PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerotateeuler PRIVATE src/fight src/native)
add_executable(vf3nativevec3load tests/vec3_load_native_replay.c)
target_link_libraries(vf3nativevec3load PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevec3load PRIVATE src/fight src/native)
add_executable(vf3nativeposeblendfull tests/pose_blend_full_native_replay.c)
target_link_libraries(vf3nativeposeblendfull PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeposeblendfull PRIVATE src/fight src/native)
add_executable(vf3nativestatechecker tests/state_checker_native_replay.c)
target_link_libraries(vf3nativestatechecker PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestatechecker PRIVATE src/fight src/native)
add_executable(vf3nativecallseqda1e tests/call_seq_da1e_native_replay.c)
target_link_libraries(vf3nativecallseqda1e PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecallseqda1e PRIVATE src/fight src/native)
add_executable(vf3nativerootorientation tests/root_orientation_native_replay.c)
target_link_libraries(vf3nativerootorientation PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerootorientation PRIVATE src/fight src/native)
add_executable(vf3nativevertexlight tests/vertex_light_native_replay.c)
target_link_libraries(vf3nativevertexlight PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativevertexlight PRIVATE src/fight src/native)
add_executable(vf3nativerendercallback tests/render_callback_native_replay.c)
target_link_libraries(vf3nativerendercallback PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerendercallback PRIVATE src/fight src/native)
add_executable(vf3nativeunittriple tests/unit_triple_native_replay.c)
target_link_libraries(vf3nativeunittriple PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeunittriple PRIVATE src/fight src/native)
target_link_libraries(vf3nativeterrainplanehit PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeterrainplanehit PRIVATE src/fight src/native)
add_executable(vf3nativepackexpand tests/pack_expand_native_replay.c)
target_link_libraries(vf3nativepackexpand PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepackexpand PRIVATE src/fight src/native)
add_executable(vf3nativemodeindex tests/mode_index_native_replay.c)
target_link_libraries(vf3nativemodeindex PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemodeindex PRIVATE src/fight src/native)
add_executable(vf3nativetablegrow tests/table_grow_native_replay.c)
target_link_libraries(vf3nativetablegrow PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativetablegrow PRIVATE src/fight src/native)
add_executable(vf3nativebytedecode tests/byte_decode_native_replay.c)
target_link_libraries(vf3nativebytedecode PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebytedecode PRIVATE src/fight src/native)
add_executable(vf3nativestateadvance tests/state_advance_native_replay.c)
target_link_libraries(vf3nativestateadvance PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestateadvance PRIVATE src/fight src/native)
add_executable(vf3nativerangeinit tests/range_init_native_replay.c)
target_link_libraries(vf3nativerangeinit PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerangeinit PRIVATE src/fight src/native)
add_executable(vf3nativeclamp_pair tests/clamp_pair_native_replay.c)
target_link_libraries(vf3nativeclamp_pair PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeclamp_pair PRIVATE src/fight src/native)
add_executable(vf3nativecounter_advance tests/counter_advance_native_replay.c)
target_link_libraries(vf3nativecounter_advance PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativecounter_advance PRIVATE src/fight src/native)
add_executable(vf3nativerecord_kind tests/record_kind_native_replay.c)
target_link_libraries(vf3nativerecord_kind PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecord_kind PRIVATE src/fight src/native)
add_executable(vf3nativerecord_copy tests/record_copy_native_replay.c)
target_link_libraries(vf3nativerecord_copy PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerecord_copy PRIVATE src/fight src/native)
add_executable(vf3nativestatus_flags tests/status_flags_native_replay.c)
target_link_libraries(vf3nativestatus_flags PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestatus_flags PRIVATE src/fight src/native)
add_executable(vf3nativeentry_copy tests/entry_copy_native_replay.c)
target_link_libraries(vf3nativeentry_copy PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeentry_copy PRIVATE src/fight src/native)
add_executable(vf3nativefloat_table tests/float_table_native_replay.c)
target_link_libraries(vf3nativefloat_table PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefloat_table PRIVATE src/fight src/native)
add_executable(vf3nativestate_flag tests/state_flag_native_replay.c)
target_link_libraries(vf3nativestate_flag PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestate_flag PRIVATE src/fight src/native)
add_executable(vf3nativerange_flag tests/range_flag_native_replay.c)
target_link_libraries(vf3nativerange_flag PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativerange_flag PRIVATE src/fight src/native)
add_executable(vf3nativepair_verdict tests/pair_verdict_native_replay.c)
target_link_libraries(vf3nativepair_verdict PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativepair_verdict PRIVATE src/fight src/native)
add_executable(vf3nativescale_step tests/scale_step_native_replay.c)
target_link_libraries(vf3nativescale_step PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativescale_step PRIVATE src/fight src/native)
add_executable(vf3nativefloat_scale tests/float_scale_native_replay.c)
target_link_libraries(vf3nativefloat_scale PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativefloat_scale PRIVATE src/fight src/native)
add_executable(vf3nativeband_probe tests/band_probe_native_replay.c)
target_link_libraries(vf3nativeband_probe PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativeband_probe PRIVATE src/fight src/native)
add_executable(vf3nativemove_cap tests/move_cap_native_replay.c)
target_link_libraries(vf3nativemove_cap PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativemove_cap PRIVATE src/fight src/native)
add_executable(vf3nativebyte_decode tests/byte_decode_native_replay.c)
target_link_libraries(vf3nativebyte_decode PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativebyte_decode PRIVATE src/fight src/native)
add_executable(vf3nativenode_rotate tests/node_rotate_native_replay.c)
target_link_libraries(vf3nativenode_rotate PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativenode_rotate PRIVATE src/fight src/native)
add_executable(vf3nativestate_ladder tests/state_ladder_native_replay.c)
target_link_libraries(vf3nativestate_ladder PRIVATE vf3core vf3nativeview)
target_include_directories(vf3nativestate_ladder PRIVATE src/fight src/native)

option(VF3_ASSET_BUNDLE "Pack extracted game data for the native C port" ON)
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
# asset archive; keep it disjoint from vf3sdl and vf3core above.
if (VF3_NATIVE_PORT)
    add_library(vf3dtpkplayer STATIC src/media/dtpk_player.c
        src/sys/aica_mixer.c src/sys/aica_model.c)
    target_include_directories(vf3dtpkplayer PUBLIC src/media PRIVATE src)
    target_link_libraries(vf3dtpkplayer PRIVATE vf3nativegame)
    add_executable(vf3port src/host/native_port_sdl3.c src/host/native_port_audio.c
        src/host/native_port_assets.c src/host/native_port_title_assets.c src/host/native_port_title_scene.c
        src/host/native_port_input.c src/host/native_port_moves.c src/host/native_port_options.c
        src/host/native_port_presentation.c
        src/host/native_port_hud.c src/host/native_port_sprites.c
        src/host/native_port_title_card.c src/host/native_port_menu.c src/host/native_port_select.c
        src/host/native_port_engine.c src/host/native_port_engine_play.c
        src/host/native_port_sound.c
        src/host/native_port_engine_ai.c src/host/native_port_engine_moves.c)
    # vf3core is the translated retail fight tick, which runs the fight whose
    # memory snapshot is at hand (docs/re/port_engine.md).
    target_link_libraries(vf3port PRIVATE vf3nativeview vf3assetpack vf3dtpkplayer vf3core)
    add_executable(vf3engineai tests/engine_ai_replay.c src/host/native_port_engine.c
        src/host/native_port_engine_ai.c src/host/native_port_engine_moves.c)
    target_include_directories(vf3engineai PRIVATE src src/host)
    target_link_libraries(vf3engineai PRIVATE vf3nativeview vf3core)
    add_executable(vf3motionpairaudit tools/native_motion_pair_audit.c src/host/native_port_assets.c)
    target_include_directories(vf3motionpairaudit PRIVATE src/host)
    target_link_libraries(vf3motionpairaudit PRIVATE vf3nativeview vf3assetpack)
    add_executable(vf3nativeinputtest tests/native_port_input_replay.c src/host/native_port_input.c)
    target_include_directories(vf3nativeinputtest PRIVATE src/host)
    target_link_libraries(vf3nativeinputtest PRIVATE vf3nativeview)
    add_executable(vf3nativeaudiotest tests/native_port_audio_replay.c src/host/native_port_audio.c)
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
        if (VF3_TITLE_HEAD_CAPTURE)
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

add_executable(vf3ta tests/ta_decode.c src/render/ta.c)
target_link_libraries(vf3ta PRIVATE vf3core)
add_executable(vf3introdispatch tests/intro_dispatch_replay.c)
target_link_libraries(vf3introdispatch PRIVATE vf3core)
add_executable(vf3scenesrtail tests/scene_sr_tail_replay.c)
target_link_libraries(vf3scenesrtail PRIVATE vf3core)
add_executable(vf3objectvtbldispatch tests/object_vtbl_dispatch_replay.c)
target_link_libraries(vf3objectvtbldispatch PRIVATE vf3core)
add_executable(vf3sceneclear tests/scene_clear_replay.c)
target_link_libraries(vf3sceneclear PRIVATE vf3core)
add_executable(vf3matrixopjump tests/matrix_op_jump_replay.c)
target_link_libraries(vf3matrixopjump PRIVATE vf3core)
add_executable(vf3scenevalidate tests/scene_validate_replay.c)
target_link_libraries(vf3scenevalidate PRIVATE vf3core)
add_executable(vf3sceneboxgrow tests/scene_box_grow_replay.c)
target_link_libraries(vf3sceneboxgrow PRIVATE vf3core)
add_executable(vf3introaicadispatch tests/intro_aica_dispatch_probe.c)
target_link_libraries(vf3introaicadispatch PRIVATE vf3core)

# The PVR2 model: rasterise a captured TA command stream against the
# reference's own PVR2 state.
add_executable(vf3pvr tests/pvr2_render.c src/render/pvr2.c src/render/pvr2_device.c
               src/render/pvr2_texture.c src/render/ta.c)
target_link_libraries(vf3pvr PRIVATE vf3core)

add_executable(vf3frameevents tests/frame_events_replay.c src/sys/frame_events.c)
target_link_libraries(vf3frameevents PRIVATE vf3core)

# What a captured TA command stream draws: the primitives, their textures and
# what the VRAM holds at the texture's address.
add_executable(vf3tainfo tests/ta_inspect.c src/render/ta.c)
target_link_libraries(vf3tainfo PRIVATE vf3core)

add_executable(vf3test tests/mt_oracle.c)

add_executable(vf3frame tests/frame_replay.c)
target_link_libraries(vf3frame PRIVATE vf3core)

add_executable(vf3vm tests/mt_vm_interp.c src/fight/mt_play.c)

add_executable(vf3loop tests/mainloop_replay.c)
target_link_libraries(vf3loop PRIVATE vf3core)

add_executable(vf3libutil tests/libutil_replay.c)
target_link_libraries(vf3libutil PRIVATE vf3core)

add_executable(vf3boot src/boot_sim.c)
target_link_libraries(vf3boot PRIVATE vf3core)
add_executable(vf3gdrom tests/gdrom_hle_test.c src/sys/gdrom_hle.c src/sys/bios_syscall.c)
target_include_directories(vf3gdrom PRIVATE src)

add_executable(vf3asicirq tests/asic_irq_test.c src/sys/asic_irq.c)
target_include_directories(vf3asicirq PRIVATE src)

add_executable(vf3sh4sr tests/sh4_sr_test.c)
target_link_libraries(vf3sh4sr PRIVATE vf3core)

add_executable(vf3sh4irq tests/sh4_irq_test.c)
target_link_libraries(vf3sh4irq PRIVATE vf3core)

add_executable(vf3guestbus tests/guest_bus_test.c)
target_link_libraries(vf3guestbus PRIVATE vf3core)

add_executable(vf3irqroute tests/irq_route_test.c)
target_link_libraries(vf3irqroute PRIVATE vf3core)
add_executable(vf3irqhost tests/irq_host_test.c src/host/irq_host.c)
target_link_libraries(vf3irqhost PRIVATE vf3core)

add_executable(vf3taskvm tests/taskvm_replay.c)
target_link_libraries(vf3taskvm PRIVATE vf3core)

add_executable(vf3dl tests/dl_replay.c)
target_link_libraries(vf3dl PRIVATE vf3core)

add_executable(vf3walker tests/walker_replay.c)
target_link_libraries(vf3walker PRIVATE vf3core)

add_executable(vf3mtmount tests/mtmount_replay.c)
target_link_libraries(vf3mtmount PRIVATE vf3core)

add_executable(vf3orient2 tests/orient2_replay.c)
target_link_libraries(vf3orient2 PRIVATE vf3core)

add_executable(vf3poly tests/poly_classify_replay.c)
target_link_libraries(vf3poly PRIVATE vf3core)

# Shared oracle .cases runner: add_port_test(<target> <test-source>)
function(add_port_test tname src)
  add_executable(${tname} ${src})
  target_link_libraries(${tname} PRIVATE vf3core)
  target_include_directories(${tname} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
endfunction()

add_port_test(vf3scalemap tests/scalemap_replay.c)
# the REIOS GD-ROM service: the BIOS vector must be answered by the drive that
# is attached to the run, not by the idle model (docs/re/gd_service.md)
add_port_test(vf3gdservice tests/gd_service_replay.c)
# the host's pad must reach the guest in the Maple wire's format (the button
# bits and the analog axes)
add_port_test(vf3mapleinput tests/maple_input_replay.c)
target_sources(vf3mapleinput PRIVATE src/host/pad_script.c)
# the AICA's register file: the fields the game's driver programs, decoded the
# way the hardware does (docs/re/aica_audio_model.md)
add_port_test(vf3aica tests/aica_model_replay.c)
# the AICA's mixer: the 64 channels into PCM, against the reference's own
# frames (docs/re/aica_audio_model.md)
add_port_test(vf3aicamixer tests/aica_mixer_replay.c)
# the AICA's sound CPU: the ARM7TDMI interpreter runs the game's own sound
# firmware to its INIT publication (docs/re/aica_audio_model.md)
add_port_test(vf3arm7 tests/arm7_replay.c)
# the chip around it: the timers, the e68k latch, the SCI/MCI registers and
# the firmware's own INIT publication (docs/re/aica_audio_model.md)
add_port_test(vf3aicaarm tests/aica_arm_replay.c)
# the host's own render loop against the reference's PCM: the same function
# the SDL3 port feeds its stream, seeded and stepped with the replay armed
add_port_test(vf3aicanative tests/aica_native_replay.c)
# the host's live (non-replay) loop: the ARM7 interpreter seeded from the
# reference savestate re-runs the firmware from the same PC
add_port_test(vf3aicalive tests/aica_live_replay.c)
add_port_test(vf3maplookup tests/maplookup_replay.c)
add_port_test(vf3meshnode tests/mesh_node_replay.c)
add_port_test(vf3d0fa tests/d0fa_replay.c)
add_port_test(vf3c788 tests/c788_replay.c)
add_port_test(vf3tailcall tests/tailcall_replay.c)
add_port_test(vf3walker2 tests/walker2_replay.c)
add_port_test(vf3fvecadd tests/fvecadd_replay.c)
add_port_test(vf3fvectail tests/fvectail_replay.c)
add_port_test(vf3fcmpsel tests/fcmpsel_replay.c)
add_port_test(vf3fdivker tests/fdivker_replay.c)
add_port_test(vf3fpucb tests/fpucb_replay.c)
add_port_test(vf3af734 tests/af734_replay.c)
add_port_test(vf3afb76 tests/afb76_replay.c)
add_port_test(vf3fminmax tests/fminmax_replay.c)
add_port_test(vf3tailpath tests/tailpath_replay.c)
add_port_test(vf3g78044 tests/g78044_replay.c)
add_port_test(vf3g77e4e tests/g77e4e_replay.c)
add_port_test(vf3f076c00 tests/f076c00_replay.c)
add_port_test(vf3c678e tests/c678e_replay.c)
add_port_test(vf3fvecmix2 tests/fvecmix2_replay.c)
add_port_test(vf3fvecnorm070x tests/fvecnorm070x_replay.c)
add_port_test(vf3fvecnorm070a84 tests/fvecnorm070a84_replay.c)
add_port_test(vf3fvecnorm070120 tests/fvecnorm070120_replay.c)
add_port_test(vf3fvecnorm07030c tests/fvecnorm07030c_replay.c)
add_port_test(vf3fvecnorm070cf0 tests/fvecnorm070cf0_replay.c)
add_port_test(vf3fvecmix0706c4 tests/fvecmix0706c4_replay.c)
add_port_test(vf3fvecmix070852 tests/fvecmix070852_replay.c)
add_port_test(vf3fvecmix070832 tests/fvecmix070832_replay.c)
add_port_test(vf3scaler3 tests/scaler3_replay.c)
add_port_test(vf3frameseq tests/frameseq_replay.c)
add_port_test(vf3cntup tests/cntup_replay.c)
add_port_test(vf3cbefc tests/cbefc_replay.c)
add_port_test(vf3f040f1e tests/f040f1e_replay.c)
add_port_test(vf3f0747d8 tests/f0747d8_replay.c)
add_port_test(vf3f096258 tests/f096258_replay.c)
add_port_test(vf3fd9ec tests/d9ec_replay.c)
add_port_test(vf3matrix tests/matrix_kernel_replay.c)
add_port_test(vf3fpu tests/sh4_fpu_replay.c)
# the MXCSR path of sh4_fpu.c against its <fenv.h> path, on random operands
add_port_test(vf3fpumxcsr tests/sh4_fpu_mxcsr_replay.c)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(tests/sh4_fpu_mxcsr_replay.c PROPERTIES
      COMPILE_OPTIONS "-frounding-math;-ffp-contract=off")
endif()
# chained ticks of the translated engine from a local snapshot (built on demand:
# cmake --build <dir> --target vf3enginesoak)
add_port_test(vf3enginesoak tests/engine_soak.c)
set_target_properties(vf3enginesoak PROPERTIES EXCLUDE_FROM_ALL TRUE)
add_port_test(vf3matrixfamily tests/matrix_family_replay.c)
add_executable(vf3tick tests/tick_replay.c)
target_link_libraries(vf3tick PRIVATE vf3core)
add_executable(vf3tickmix tests/tick_mixed.c)
target_link_libraries(vf3tickmix PRIVATE vf3core)
add_port_test(vf3driverqueue tests/driver_queue_replay.c)
add_port_test(vf3statehelpers tests/state_helpers_replay.c)
add_port_test(vf3recordwalk tests/record_state_walk_replay.c)
add_port_test(vf3matrixop tests/matrix_op_dispatch_replay.c)
add_port_test(vf3vtable tests/vtable_trampoline_replay.c)
add_port_test(vf3recordmatch tests/record_match_replay.c)
add_port_test(vf3recordlookup tests/record_lookup_replay.c)
add_port_test(vf3tablegetter tests/table_getter_replay.c)
add_port_test(vf3nodequery tests/node_query_replay.c)
add_port_test(vf3nodehandler tests/node_handler_replay.c)
add_port_test(vf3halfwordframe tests/halfword_frame_replay.c)
add_port_test(vf3statusflags tests/status_flags_replay.c)
add_port_test(vf3tablegrow tests/table_grow_replay.c)
add_port_test(vf3rangeflag tests/range_flag_replay.c)
add_port_test(vf3counteradvance tests/counter_advance_replay.c)
add_port_test(vf3bytedecode tests/byte_decode_replay.c)
add_port_test(vf3noderotate tests/node_rotate_replay.c)
add_port_test(vf3scalestep tests/scale_step_replay.c)
add_port_test(vf3recordcopy tests/record_copy_replay.c)
add_port_test(vf3floatblend tests/float_blend_replay.c)
add_port_test(vf3floattable tests/float_table_replay.c)
add_port_test(vf3modeindex tests/mode_index_replay.c)
add_port_test(vf3rangeinit tests/range_init_replay.c)
add_port_test(vf3entrycopy tests/entry_copy_replay.c)
add_port_test(vf3clamppair tests/clamp_pair_replay.c)
add_port_test(vf3movecap tests/move_cap_replay.c)
add_port_test(vf3bandprobe tests/band_probe_replay.c)
add_port_test(vf3pairverdict tests/pair_verdict_replay.c)
add_port_test(vf3stateadvance tests/state_advance_replay.c)
add_port_test(vf3stateladder tests/state_ladder_replay.c)
add_port_test(vf3stateresolve tests/state_resolve_replay.c)
add_port_test(vf3stateresolveoracle tests/state_resolve_oracle.c)
add_port_test(vf3staterotate tests/state_rotate_replay.c)
add_port_test(vf3uncachedcall tests/uncached_call_replay.c)
add_port_test(vf3loadercheckdispatch tests/loader_check_dispatch_replay.c)
add_port_test(vf3staterotateoracle tests/state_rotate_oracle.c)
add_port_test(vf3queueops tests/queue_ops_replay.c)
add_port_test(vf3queueopsoracle tests/queue_ops_oracle.c)
add_port_test(vf3packexpand tests/pack_expand_replay.c)
add_port_test(vf3packexpandoracle tests/pack_expand_oracle.c)
add_port_test(vf3stateflag tests/state_flag_replay.c)
add_port_test(vf3stateflagoracle tests/state_flag_oracle.c)
add_port_test(vf3bitalloc tests/bit_alloc_replay.c)
add_port_test(vf3bitallocoracle tests/bit_alloc_oracle.c)
add_port_test(vf3vmucmdname tests/vmu_cmd_name_replay.c)
add_port_test(vf3fdiv tests/fdiv_replay.c)
add_port_test(vf3fdivoracle tests/fdiv_oracle.c)
add_port_test(vf3tableprobe tests/table_probe_replay.c)
add_executable(vf3cpuai tests/cpu_ai_replay.c)
target_link_libraries(vf3cpuai PRIVATE vf3core vf3nativeview)
target_include_directories(vf3cpuai PRIVATE src/fight src/native)
add_executable(vf3movescript tests/move_script_replay.c)
target_link_libraries(vf3movescript PRIVATE vf3core vf3nativeview)
target_include_directories(vf3movescript PRIVATE src/fight src/native)
add_executable(vf3arcade tests/arcade_replay.c tests/arcade_setup_ref.c)
target_link_libraries(vf3arcade PRIVATE vf3core vf3nativeview)
target_include_directories(vf3arcade PRIVATE src src/fight src/native)
add_executable(vf3movetask tests/move_task_replay.c)
target_link_libraries(vf3movetask PRIVATE vf3core vf3nativeview)
target_include_directories(vf3movetask PRIVATE src/fight src/native)
add_executable(vf3recoveryframes tests/recovery_frames_replay.c)
target_link_libraries(vf3recoveryframes PRIVATE vf3core vf3nativeview)
target_include_directories(vf3recoveryframes PRIVATE src/fight src/native)
add_executable(vf3motionphase tests/motion_phase_replay.c)
target_link_libraries(vf3motionphase PRIVATE vf3core vf3nativeview)
target_include_directories(vf3motionphase PRIVATE src/fight src/native)
add_executable(vf3motioninstall tests/motion_install_replay.c)
target_link_libraries(vf3motioninstall PRIVATE vf3core vf3nativeview)
target_include_directories(vf3motioninstall PRIVATE src/fight src/native)
add_executable(vf3motionadvance tests/motion_advance_replay.c)
target_link_libraries(vf3motionadvance PRIVATE vf3core vf3nativeview)
target_include_directories(vf3motionadvance PRIVATE src/fight src/native)
add_executable(vf3pairflags tests/pair_flags_replay.c)
target_link_libraries(vf3pairflags PRIVATE vf3core vf3nativeview)
target_include_directories(vf3pairflags PRIVATE src/fight src/native)
add_executable(vf3bodypush tests/body_push_replay.c)
target_link_libraries(vf3bodypush PRIVATE vf3core vf3nativeview)
target_include_directories(vf3bodypush PRIVATE src/fight src/native)
add_executable(vf3retailmotion tests/retail_motion_replay.c)
target_link_libraries(vf3retailmotion PRIVATE vf3core vf3nativeview)
target_include_directories(vf3retailmotion PRIVATE src/fight src/native)
add_port_test(vf3tableprobeoracle tests/table_probe_oracle.c)
add_port_test(vf3tenppfill tests/tenpp_fill_replay.c)
add_port_test(vf3tenppfilloracle tests/tenpp_fill_oracle.c)
add_port_test(vf3counterselect tests/counter_select_replay.c)
add_port_test(vf3counterselectoracle tests/counter_select_oracle.c)
add_port_test(vf3bytecolor tests/byte_color_replay.c)
add_port_test(vf3bytecolororacle tests/byte_color_oracle.c)
add_port_test(vf3maxwalk tests/max_walk_replay.c)
add_port_test(vf3maxwalkoracle tests/max_walk_oracle.c)
add_port_test(vf3scenewalk tests/scene_walk_replay.c)
add_port_test(vf3scenewalkoracle tests/scene_walk_oracle.c)
add_port_test(vf3slotclaim tests/slot_claim_replay.c)
add_port_test(vf3rootorientation tests/root_orientation_replay.c)
add_port_test(vf3rootorientationoracle tests/root_orientation_oracle.c)
add_port_test(vf3aimmidpoints tests/aim_midpoints_replay.c)
add_port_test(vf3aimmidpointsoracle tests/aim_midpoints_oracle.c)
add_port_test(vf3midpointangles tests/midpoint_angles_replay.c)
add_port_test(vf3midpointanglesoracle tests/midpoint_angles_oracle.c)
add_port_test(vf3poseorch tests/pose_orchestration_replay.c)
add_port_test(vf3slotclaimoracle tests/slot_claim_oracle.c)
add_port_test(vf3recordkind tests/record_kind_replay.c)
add_port_test(vf3recordkindoracle tests/record_kind_oracle.c)
add_port_test(vf3d452 tests/d452_replay.c)
add_port_test(vf3bootmix tests/bootmix_helper_replay.c)
add_port_test(vf3f9f9a8 tests/f9f9a8_replay.c)
add_port_test(vf3f9f354 tests/f9f354_replay.c)
add_port_test(vf3f9f6fc tests/f9f6fc_replay.c)
add_port_test(vf3f9f6dc tests/f9f6dc_replay.c)
add_port_test(vf3cc148 tests/cc148_replay.c)
add_port_test(vf3c5dbe tests/c5dbe_replay.c)
add_port_test(vf3b10aa tests/b10aa_replay.c)
add_port_test(vf3c6ec4 tests/c6ec4_replay.c)
add_port_test(vf3g06f6f8 tests/g06f6f8_replay.c)
add_port_test(vf3g782ea tests/g782ea_replay.c)
add_port_test(vf3posepost tests/pose_post_replay.c)
add_port_test(vf3floatscale tests/float_scale_replay.c)

add_executable(vf3vecpush tests/vecpush_replay.c)
target_link_libraries(vf3vecpush PRIVATE vf3core)
