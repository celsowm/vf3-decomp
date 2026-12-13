/* Every ported entry the matrix-family dispatch chain can route.  The
 * chain lives in matrix_family.c; this is the manifest it switches on. */
#ifndef VF3_FIGHT_MATRIX_FAMILY_CHAIN_H
#define VF3_FIGHT_MATRIX_FAMILY_CHAIN_H

#include "fight/matrix_family.h"

int vf3_clip_strip_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_clip_strip_writers_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_clip_strip_writers_adapter_contains(uint32_t);
int vf3_selection_unlock_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_input_transition_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_replay_transition_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_pair_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_action_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_orientation_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_round_decision_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_result_statistics_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_result_record_entry_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_survey_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_survey_adapter_contains(uint32_t);
int vf3_tenpp_leaf_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_leaf_adapter_contains(uint32_t);
int vf3_tenpp_complex_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_complex_adapter_contains(uint32_t);
int vf3_tenpp_acceptance_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_acceptance_adapter_contains(uint32_t);
int vf3_tenpp_planned_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_planned_adapter_contains(uint32_t);
int vf3_tenpp_large_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_large_adapter_contains(uint32_t);
int vf3_tenpp_recovery_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_recovery_adapter_contains(uint32_t);
int vf3_tenpp_expanded_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_expanded_adapter_contains(uint32_t);
int vf3_sweep_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_sweep_adapter_contains(uint32_t);
int vf3_advance_closure_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_closure_adapter_contains(uint32_t);
int vf3_advance_worker_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_worker_adapter_contains(uint32_t);
int vf3_advance_leaf_ranked_more_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_leaf_ranked_more_adapter_contains(uint32_t);
int vf3_advance_leaf_ranked_remainder_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_leaf_ranked_remainder_adapter_contains(uint32_t);
int vf3_advance_05b20e_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_05b20e_adapter_contains(uint32_t);
int vf3_advance_dynamic_06129c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_resource_descriptor(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_descriptor_flags(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_entry_reset(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_commands(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_selector(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_static_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_controller_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_controller_adapter_contains(uint32_t);
int vf3_advance_render_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_vector_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_vector_adapter_contains(uint32_t);
int vf3_advance_record_render(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_config_editors(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_config_editors_contains(uint32_t);
int vf3_advance_client_wrappers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_state_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_input_controls(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_command_encoders(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channels_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_submission_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_style_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_dma_busy_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channel_check_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_dma_submit_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channel_setup_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_transfer_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_actor_clear_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_encoder_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t,int);
int vf3_audio_request_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t,int);
int vf3_audio_input_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_audio_fight_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_motion_frame_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_task_driver_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_task_driver_poll_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_yield_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_restore_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_retire_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_callback_select(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_resource_ranges(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_flag_command(vf3_matrix_state*,const vf3_ram_map*);
int vf3_percentage_aux_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_group_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_group_adapter_contains(uint32_t);
int vf3_motion_initialize_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_initialize_adapter_contains(uint32_t);
int vf3_motion_style_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_style_adapter_contains(uint32_t);
int vf3_percentage_aux_adapter_contains(uint32_t);
int vf3_percentage_family_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_percentage_family_adapter_contains(uint32_t);
int vf3_scene_indicator(vf3_matrix_state*,const vf3_ram_map*);
int vf3_random_fraction(vf3_matrix_state*,const vf3_ram_map*);
int vf3_resource_index_reset(vf3_matrix_state*,const vf3_ram_map*);
int vf3_texture_storage(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_texture_size_class(vf3_matrix_state*,const vf3_ram_map*);
int vf3_model_render_fields(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_vertex_weight_curve(vf3_matrix_state*,const vf3_ram_map*);
int vf3_weighted_vertex(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_record_pool_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_record_pool_adapter_contains(uint32_t);
int vf3_indexed_vertex_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_indexed_vertex_adapter_contains(uint32_t);
int vf3_object_pool_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_object_pool_adapter_contains(uint32_t);
int vf3_motion_model_selection(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_script_scale_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_script_position_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_descriptor_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_text_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_family_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_family_adapter_contains(uint32_t);
int vf3_target_extra_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_extra_adapter_contains(uint32_t);
int vf3_target_broad_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_broad_adapter_contains(uint32_t);
int vf3_target_extended_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_extended_adapter_contains(uint32_t);
int vf3_target_closure_step(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_closure_step_contains(uint32_t);
int vf3_target_scene_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_scene_adapter_contains(uint32_t);
int vf3_target_remaining_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_remaining_adapter_contains(uint32_t);
int vf3_target_retained_scene_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_retained_scene_adapter_contains(uint32_t);
int vf3_target_dependency_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_dependency_adapter_contains(uint32_t);
int vf3_target_record_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_record_adapter_contains(uint32_t);
int vf3_target_configuration_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_configuration_adapter_contains(uint32_t);
int vf3_target_action_selector_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_action_selector_adapter_contains(uint32_t);
int vf3_continuation_allocator_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_matrix_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_matrix_adapter_contains(uint32_t);
int vf3_advance_small_tail_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_small_tail_adapter_contains(uint32_t);
int vf3_advance_medium_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_medium_adapter_contains(uint32_t);
int vf3_advance_client_helper_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_client_helper_adapter_contains(uint32_t);
int vf3_advance_branch_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_branch_adapter_contains(uint32_t);

int vf3_controller_merge_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_controller_port_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_controller_secondary_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_geometry_angles_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_angle_wrap_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_packed_direction_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_clipped_vertices_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_project_point_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_polygon_hit_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_insert_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_frame_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_init_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_history_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_score_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_transition_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_settings_menu_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_render_lanes_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_history_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_history_scan_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_initializer_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_interpolate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_round_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_clip_triangle_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_plain_weight_vertex_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_clip_attributes_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_clock_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_replay_flow_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_history_run_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_end_predicate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_secondary_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_primary_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_logo_wait_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_demo_start_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_actor_activate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_demo_loop_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_event_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_current_set_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_method_enumerate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_flag_value_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_transfer_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_priv_tail_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_object_vtbl_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_matrix_op_jump_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_validate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_box_grow_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_buffer_prepare_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_line_invalidate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_frame_epilogue_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_range_maintenance_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_range_writeback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_dispatch_vector_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_event_object_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_method_dispatch_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_object_enumerate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_string_match_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_object_string_hash_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_initialize_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_retire_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_activate_predicate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_ready_marker_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_completion_status_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_wait_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_timed_boundary_effect_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_list_interpolate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_list_move_head_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cubic_channel_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_geometry_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_record_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_history_record_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_history_helpers_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_aggregate_frame_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_radial_wrapper_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_ring_bound_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_radial_bound_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_vector_sum_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_geometry_intersections_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_actor_table_apply_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_table_family_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_table_literal_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_motion_settle_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_command_retire_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_event_admission_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_size_profile_init_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_profile_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_profile_pair_c(vf3_matrix_state *,const vf3_ram_map *);
/* The seventh gap module (the bodies the fight scene runs and no earlier
 * module owns).  Declared here instead of in matrix_family.h: that header is
 * included by every generated adapter, and touching it rebuilds them all. */
int vf3_gap_b07_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b07_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* Second batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch2_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch2_adapter_contains(uint32_t);

/* Third batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch3_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch3_adapter_contains(uint32_t);

/* Fourth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch4_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch4_adapter_contains(uint32_t);

/* Fifth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch5_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch5_adapter_contains(uint32_t);

/* Sixth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch6_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch6_adapter_contains(uint32_t);

/* Seventh batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch7_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch7_adapter_contains(uint32_t);

/* Eighth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch8_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch8_adapter_contains(uint32_t);

/* Ninth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch9_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch9_adapter_contains(uint32_t);

/* Tenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch10_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch10_adapter_contains(uint32_t);

/* Eleventh batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch11_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch11_adapter_contains(uint32_t);

/* Twelfth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch12_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch12_adapter_contains(uint32_t);

/* Thirteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch13_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch13_adapter_contains(uint32_t);

/* Fourteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch14_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch14_adapter_contains(uint32_t);

/* Fifteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch15_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch15_adapter_contains(uint32_t);

/* 16th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch16_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch16_adapter_contains(uint32_t);

/* 17th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch17_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch17_adapter_contains(uint32_t);

/* 18th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch18_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch18_adapter_contains(uint32_t);

/* 19th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch19_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch19_adapter_contains(uint32_t);

/* 20th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch20_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch20_adapter_contains(uint32_t);

/* 21th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch21_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch21_adapter_contains(uint32_t);

/* 22th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch22_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch22_adapter_contains(uint32_t);

/* 23th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch23_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch23_adapter_contains(uint32_t);

/* 24th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch24_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch24_adapter_contains(uint32_t);

/* 25th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch25_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch25_adapter_contains(uint32_t);

/* 26th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch26_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch26_adapter_contains(uint32_t);

/* 27th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch27_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch27_adapter_contains(uint32_t);

/* 27th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch27_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch27_adapter_contains(uint32_t);

/* 28th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch28_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch28_adapter_contains(uint32_t);

/* 29th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch29_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch29_adapter_contains(uint32_t);

/* 30th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch30_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch30_adapter_contains(uint32_t);

/* 31th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch31_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch31_adapter_contains(uint32_t);

/* 32th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch32_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch32_adapter_contains(uint32_t);

/* 33th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch33_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch33_adapter_contains(uint32_t);

/* 34th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch34_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch34_adapter_contains(uint32_t);

/* 35th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch35_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch35_adapter_contains(uint32_t);

/* 36th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch36_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch36_adapter_contains(uint32_t);

/* 37th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch37_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch37_adapter_contains(uint32_t);

/* 38th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch38_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch38_adapter_contains(uint32_t);

/* 39th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch39_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch39_adapter_contains(uint32_t);

/* 40th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch40_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch40_adapter_contains(uint32_t);

/* 41th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch41_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch41_adapter_contains(uint32_t);

/* 42th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch42_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch42_adapter_contains(uint32_t);

/* 43th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch43_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch43_adapter_contains(uint32_t);

/* 44th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch44_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch44_adapter_contains(uint32_t);

/* 45th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch45_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch45_adapter_contains(uint32_t);

/* 46th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch46_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch46_adapter_contains(uint32_t);

/* 47th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch47_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch47_adapter_contains(uint32_t);

/* 48th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch48_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch48_adapter_contains(uint32_t);

/* 49th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch49_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch49_adapter_contains(uint32_t);

/* 50th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch50_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch50_adapter_contains(uint32_t);

/* 51th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch51_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch51_adapter_contains(uint32_t);

/* 52th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch52_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch52_adapter_contains(uint32_t);

/* 53th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch53_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch53_adapter_contains(uint32_t);

/* 54th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch54_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch54_adapter_contains(uint32_t);

/* 55th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch55_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch55_adapter_contains(uint32_t);

/* 56th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch56_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch56_adapter_contains(uint32_t);

/* 57th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch57_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch57_adapter_contains(uint32_t);

/* 58th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch58_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch58_adapter_contains(uint32_t);

/* 59th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch59_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch59_adapter_contains(uint32_t);

/* 60th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch60_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch60_adapter_contains(uint32_t);

/* 61th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch61_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch61_adapter_contains(uint32_t);

/* 62th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch62_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch62_adapter_contains(uint32_t);

/* 63th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch63_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch63_adapter_contains(uint32_t);

/* 64th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch64_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch64_adapter_contains(uint32_t);

/* 65th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch65_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch65_adapter_contains(uint32_t);

/* 66th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch66_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch66_adapter_contains(uint32_t);

/* 67th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch67_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch67_adapter_contains(uint32_t);

/* 68th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch68_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch68_adapter_contains(uint32_t);

/* 69th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch69_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch69_adapter_contains(uint32_t);

/* 70th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch70_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch70_adapter_contains(uint32_t);

/* 71th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch71_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch71_adapter_contains(uint32_t);

/* 72th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch72_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch72_adapter_contains(uint32_t);

/* 73th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch73_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch73_adapter_contains(uint32_t);

/* 74th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch74_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch74_adapter_contains(uint32_t);

/* 75th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch75_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch75_adapter_contains(uint32_t);

/* 76th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch76_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch76_adapter_contains(uint32_t);

/* 77th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch77_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch77_adapter_contains(uint32_t);

/* 78th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch78_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch78_adapter_contains(uint32_t);

/* 79th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch79_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch79_adapter_contains(uint32_t);

/* 80th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch80_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch80_adapter_contains(uint32_t);

/* 81th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch81_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch81_adapter_contains(uint32_t);

/* 82th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch82_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch82_adapter_contains(uint32_t);

/* 83th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch83_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch83_adapter_contains(uint32_t);

/* 84th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch84_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch84_adapter_contains(uint32_t);

/* 85th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch85_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch85_adapter_contains(uint32_t);

/* 86th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch86_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch86_adapter_contains(uint32_t);

/* 87th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch87_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch87_adapter_contains(uint32_t);

/* 88th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch88_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch88_adapter_contains(uint32_t);

/* 89th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch89_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch89_adapter_contains(uint32_t);

/* 90th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch90_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch90_adapter_contains(uint32_t);

/* 91th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch91_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch91_adapter_contains(uint32_t);

/* 92th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch92_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch92_adapter_contains(uint32_t);

/* 93th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch93_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch93_adapter_contains(uint32_t);

/* 94th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch94_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch94_adapter_contains(uint32_t);

/* 95th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch95_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch95_adapter_contains(uint32_t);

/* 96th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch96_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch96_adapter_contains(uint32_t);

/* 97th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch97_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch97_adapter_contains(uint32_t);

/* 98th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch98_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch98_adapter_contains(uint32_t);

/* 99th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch99_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch99_adapter_contains(uint32_t);

/* 100th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch100_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch100_adapter_contains(uint32_t);

/* 101th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch101_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch101_adapter_contains(uint32_t);

/* 102th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch102_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch102_adapter_contains(uint32_t);

/* 103th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch103_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch103_adapter_contains(uint32_t);

/* 104th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch104_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch104_adapter_contains(uint32_t);

/* 105th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch105_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch105_adapter_contains(uint32_t);

/* 106th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch106_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch106_adapter_contains(uint32_t);

/* 107th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch107_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch107_adapter_contains(uint32_t);

/* 108th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch108_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch108_adapter_contains(uint32_t);

/* 109th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch109_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch109_adapter_contains(uint32_t);

/* 110th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch110_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch110_adapter_contains(uint32_t);

/* 111th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch111_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch111_adapter_contains(uint32_t);

/* 112th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch112_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch112_adapter_contains(uint32_t);

/* 113th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch113_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch113_adapter_contains(uint32_t);

/* 114th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch114_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch114_adapter_contains(uint32_t);

/* 115th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch115_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch115_adapter_contains(uint32_t);

/* 116th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch116_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch116_adapter_contains(uint32_t);

/* 117th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch117_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch117_adapter_contains(uint32_t);

/* 118th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch118_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch118_adapter_contains(uint32_t);

/* 119th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch119_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch119_adapter_contains(uint32_t);

/* 120th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch120_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch120_adapter_contains(uint32_t);

/* 121th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch121_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch121_adapter_contains(uint32_t);

/* 122th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch122_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch122_adapter_contains(uint32_t);

/* 123th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch123_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch123_adapter_contains(uint32_t);

/* 124th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch124_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch124_adapter_contains(uint32_t);

/* 125th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch125_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch125_adapter_contains(uint32_t);

/* 126th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch126_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch126_adapter_contains(uint32_t);

/* 127th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch127_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch127_adapter_contains(uint32_t);

/* 128th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch128_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch128_adapter_contains(uint32_t);

/* 129th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch129_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch129_adapter_contains(uint32_t);

/* 130th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch130_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch130_adapter_contains(uint32_t);

/* 131th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch131_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch131_adapter_contains(uint32_t);

/* 132th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch132_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch132_adapter_contains(uint32_t);

/* 133th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch133_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch133_adapter_contains(uint32_t);

/* 134th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch134_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch134_adapter_contains(uint32_t);

/* 135th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch135_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch135_adapter_contains(uint32_t);

/* 136th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch136_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch136_adapter_contains(uint32_t);

/* 137th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch137_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch137_adapter_contains(uint32_t);

/* 138th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch138_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch138_adapter_contains(uint32_t);

/* 139th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch139_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch139_adapter_contains(uint32_t);

/* 140th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch140_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch140_adapter_contains(uint32_t);

/* 141th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch141_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch141_adapter_contains(uint32_t);

/* 142th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch142_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch142_adapter_contains(uint32_t);

/* 143th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch143_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch143_adapter_contains(uint32_t);

/* 144th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch144_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch144_adapter_contains(uint32_t);

/* 145th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch145_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch145_adapter_contains(uint32_t);

/* 146th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch146_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch146_adapter_contains(uint32_t);

/* 147th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch147_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch147_adapter_contains(uint32_t);

/* 148th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch148_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch148_adapter_contains(uint32_t);

/* 149th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch149_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch149_adapter_contains(uint32_t);

/* 150th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch150_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch150_adapter_contains(uint32_t);

/* 151th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch151_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch151_adapter_contains(uint32_t);

/* 152th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch152_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch152_adapter_contains(uint32_t);

/* 153th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch153_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch153_adapter_contains(uint32_t);

/* 154th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch154_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch154_adapter_contains(uint32_t);

/* 155th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch155_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch155_adapter_contains(uint32_t);

/* 156th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch156_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch156_adapter_contains(uint32_t);

/* 157th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch157_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch157_adapter_contains(uint32_t);

/* 158th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch158_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch158_adapter_contains(uint32_t);

/* 159th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch159_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch159_adapter_contains(uint32_t);

/* 160th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch160_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch160_adapter_contains(uint32_t);

/* 161th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch161_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch161_adapter_contains(uint32_t);

/* 162th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch162_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch162_adapter_contains(uint32_t);

/* 163th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch163_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch163_adapter_contains(uint32_t);

/* 164th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch164_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch164_adapter_contains(uint32_t);

/* 165th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch165_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch165_adapter_contains(uint32_t);

/* 166th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch166_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch166_adapter_contains(uint32_t);

/* 167th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch167_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch167_adapter_contains(uint32_t);

/* 168th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch168_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch168_adapter_contains(uint32_t);

/* 169th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch169_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch169_adapter_contains(uint32_t);

/* 170th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch170_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch170_adapter_contains(uint32_t);

/* 171th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch171_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch171_adapter_contains(uint32_t);

/* 172th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch172_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch172_adapter_contains(uint32_t);

/* 173th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch173_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch173_adapter_contains(uint32_t);

/* 174th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch174_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch174_adapter_contains(uint32_t);

/* 175th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch175_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch175_adapter_contains(uint32_t);

/* 176th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch176_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch176_adapter_contains(uint32_t);

/* 177th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch177_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch177_adapter_contains(uint32_t);

/* 178th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch178_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch178_adapter_contains(uint32_t);

/* 179th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch179_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch179_adapter_contains(uint32_t);

/* 180th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch180_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch180_adapter_contains(uint32_t);

/* 181th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch181_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch181_adapter_contains(uint32_t);

/* 182th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch182_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch182_adapter_contains(uint32_t);

/* 183th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch183_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch183_adapter_contains(uint32_t);

/* 184th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch184_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch184_adapter_contains(uint32_t);

/* 185th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch185_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch185_adapter_contains(uint32_t);

/* 186th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch186_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch186_adapter_contains(uint32_t);

/* 187th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch187_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch187_adapter_contains(uint32_t);

/* 188th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch188_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch188_adapter_contains(uint32_t);

/* 189th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch189_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch189_adapter_contains(uint32_t);

/* 190th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch190_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch190_adapter_contains(uint32_t);

/* 191th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch191_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch191_adapter_contains(uint32_t);

/* 192th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch192_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch192_adapter_contains(uint32_t);

/* 193th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch193_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch193_adapter_contains(uint32_t);

/* 194th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch194_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch194_adapter_contains(uint32_t);

/* 195th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch195_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch195_adapter_contains(uint32_t);

/* 196th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch196_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch196_adapter_contains(uint32_t);

/* 197th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch197_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch197_adapter_contains(uint32_t);

/* 198th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch198_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch198_adapter_contains(uint32_t);

/* 199th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch199_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch199_adapter_contains(uint32_t);

/* 200th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch200_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch200_adapter_contains(uint32_t);

/* 201th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch201_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch201_adapter_contains(uint32_t);

/* 202th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch202_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch202_adapter_contains(uint32_t);

/* 203th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch203_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch203_adapter_contains(uint32_t);

/* 204th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch204_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch204_adapter_contains(uint32_t);

/* 205th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch205_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch205_adapter_contains(uint32_t);

/* 206th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch206_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch206_adapter_contains(uint32_t);

/* 207th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch207_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch207_adapter_contains(uint32_t);

/* 208th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch208_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch208_adapter_contains(uint32_t);

/* 209th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch209_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch209_adapter_contains(uint32_t);

/* 210th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch210_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch210_adapter_contains(uint32_t);

/* 211th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch211_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch211_adapter_contains(uint32_t);

/* 212th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch212_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch212_adapter_contains(uint32_t);

/* 213th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch213_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch213_adapter_contains(uint32_t);

/* 214th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch214_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch214_adapter_contains(uint32_t);

/* 215th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch215_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch215_adapter_contains(uint32_t);

/* 216th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch216_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch216_adapter_contains(uint32_t);

/* 217th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch217_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch217_adapter_contains(uint32_t);

/* 218th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch218_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch218_adapter_contains(uint32_t);

/* 219th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch219_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch219_adapter_contains(uint32_t);

/* 220th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch220_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch220_adapter_contains(uint32_t);

/* 221th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch221_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch221_adapter_contains(uint32_t);

/* 222th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch222_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch222_adapter_contains(uint32_t);

/* 223th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch223_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch223_adapter_contains(uint32_t);

/* 224th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch224_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch224_adapter_contains(uint32_t);

/* 225th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch225_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch225_adapter_contains(uint32_t);

/* 226th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch226_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch226_adapter_contains(uint32_t);

/* 227th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch227_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch227_adapter_contains(uint32_t);

/* 228th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch228_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch228_adapter_contains(uint32_t);

/* 229th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch229_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch229_adapter_contains(uint32_t);

/* 230th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch230_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch230_adapter_contains(uint32_t);

/* 231th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch231_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch231_adapter_contains(uint32_t);

/* 232th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch232_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch232_adapter_contains(uint32_t);

/* 233th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch233_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch233_adapter_contains(uint32_t);

/* 234th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch234_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch234_adapter_contains(uint32_t);

/* 235th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch235_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch235_adapter_contains(uint32_t);

/* 236th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch236_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch236_adapter_contains(uint32_t);

/* 237th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch237_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch237_adapter_contains(uint32_t);

/* 238th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch238_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch238_adapter_contains(uint32_t);

/* 239th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch239_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch239_adapter_contains(uint32_t);

/* 240th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch240_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch240_adapter_contains(uint32_t);

/* 241th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch241_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch241_adapter_contains(uint32_t);

/* 242th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch242_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch242_adapter_contains(uint32_t);

/* 243th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch243_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch243_adapter_contains(uint32_t);

/* 244th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch244_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch244_adapter_contains(uint32_t);

/* 245th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch245_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch245_adapter_contains(uint32_t);

/* 246th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch246_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch246_adapter_contains(uint32_t);

/* 247th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch247_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch247_adapter_contains(uint32_t);

/* 248th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch248_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch248_adapter_contains(uint32_t);

/* 249th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch249_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch249_adapter_contains(uint32_t);

/* 250th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch250_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch250_adapter_contains(uint32_t);

/* 251th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch251_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch251_adapter_contains(uint32_t);

/* 252th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch252_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch252_adapter_contains(uint32_t);

/* 253th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch253_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch253_adapter_contains(uint32_t);

/* 254th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch254_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch254_adapter_contains(uint32_t);

/* 255th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch255_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch255_adapter_contains(uint32_t);

/* 256th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch256_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch256_adapter_contains(uint32_t);

/* 257th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch257_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch257_adapter_contains(uint32_t);

/* 258th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch258_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch258_adapter_contains(uint32_t);

/* 259th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch259_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch259_adapter_contains(uint32_t);

/* 260th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch260_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch260_adapter_contains(uint32_t);

/* 261th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch261_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch261_adapter_contains(uint32_t);

/* 262th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch262_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch262_adapter_contains(uint32_t);
int vf3_boot_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_boot_adapter_contains(uint32_t);
int vf3_boot_rte_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_boot_rte_adapter_contains(uint32_t);
/* The off-inventory entry the boot reached through a function pointer
 * (0x8C0AE97E): the Ghidra inventory never named it and no bsr points at it,
 * so the router had nowhere to send the call. */
int vf3_offinv_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_adapter_contains(uint32_t);
/* The second off-inventory entry the boot reached through a function pointer
 * (0x8C07AC6A). */
int vf3_offinv_b02_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b02_adapter_contains(uint32_t);
/* The third off-inventory entry the boot reached through a function pointer
 * (0x8C0AAEBA).  Five modules call it; none owned it. */
int vf3_offinv_b03_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b03_adapter_contains(uint32_t);
/* The fourth off-inventory entry, the one the boot reached with the pad's
 * button held down (0x8C0597BA). */
int vf3_offinv_b04_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b04_adapter_contains(uint32_t);

#endif
