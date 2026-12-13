/* Matrix stack, affine transforms and the dispatch chain over the
 * generated and hand-written adapters.  This source uses matrix/vector
 * loops; it neither decodes opcodes nor executes the ROM.  The guest's
 * memory view and register-bank plumbing are matrix_family_memory.c. */
#include "fight/matrix_family_internal.h"
#include "fight/matrix_family_chain.h"
#include "fight/family_hooks.h"

vf3_family_hook_fn vf3_family_override, vf3_family_missing, vf3_family_fail;
vf3_family_obs_fn vf3_family_enter, vf3_family_leave;
vf3_family_obs_fn vf3_family_tail_enter;
/* Alias handoff between the generated adapters.  The router masks the entry PC
 * to 29 bits, so the 0x0c/0x8c/0xac mirror the callee runs under is passed
 * out of band: the caller sets these two words before it hands control over. */
uint32_t vf3_matrix_call_alias=0u;
uint32_t vf3_matrix_call_alias_pc=0xffffffffu;

static int vf3_matrix_family_core(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    uint32_t audio_alias=(entry&0x80000000u)?0x8c000000u:0x0c000000u;
    const uint32_t raw_entry = entry;
    const uint32_t queue=0x0C19D2E4u;
    entry&=0x1FFFFFFFu;
    if(!vf3_fpu_supported(FPSCR)) return 0;
    /* A jsr through a null pointer traps on the SH-4.  The emulator records the
     * trap as the end of the specimen, so the C side has to treat the null
     * target as "the call landed and nothing else happened" instead of an
     * unimplemented helper (docs/re/remaining_work_plan.md, T1.5).
     *
     * The caller checks s->pc against the jsr's return address after the call
     * returns; leaving s->pc untouched would re-dispatch to the null target
     * forever.  The PR already holds that return address (the generated code
     * stores it before the call), so hand it back and let the call unwind. */
    if(entry==0u) { s->pc=s->v[16]&0x1FFFFFFFu; return 1; }
    if(entry==0x0c085ca4u) return vf3_profile_clear_c(s,ram);
    if(entry==0x0c095178u) return vf3_actor_profile_pair_c(s,ram);
    if(entry==0x0c0885c4u) return vf3_motion_settle_c(s,ram);
    if(entry==0x0c07b6f4u) return vf3_command_retire_c(s,ram);
    if(entry==0x0c08c054u) return vf3_event_admission_c(s,ram);
    if(entry==0x0c0860c2u) return vf3_size_profile_init_c(s,ram);
    switch(entry) {
    case 0x0c0a4664u: case 0x0c0a4d3cu: case 0x0c0a5758u:
    case 0x0c0a5b50u: case 0x0c0a5d98u: case 0x0c0a3e1eu:
    case 0x0c0a52ecu: case 0x0c0a4410u: case 0x0c0a423au:
    case 0x0c0a4b5eu: case 0x0c0a61fau: case 0x0c0a40acu:
    case 0x0c0a486eu: case 0x0c0a49e2u: case 0x0c0a4efcu:
    case 0x0c0a5068u: case 0x0c0a5f52u: case 0x0c0a609au:
        return vf3_actor_table_literal_c(entry,s,ram);
    default: break;
    }
    if(entry==0x0c0a575cu) return vf3_actor_table_apply_c(s,ram);
    if(entry==0x0c0a3242u||entry==0x0c0a3504u||entry==0x0c0a38aeu||entry==0x0c0a3af2u)
        return vf3_actor_table_family_c(entry,s,ram);
    if(entry==0x0c0993e0u) return vf3_scene_input_transition_c(s,ram);
    if(entry==0x0c099540u||entry==0x0c099560u) return vf3_scene_replay_transition_c(entry,s,ram);
    if(entry==0x0c0a91dau) return vf3_replay_pair_reset_c(s,ram);
    if(entry==0x0c0a92c8u) return vf3_replay_action_reset_c(s,ram);
    if(entry==0x0c0a9444u) return vf3_replay_orientation_reset_c(s,ram);
    if(entry==0x0c098c62u) {
        const uint32_t alias = vf3_matrix_call_alias_pc == entry
            ? vf3_matrix_call_alias : raw_entry;
        return vf3_scene_round_decision_c(s,ram,alias & 0xe0000000u);
    }
    if(entry==0x0c09d138u) return vf3_result_statistics_c(s,ram);
    if(entry==0x0c0698ecu) return vf3_result_record_entry_c(s,ram);
    if(entry==0x0c0c3210u) return vf3_selection_unlock_c(s,ram);
    if(entry==0x0c08a61cu) return vf3_scene_indicator(s,ram);
    if(entry==0x0c0c9d04u) return vf3_random_fraction(s,ram);
    if(entry==0x0c045e4eu || entry==0x0c0801deu)
        return vf3_advance_client_wrappers(entry,s,ram);
    if(entry==0x0c07abf8u) return vf3_resource_index_reset(s,ram);
    if(entry==0x0c0a8d58u || entry==0x0c0a8d5cu)
        return vf3_motion_descriptor_command(entry,s,ram);
    if(entry==0x0c0a94d0u) return vf3_motion_frame_c(s,ram,audio_alias);
    if(entry==0x0c09af6cu) return vf3_controller_merge_c(s,ram,audio_alias);
    if(entry==0x0c09b006u) return vf3_controller_port_c(s,ram,audio_alias);
    if(entry==0x0c09afc0u) return vf3_controller_secondary_c(s,ram,audio_alias);
    if(entry==0x0c0ca8c0u) return vf3_geometry_angles_c(s,ram,audio_alias);
    if(entry==0x0c09f6fcu) return vf3_angle_wrap_c(s,ram,audio_alias);
    if(entry==0x0c05865cu) return vf3_packed_direction_c(s,ram,audio_alias);
    if(entry==0x0c058a5cu) return vf3_clipped_vertices_c(s,ram,audio_alias);
    if(entry==0x0c03d9b0u) return vf3_project_point_c(s,ram,audio_alias);
    if(entry==0x0c06e056u) return vf3_polygon_hit_c(s,ram,audio_alias);
    if(entry==0x0c09fefeu) return vf3_scene_insert_c(s,ram);
    if(entry==0x0c0a0aecu) return vf3_contact_frame_c(s,ram);
    if(entry==0x0c0a07e4u) return vf3_contact_init_c(s,ram);
    if(entry==0x0c0c0bf4u) return vf3_contact_history_c(s,ram);
    if(entry==0x0c0a7be2u) return vf3_round_score_c(s,ram);
    if(entry==0x0c09a0a8u) return vf3_round_transition_c(s,ram);
    if(entry==0x0c0c95f4u) return vf3_settings_menu_c(s,ram);
    if(entry==0x0c05d424u) return vf3_render_lanes_c(s,ram);
    if(entry==0x0c0a87fcu) return vf3_replay_history_c(s,ram);
    if(entry==0x0c0a86acu) return vf3_history_scan_c(s,ram);
    if(entry==0x0c0a8e18u) return vf3_replay_callback_c(s,ram);
    if(entry==0x0c0a8370u) return vf3_replay_initializer_c(s,ram);
    if(entry==0x0c0a8f8cu) return vf3_replay_interpolate_c(s,ram);
    if(entry==0x0c098b3cu) return vf3_round_clock_c(s,ram);
    if(entry==0x0c099194u) return vf3_scene_replay_flow_c(s,ram);
    if(entry==0x0c091eb8u) return vf3_actor_history_run_c(s,ram);
    if(entry==0x0c097ff4u) return vf3_scene_end_predicate_c(s,ram);
    if(entry==0x0c0a8908u) return vf3_replay_round_clear_c(s,ram);
    if(entry==0x0c0968d0u) return vf3_scene_primary_dispatch_c(s,ram);
    if(entry==0x0c096d3cu) return vf3_scene_secondary_dispatch_c(s,ram);
    if(entry==0x0c096f70u) return vf3_intro_logo_wait_c(s,ram);
    if(entry==0x0c096f98u) return vf3_intro_demo_start_c(s,ram);
    if(entry==0x0c09690au) return vf3_intro_actor_activate_c(s,ram);
    if(entry==0x0c097040u) return vf3_intro_demo_loop_c(s,ram);
    if(entry==0x0c0c61a8u) return vf3_scene_event_dispatch_c(s,ram);
    if(entry==0x0c035c60u) return vf3_scene_object_dispatch_c(s,ram);
    if(entry==0x0c034848u) return vf3_scene_object_current_set_c(s,ram);
    if(entry==0x0c03513au) return vf3_scene_object_method_enumerate_c(s,ram);
    if(entry==0x0c0355cau) return vf3_scene_object_flag_value_c(s,ram);
    if(entry==0x0c0357bcu) return vf3_scene_object_transfer_c(s,ram);
    if(entry==0x0c096864u) return vf3_scene_priv_tail_c(s,ram);
    if(entry==0x0c035ca4u) return vf3_object_vtbl_dispatch_c(s,ram);
    if(entry==0x0c035bc6u) return vf3_scene_clear_c(s,ram);
    if(entry==0x0c0371e6u) return vf3_matrix_op_jump_c(s,ram);
    if(entry==0x0c035a4eu) return vf3_scene_validate_c(s,ram);
    if(entry==0x0c03571cu) return vf3_scene_box_grow_c(s,ram);
    if(entry==0x0c035bf2u) return vf3_scene_object_method_dispatch_c(s,ram,52);
    if(entry==0x0c035b32u) return vf3_scene_object_method_dispatch_c(s,ram,24);
    if(entry==0x0c04379cu) return vf3_scene_object_enumerate_c(s,ram);
    if(entry==0x0c0431dau) return vf3_scene_object_buffer_prepare_c(s,ram);
    if(entry==0x0c04308cu) return vf3_scene_dispatch_vector_c(s,ram);
    if(entry==0x0c0a7f5au) return vf3_scene_event_object_callback_c(s,ram);
    if(entry==0x0c050e8au) return vf3_cache_line_invalidate_c(s,ram);
    if(entry==0x0c050ee6u) return vf3_cache_range_maintenance_c(s,ram);
    if(entry==0x0c050c60u) return vf3_cache_range_writeback_c(s,ram);
    if(entry==0x0c0510b0u) return vf3_cache_frame_epilogue_c(s,ram);
    if(entry==0x0c043592u || entry==0x0c04356eu) return vf3_scene_object_string_match_c(s,ram,entry);
    if(entry==0x0c04360au) return vf3_scene_object_string_hash_c(s,ram);
    if(entry==0x0c0350deu) return vf3_scene_object_initialize_c(s,ram);
    if(entry==0x0c09705eu) return vf3_round_retire_c(s,ram);
    if(entry==0x0c096d5eu) return vf3_scene_activate_predicate_c(s,ram);
    if(entry==0x0c0a9244u||entry==0x0c0a926au) return vf3_replay_ready_marker_c(entry,s,ram);
    if(entry==0x0c0994fau||entry==0x0c099504u) return vf3_replay_completion_status_c(entry,s,ram);
    if(entry==0x0c0993e0u) return vf3_replay_wait_c(s,ram);
    if(entry==0x0c08acc0u) return vf3_timed_boundary_effect_c(s,ram);
    if(entry==0x0c08f632u) return vf3_list_interpolate_c(s,ram);
    if(entry==0x0c08f4aeu) return vf3_list_move_head_c(s,ram);
    if(entry==0x0c08f582u) return vf3_cubic_channel_c(s,ram);
    if(entry==0x0c087e04u) return vf3_geometry_callback_c(s,ram);
    if(entry==0x0c0570e0u || entry==0x0c057480u || entry==0x0c057860u ||
       entry==0x0c057c60u || entry==0x0c057fa0u)
        return vf3_clip_strip_c(entry,s,ram);
    if(vf3_clip_strip_writers_adapter_contains(entry))
        return vf3_clip_strip_writers_adapter(entry,s,ram);
    if(entry==0x0c05152cu||entry==0x0c051918u||entry==0x0c051c2cu||entry==0x0c051f50u||
       entry==0x0c05228cu||entry==0x0c0525c0u||entry==0x0c05291cu||entry==0x0c052c34u)
        return vf3_clip_triangle_c(entry,s,ram);
    if(entry==0x0c0a9036u) return vf3_replay_record_c(s,ram);
    if(entry==0x0c0a83c2u) return vf3_history_record_c(s,ram);
    if(entry==0x0c0c0ebau||entry==0x0c0c0f60u) return vf3_contact_history_helpers_c(entry,s,ram);
    if(entry==0x0c0a6dbau) return vf3_aggregate_frame_c(s,ram);
    if(entry==0x0c0cb65au) return vf3_radial_wrapper_c(s,ram,audio_alias);
    if(entry==0x0c0cb51eu) return vf3_ring_bound_c(s,ram,audio_alias);
    if(entry==0x0c0cb67au) return vf3_radial_bound_c(s,ram,audio_alias);
    if(entry==0x0c0a6ff8u) return vf3_vector_sum_c(s,ram,audio_alias);
    if(entry==0x0c0ca838u || entry==0x0c0ca894u)
        return vf3_geometry_intersections_c(entry,s,ram,audio_alias);
    /* Resource workers execute through the uncached 0x0c alias. Capture
     * inventory keys use 0x8c even for these original 0x0c invocations. */
    if(entry==0x0c04bd62u) return vf3_task_driver_c(s,ram,0x0c000000u);
    if(entry==0x0c053d7cu) return vf3_task_driver_poll_c(s,ram);
    if(s->task_driver && entry==0x0c054454u)
        return vf3_task_driver_restore_c(s,ram);
    if(s->task_driver && entry==0x0c04bc52u)
        return vf3_task_driver_retire_c(s,ram);
    if(s->task_driver && (entry==0x0c053d8cu || entry==0x0c04bd5eu || entry==0x0c04bd20u))
        return vf3_task_driver_yield_c(entry,s,ram);
    if(entry==0x0c0af37cu || entry==0x0c0af38cu)
        return vf3_script_position_command(entry,s,ram);
    if(entry==0x0c0af448u || entry==0x0c0af44eu || entry==0x0c0af608u || entry==0x0c0af610u)
        return vf3_script_scale_command(entry,s,ram);
    if(entry==0x0c05f28au || entry==0x0c05f294u)
        return vf3_texture_storage(entry,s,ram);
    if(entry==0x0c05f0b8u) return vf3_texture_size_class(s,ram);
    if(entry==0x0c09517au || entry==0x0c09518cu)
        return vf3_motion_model_selection(entry,s,ram);
    if(entry==0x0c09528cu || entry==0x0c0952a4u)
        return vf3_model_render_fields(entry,s,ram);
    if(entry==0x0c056c66u) return vf3_vertex_weight_curve(s,ram);
    if(entry==0x0c051b58u) return vf3_plain_weight_vertex_c(s,ram);
    if(entry==0x0c0517a0u||entry==0x0c0517b8u||entry==0x0c05174cu||
       entry==0x0c051ea0u||entry==0x0c051ecau||entry==0x0c051e4cu||
       entry==0x0c052518u||entry==0x0c052540u||entry==0x0c0524acu||
       entry==0x0c052b94u||entry==0x0c052bbau||entry==0x0c052b3cu||
       entry==0x0c052eb4u||entry==0x0c052ecau||entry==0x0c052e54u)
        return vf3_clip_attributes_c(entry,s,ram);
    if(entry==0x0c051b74u || entry==0x0c0521acu || entry==0x0c052824u)
        return vf3_weighted_vertex(entry,s,ram);
    if(vf3_record_pool_adapter_contains(entry))
        return vf3_record_pool_adapter(entry,s,ram);
    if(vf3_indexed_vertex_adapter_contains(entry))
        return vf3_indexed_vertex_adapter(entry,s,ram);
    if(vf3_object_pool_adapter_contains(entry))
        return vf3_object_pool_adapter(entry,s,ram);
    if(entry==0x0c059400u) return vf3_task_callback_select(entry,s,ram);
    if(entry==0x0c0af1a4u) return vf3_motion_flag_command(s,ram);
    if(entry==0x0c05caceu || entry==0x0c061ba8u || entry==0x0c05c90eu)
        return vf3_resource_ranges(entry,s,ram);
    if(entry==0x0c06c52au || entry==0x0c06cea2u)
        return vf3_task_text_command(entry,s,ram);
    if(vf3_motion_style_adapter_contains(entry))
        return vf3_motion_style_adapter(entry,s,ram);
    if(vf3_motion_initialize_adapter_contains(entry))
        return vf3_motion_initialize_adapter(entry,s,ram);
    if(vf3_motion_group_adapter_contains(entry))
        return vf3_motion_group_adapter(entry,s,ram);
    if(vf3_percentage_aux_adapter_contains(entry))
        return vf3_percentage_aux_adapter(entry,s,ram);
    if(vf3_percentage_family_adapter_contains(entry))
        return vf3_percentage_family_adapter(entry,s,ram);
    switch(entry) {
    case 0x0c040fa4: return vf3_audio_channels_c(s,ram);
    case 0x0c0c5d86: return vf3_audio_submission_c(s,ram);
    case 0x0c0ca05c: return vf3_audio_style_c(s,ram);
    case 0x0c04013c: return vf3_audio_dma_busy_c(s,ram);
    case 0x0c040154: return vf3_audio_channel_check_c(s,ram);
    case 0x0c0400c0: return vf3_audio_dma_submit_c(s,ram);
    case 0x0c040222: return vf3_audio_channel_setup_c(s,ram);
    case 0x0c0406b2: return vf3_audio_transfer_c(s,ram);
    case 0x0c098040: return vf3_audio_actor_clear_c(s,ram);
    case 0x0c040b7c: case 0x0c040b7e:
        return vf3_audio_encoder_c(s,ram,audio_alias,entry==0x0c040b7c);
    case 0x0c0c5c94: case 0x0c0c5ca2:
        return vf3_audio_request_c(s,ram,audio_alias,entry==0x0c0c5c94);
    case 0x0c0c9f54: return vf3_audio_input_c(s,ram,audio_alias);
    case 0x0c099060: return vf3_audio_fight_c(s,ram,audio_alias);
    case 0x0c040f1e:
    case 0x0c040c90: case 0x0c040c92: case 0x0c040d1c: case 0x0c040d20:
    case 0x0c040e24: case 0x0c040e28:
    case 0x0c040ec2: case 0x0c040ec6:
    case 0x0c041d04: case 0x0c041d06: case 0x0c041d7c: case 0x0c041d7e:
    case 0x0c041de0: case 0x0c041de2: case 0x0c041e58: case 0x0c041e5a:
    case 0x0c041ebc: case 0x0c041ebe: return vf3_command_encoders(entry,s,ram);
    default: break;
    }
    if(vf3_target_family_adapter_contains(entry))
        return vf3_target_family_adapter(entry,s,ram);
    if(vf3_target_extra_adapter_contains(entry))
        return vf3_target_extra_adapter(entry,s,ram);
    if(vf3_target_broad_adapter_contains(entry))
        return vf3_target_broad_adapter(entry,s,ram);
    if(vf3_target_extended_adapter_contains(entry))
        return vf3_target_extended_adapter(entry,s,ram);
    if(vf3_target_closure_step_contains(entry))
        return vf3_target_closure_step(entry,s,ram);
    if(vf3_target_scene_adapter_contains(entry))
        return vf3_target_scene_adapter(entry,s,ram);
    if(vf3_target_remaining_adapter_contains(entry))
        return vf3_target_remaining_adapter(entry,s,ram);
    if(vf3_target_retained_scene_adapter_contains(entry))
        return vf3_target_retained_scene_adapter(entry,s,ram);
    if(vf3_target_dependency_adapter_contains(entry))
        return vf3_target_dependency_adapter(entry,s,ram);
    if(vf3_target_record_adapter_contains(entry))
        return vf3_target_record_adapter(entry,s,ram);
    if(vf3_target_configuration_adapter_contains(entry))
        return vf3_target_configuration_adapter(entry,s,ram);
    if(vf3_target_action_selector_adapter_contains(entry))
        return vf3_target_action_selector_adapter(entry,s,ram);
    if(vf3_advance_controller_adapter_contains(entry))
        return vf3_advance_controller_adapter(entry,s,ram);
    if(vf3_advance_vector_adapter_contains(entry))
        return vf3_advance_vector_adapter(entry,s,ram);
    if(entry==0x0c076aa8 || entry==0x0c042fdc || entry==0x0c076b3c)
        return vf3_advance_state_helpers(entry,s,ram);
    if(entry==0x0c05d2d0 || entry==0x0c05d2dc)
        return vf3_continuation_input_controls(entry,s,ram);
    if(entry==0x0c062490 || entry==0x0c0624ba || entry==0x0c062524)
        return vf3_continuation_allocator_helpers(entry,s,ram);
    if(vf3_continuation_matrix_adapter_contains(entry))
        return vf3_continuation_matrix_adapter(entry,s,ram);
    if(vf3_advance_config_editors_contains(entry))
        return vf3_advance_config_editors(entry,s,ram);
    if(vf3_advance_client_helper_adapter_contains(entry))
        return vf3_advance_client_helper_adapter(entry,s,ram);
    if(vf3_advance_branch_adapter_contains(entry))
        return vf3_advance_branch_adapter(entry,s,ram);
    if(vf3_advance_medium_adapter_contains(entry))
        return vf3_advance_medium_adapter(entry,s,ram);
    if(vf3_advance_small_tail_adapter_contains(entry))
        return vf3_advance_small_tail_adapter(entry,s,ram);
    switch(entry) {
    case 0x0c04ff62: return vf3_advance_client_wrappers(entry,s,ram);
    case 0x0c04667a: case 0x0c0466a8: case 0x0c046730: case 0x0c04675e:
    case 0x0c04678c: case 0x0c046b08: case 0x0c076aec: case 0x0c0c5f52:
        return vf3_advance_client_wrappers(entry,s,ram);
    case 0x0c08559a: case 0x0c086372: case 0x0c087cf2: case 0x0c089fa8:
        return vf3_advance_record_render(entry,s,ram);
    case 0x0c06129c: return vf3_advance_dynamic_06129c(s,ram);
    case 0x0c05c7c6: return vf3_advance_resource_descriptor(s,ram);
    case 0x0c05c128: return vf3_advance_descriptor_flags(s,ram);
    case 0x0c07ad96: return vf3_advance_scene_entry_reset(s,ram);
    case 0x0c09abc4: return vf3_advance_scene_selector(s,ram);
    case 0x0c0a00b6: return vf3_advance_controller_adapter(entry,s,ram);
    case 0x0c06c4a2: case 0x0c08aa64:
        return vf3_advance_render_helpers(entry,s,ram);
    case 0x0c0376a0: case 0x0c03ada4: case 0x0c0469c0:
    case 0x0c04f304: case 0x0c0853a2: case 0x0c09a758:
        return vf3_advance_static_helpers(entry,s,ram);
    case 0x0c03c220: case 0x0c045ce6: case 0x0c045d3e:
    case 0x0c074788: case 0x0c0935ce: case 0x0c0c91ae:
        return vf3_advance_scene_commands(entry,s,ram);
    case 0x0c0cc2d6: return vf3_motion_record_init(s,ram);
    case 0x0c069624: return vf3_fight_angle(s,ram);
    case 0x0c06911c: case 0x0c06912a: return vf3_fight_mesh(entry,s,ram);
    case 0x0C03C940: case 0x0C03C880: case 0x0C03C6C0: {
        uint32_t out[37],xf[16];
        int ok=entry==0x0C03C940?vf3_sh4_c940(s->v,out,&XF(0),xf):
               entry==0x0C03C880?vf3_sh4_c880(s->v,out,&XF(0),xf):vf3_sh4_c6c0(s->v,out,&XF(0),xf);
        if(!ok) return 0;
        FPUL=R(4); memcpy(s->v,out,sizeof(out)); memcpy(&XF(0),xf,sizeof(xf)); break;
    }
    case 0x0C03C4F0: { /* Push current matrix; optionally load the next one. */
        R(3)=queue; swap_banks(s); FPSCR^=0x100000u;
        R(1)=rd(ram,queue+8,4); R(2)=rd(ram,queue,4); R(7)=R(1); R(1)+=64;
        R(6)=(uint32_t)(int32_t)(int16_t)R(2); R(2)=(uint32_t)(int32_t)(int16_t)(R(2)>>16);
        t(s,(int32_t)R(2)>(int32_t)R(6)); R(0)=R(17)&1u;
        for(int i=14;i>=0;i-=2) { R(1)-=width(s); store(s,ram,(unsigned)i,R(1)); }
        R(6)++; R(7)+=64; wr(ram,queue+8,R(7),4);
        t(s,R(4)==0); wr(ram,queue,R(6),2);
        if(!R(4)) FPSCR^=0x100000u;
        else {
            R(1)=4; t(s,(R(4)&4)==0);
            if(R(4)&4) { FPSCR^=0x100000u; for(unsigned i=0;i<16;++i) { load(s,ram,i,R(4)); R(4)+=width(s); } }
            else { for(unsigned i=0;i<16;i+=2) { load(s,ram,i,R(4)); R(4)+=width(s); } FPSCR^=0x100000u; }
        }
        swap_banks(s); break;
    }
    case 0x0C03C4A0: { /* Pop a matrix, clamping the stack cursor to zero. */
        R(3)=queue; t(s,(int32_t)R(4)>0); if(!(R(17)&1)) R(4)=1;
        R(6)=(uint32_t)(int32_t)(int16_t)rd(ram,queue,2);
        FPSCR^=0x100000u; R(2)=(uint32_t)(int32_t)(int16_t)rd(ram,queue+2,2);
        t(s,(int32_t)R(6)>=(int32_t)R(4)); R(6)-=R(4); if(!(R(17)&1)) R(6)=0;
        R(0)=R(17)&1; R(7)=rd(ram,queue+4,4); R(4)=R(6)<<6;
        t(s,(int32_t)R(6)>=(int32_t)R(2)); wr(ram,queue,R(6),2); R(7)+=R(4);
        if(!(R(17)&1)) wr(ram,queue+8,R(7),4);
        for(unsigned i=1;i<16;i+=2) { load(s,ram,i,R(7)); R(7)+=width(s); }
        FPSCR^=0x100000u; break;
    }
    case 0x0C03B620: /* Store current matrix in caller memory or stack slot. */
        t(s,R(4)==0); if(!R(4)) R(4)=rd(ram,queue+8,4);
        R(4)+=64; swap_banks(s);
        for(int i=15;i>=0;--i) { R(4)-=width(s); store(s,ram,(unsigned)i,R(4)); }
        swap_banks(s); R(0)=R(4); break;
    case 0x0C03BD80: /* Load a matrix. */
        t(s,R(4)==0); if(!R(4)) R(4)=rd(ram,queue+8,4);
        swap_banks(s);
        for(unsigned i=0;i<16;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
        swap_banks(s); break;
    case 0x0C03B530: { /* Copy, load, or store a matrix according to pointers. */
        t(s,R(4)==0); push(s,ram,R(14)); R(14)=R(5);
        if(!R(4)) {
            t(s,R(14)==0);
            if(R(14)) { R(3)=0x0C03BD80u; R(4)=R(14); R(14)=pop(s,ram); return vf3_matrix_family(R(3),s,ram); }
        } else {
            t(s,R(14)==0);
            if(!R(14)) { R(3)=0x0C03B620u; R(14)=pop(s,ram); return vf3_matrix_family(R(3),s,ram); }
            R(5)=R(4); R(4)=16; R(6)=R(14);
            do { load(s,ram,3,R(6)); R(6)+=width(s); --R(4); t(s,R(4)==0); store(s,ram,3,R(5)); R(5)+=4; } while(R(4));
        }
        R(14)=pop(s,ram); break;
    }
    case 0x0C03B450: case 0x0C03B4B0: /* Affine point/direction transform. */
        for(unsigned i=4;i<7;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
        FR(7)=entry==0x0C03B450?0x3F800000u:0;
        if(!transform(s,4)) return 0;
        R(5)+=12;
        for(int i=6;i>=4;--i) { R(5)-=width(s); store(s,ram,(unsigned)i,R(5)); } break;
    case 0x0C03B820: /* Extract translation. */
        R(4)+=12; swap_banks(s);
        for(int i=14;i>=12;--i) { R(4)-=width(s); store(s,ram,(unsigned)i,R(4)); }
        swap_banks(s); break;
    case 0x0C03CBD0: /* Set translation. */
        swap_banks(s); for(unsigned i=12;i<15;++i) { load(s,ram,i,R(4)); R(4)+=width(s); } swap_banks(s); break;
    case 0x0C03C610: /* Reflect the third basis vector. */
        for(unsigned i=8;i<12;++i) XF(i)^=0x80000000u; break;
    case 0x0C03CC60: /* Apply affine translation. */
        FR(7)=0x3F800000u; if(!transform(s,4)) return 0;
        FPSCR^=0x100000u; mov(s,13,4); mov(s,15,6); FPSCR^=0x100000u; break;
    case 0x0C03CC90: {
        push(s,ram,R(14)); R(14)=R(4); R(0)=8;
        load(s,ram,6,R(14)+8); R(0)=4; R(3)=0x0C03CC60u;
        load(s,ram,4,R(14)); load(s,ram,5,R(14)+4); R(14)=pop(s,ram);
        return vf3_matrix_family(R(3),s,ram);
    }
    case 0x0C03CCB0: /* Seed the rotational identity while retaining translation. */
        FPSCR^=0x100000u; FR(0)=0; FR(1)=0; FR(2)=0; FR(3)=0x3F800000u;
        mov(s,3,0); mov(s,7,0); mov(s,9,0); mov(s,13,0);
        FR(0)=0x3F800000u; mov(s,1,0); mov(s,11,0); mov(s,5,2); mov(s,15,2);
        FPSCR^=0x100000u; break;
    case 0x0C03C970: /* Rotate using sine/cosine already held in FR4/FR5. */
        mov(s,1,4); FR(4)^=0x80000000u; mov(s,0,5); FR(2)=0; FR(3)=0;
        if(!transform(s,0)) return 0; FR(6)=0; FR(7)=0; if(!transform(s,4)) return 0;
        FPSCR^=0x100000u; mov(s,1,0); mov(s,3,2); mov(s,5,4); mov(s,7,6); FPSCR^=0x100000u; break;
    case 0x0C03C0E0: { /* Multiply an input matrix by XF, preserving caller FR12..15. */
        for(int i=15;i>=13;--i) { R(15)-=width(s); store(s,ram,(unsigned)i,R(15)); }
        FPUL=FR(12);
        for(unsigned base=0;base<16;base+=4) {
            for(unsigned i=base;i<base+4;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
            if(!transform(s,base)) return 0;
        }
        swap_banks(s); FR(12)=FPUL;
        for(unsigned i=13;i<16;++i) { load(s,ram,i,R(15)); R(15)+=width(s); } break;
    }
    default:
        /* Ownership is selected before execution; failed calls never retry. */
        /* c102 owns the literal-pool family (0x8c058780/84/88/8c) and the
         * corner-block helper 0x8c0512dc; c95 walked into them as well and
         * claims them, so c102 has to sit ahead of it to win its own roots. */
        if(vf3_c105_adapter_contains(entry)) return vf3_c105_adapter(entry,s,ram);
        if(vf3_c103_adapter_contains(entry)) return vf3_c103_adapter(entry,s,ram);
        if(vf3_c102_adapter_contains(entry)) return vf3_c102_adapter(entry,s,ram);
        if(vf3_c95_adapter_contains(entry)) return vf3_c95_adapter(entry,s,ram);
        if(vf3_c96_adapter_contains(entry)) return vf3_c96_adapter(entry,s,ram);
        if(vf3_c97_adapter_contains(entry)) return vf3_c97_adapter(entry,s,ram);
if(vf3_c98_adapter_contains(entry)) return vf3_c98_adapter(entry,s,ram);
if(vf3_c99_adapter_contains(entry)) return vf3_c99_adapter(entry,s,ram);
if(vf3_c101_adapter_contains(entry)) return vf3_c101_adapter(entry,s,ram);
        if(vf3_9970a_adapter_contains(entry)) return vf3_9970a_adapter(entry,s,ram);
        if(vf3_09b_adapter_contains(entry)) return vf3_09b_adapter(entry,s,ram);
        if(vf3_0a67_adapter_contains(entry)) return vf3_0a67_adapter(entry,s,ram);
        if(vf3_03ae_adapter_contains(entry)) return vf3_03ae_adapter(entry,s,ram);
        if(vf3_0c4d_adapter_contains(entry)) return vf3_0c4d_adapter(entry,s,ram);
        if(vf3_0898_adapter_contains(entry)) return vf3_0898_adapter(entry,s,ram);
        if(vf3_c80_adapter_contains(entry)) return vf3_c80_adapter(entry,s,ram);
        if(vf3_c81_adapter_contains(entry)) return vf3_c81_adapter(entry,s,ram);
        if(vf3_c82_adapter_contains(entry)) return vf3_c82_adapter(entry,s,ram);
        if(vf3_c90_adapter_contains(entry)) return vf3_c90_adapter(entry,s,ram);
        if(vf3_c90b_adapter_contains(entry)) return vf3_c90b_adapter(entry,s,ram);
        if(vf3_camera_mode23_recovery_contains(entry)) return vf3_camera_mode23_recovery(entry,s,ram);
        if(vf3_c90d_adapter_contains(entry)) return vf3_c90d_adapter(entry,s,ram);
        if(vf3_c90e_adapter_contains(entry)) return vf3_c90e_adapter(entry,s,ram);
        if(vf3_c90f_adapter_contains(entry)) return vf3_c90f_adapter(entry,s,ram);
        if(vf3_c91_adapter_contains(entry)) return vf3_c91_adapter(entry,s,ram);
        if(vf3_c92_adapter_contains(entry)) return vf3_c92_adapter(entry,s,ram);
        if(vf3_c93_adapter_contains(entry)) return vf3_c93_adapter(entry,s,ram);
        if(vf3_c94_adapter_contains(entry)) return vf3_c94_adapter(entry,s,ram);
        if(vf3_advance_closure_adapter_contains(entry)) return vf3_advance_closure_adapter(entry,s,ram);
        if(vf3_advance_worker_adapter_contains(entry)) return vf3_advance_worker_adapter(entry,s,ram);
        if(vf3_advance_leaf_ranked_more_adapter_contains(entry)) return vf3_advance_leaf_ranked_more_adapter(entry,s,ram);
        if(vf3_advance_leaf_ranked_remainder_adapter_contains(entry)) return vf3_advance_leaf_ranked_remainder_adapter(entry,s,ram);
        if(vf3_advance_05b20e_adapter_contains(entry)) return vf3_advance_05b20e_adapter(entry,s,ram);
        if(vf3_tenpp_large_adapter_contains(entry)) return vf3_tenpp_large_adapter(entry,s,ram);
        if(vf3_tenpp_planned_adapter_contains(entry)) return vf3_tenpp_planned_adapter(entry,s,ram);
        if(vf3_tenpp_expanded_adapter_contains(entry)) return vf3_tenpp_expanded_adapter(entry,s,ram);
        if(vf3_tenpp_recovery_adapter_contains(entry)) return vf3_tenpp_recovery_adapter(entry,s,ram);
        if(vf3_tenpp_acceptance_adapter_contains(entry)) return vf3_tenpp_acceptance_adapter(entry,s,ram);
        if(vf3_tenpp_complex_adapter_contains(entry)) return vf3_tenpp_complex_adapter(entry,s,ram);
        if(vf3_tenpp_leaf_adapter_contains(entry)) return vf3_tenpp_leaf_adapter(entry,s,ram);
        if(vf3_phase2_adapter_contains(entry)) return vf3_phase2_adapter(entry,s,ram);
        if(vf3_phase1_adapter_contains(entry)) return vf3_phase1_adapter(entry,s,ram);
        if(vf3_sixth_loader_adapter_contains(entry)) return vf3_sixth_loader_adapter(entry,s,ram);
        if(vf3_seventh_adapter_contains(entry)) return vf3_seventh_adapter(entry,s,ram);
        if(vf3_seventh_c_adapter_contains(entry)) return vf3_seventh_c_adapter(entry,s,ram);
        if(vf3_seventh_c3_adapter_contains(entry)) return vf3_seventh_c3_adapter(entry,s,ram);
        if(vf3_seventh_c4_adapter_contains(entry)) return vf3_seventh_c4_adapter(entry,s,ram);
        if(vf3_seventh_c5_adapter_contains(entry)) return vf3_seventh_c5_adapter(entry,s,ram);
        if(vf3_seventh_c6_adapter_contains(entry)) return vf3_seventh_c6_adapter(entry,s,ram);
        if(vf3_seventh_c7_adapter_contains(entry)) return vf3_seventh_c7_adapter(entry,s,ram);
        if(vf3_seventh_c8_adapter_contains(entry)) return vf3_seventh_c8_adapter(entry,s,ram);
        if(vf3_seventh_c9_adapter_contains(entry)) return vf3_seventh_c9_adapter(entry,s,ram);
        if(vf3_seventh_c10_adapter_contains(entry)) return vf3_seventh_c10_adapter(entry,s,ram);
        if(vf3_seventh_c11_adapter_contains(entry)) return vf3_seventh_c11_adapter(entry,s,ram);
        if(vf3_seventh_c12_adapter_contains(entry)) return vf3_seventh_c12_adapter(entry,s,ram);
        if(vf3_seventh_c13_adapter_contains(entry)) return vf3_seventh_c13_adapter(entry,s,ram);
        if(vf3_seventh_c14_adapter_contains(entry)) return vf3_seventh_c14_adapter(entry,s,ram);
        if(vf3_eighth_adapter_contains(entry)) return vf3_eighth_adapter(entry,s,ram);
        if(vf3_fifth_leaf_adapter_contains(entry)) return vf3_fifth_leaf_adapter(entry,s,ram);
        if(vf3_fifth_adapter_contains(entry)) return vf3_fifth_adapter(entry,s,ram);
        if(vf3_device_adapter_contains(entry)) return vf3_device_adapter(entry,s,ram);
        if(vf3_next_adapter_contains(entry)) return vf3_next_adapter(entry,s,ram);
        if(vf3_motion_adapter_contains(entry)) return vf3_motion_adapter(entry,s,ram);
        if(vf3_fight_adapter_contains(entry)) return vf3_fight_adapter(entry,s,ram);
        if(vf3_motion_final_adapter_contains(entry)) return vf3_motion_final_adapter(entry,s,ram);
        if(vf3_fifth_leaf_unowned_adapter_contains(entry)) return vf3_fifth_leaf_unowned_adapter(entry,s,ram);
        if(vf3_motion_unowned_extra_adapter_contains(entry)) return vf3_motion_unowned_extra_adapter(entry,s,ram);
        if(vf3_fifth_leaf_extra_adapter_contains(entry)) return vf3_fifth_leaf_extra_adapter(entry,s,ram);
        if(vf3_ultimate_adapter_contains(entry)) return vf3_ultimate_adapter(entry,s,ram);
        if(vf3_tenpp_asset_adapter_contains(entry)) return vf3_tenpp_asset_adapter(entry,s,ram);
        if(vf3_tenpp_survey_adapter_contains(entry)) return vf3_tenpp_survey_adapter(entry,s,ram);
        if(vf3_sweep_adapter_contains(entry)) return vf3_sweep_adapter(entry,s,ram);
        if(vf3_aica_stub_adapter_contains(entry)) return vf3_aica_stub_adapter(entry,s,ram);
        if(vf3_tickgap_adapter_contains(entry)) return vf3_tickgap_adapter(entry,s,ram);
        /* The gap modules come last: they serve the bodies no earlier module
         * owns, and every PC an earlier module owns keeps its old owner. */
        if(vf3_gap_b01_adapter_contains(entry)) return vf3_gap_b01_adapter(entry,s,ram);
        if(vf3_gap_b02_adapter_contains(entry)) return vf3_gap_b02_adapter(entry,s,ram);
        if(vf3_gap_b03_adapter_contains(entry)) return vf3_gap_b03_adapter(entry,s,ram);
        if(vf3_gap_b04_adapter_contains(entry)) return vf3_gap_b04_adapter(entry,s,ram);
        if(vf3_gap_b05_adapter_contains(entry)) return vf3_gap_b05_adapter(entry,s,ram);
        if(vf3_gap_b06_adapter_contains(entry)) return vf3_gap_b06_adapter(entry,s,ram);
        if(vf3_gap_b07_adapter_contains(entry)) return vf3_gap_b07_adapter(entry,s,ram);
        if(vf3_boot_adapter_contains(entry)) return vf3_boot_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);
        if(vf3_away_batch2_adapter_contains(entry)) return vf3_away_batch2_adapter(entry,s,ram);
        if(vf3_away_batch3_adapter_contains(entry)) return vf3_away_batch3_adapter(entry,s,ram);
        if(vf3_away_batch4_adapter_contains(entry)) return vf3_away_batch4_adapter(entry,s,ram);
        if(vf3_away_batch5_adapter_contains(entry)) return vf3_away_batch5_adapter(entry,s,ram);
        if(vf3_away_batch6_adapter_contains(entry)) return vf3_away_batch6_adapter(entry,s,ram);
        if(vf3_away_batch7_adapter_contains(entry)) return vf3_away_batch7_adapter(entry,s,ram);
        if(vf3_away_batch8_adapter_contains(entry)) return vf3_away_batch8_adapter(entry,s,ram);
        if(vf3_away_batch9_adapter_contains(entry)) return vf3_away_batch9_adapter(entry,s,ram);
        if(vf3_away_batch10_adapter_contains(entry)) return vf3_away_batch10_adapter(entry,s,ram);
        if(vf3_away_batch11_adapter_contains(entry)) return vf3_away_batch11_adapter(entry,s,ram);
        if(vf3_away_batch12_adapter_contains(entry)) return vf3_away_batch12_adapter(entry,s,ram);
        if(vf3_away_batch13_adapter_contains(entry)) return vf3_away_batch13_adapter(entry,s,ram);
        if(vf3_away_batch14_adapter_contains(entry)) return vf3_away_batch14_adapter(entry,s,ram);
        if(vf3_away_batch15_adapter_contains(entry)) return vf3_away_batch15_adapter(entry,s,ram);
        if(vf3_away_batch16_adapter_contains(entry)) return vf3_away_batch16_adapter(entry,s,ram);
        if(vf3_away_batch17_adapter_contains(entry)) return vf3_away_batch17_adapter(entry,s,ram);
        if(vf3_away_batch18_adapter_contains(entry)) return vf3_away_batch18_adapter(entry,s,ram);
        if(vf3_away_batch19_adapter_contains(entry)) return vf3_away_batch19_adapter(entry,s,ram);
        if(vf3_away_batch20_adapter_contains(entry)) return vf3_away_batch20_adapter(entry,s,ram);
        if(vf3_away_batch21_adapter_contains(entry)) return vf3_away_batch21_adapter(entry,s,ram);
        if(vf3_away_batch22_adapter_contains(entry)) return vf3_away_batch22_adapter(entry,s,ram);
        if(vf3_away_batch23_adapter_contains(entry)) return vf3_away_batch23_adapter(entry,s,ram);
        if(vf3_away_batch24_adapter_contains(entry)) return vf3_away_batch24_adapter(entry,s,ram);
        if(vf3_away_batch25_adapter_contains(entry)) return vf3_away_batch25_adapter(entry,s,ram);
        if(vf3_away_batch26_adapter_contains(entry)) return vf3_away_batch26_adapter(entry,s,ram);
        if(vf3_away_batch27_adapter_contains(entry)) return vf3_away_batch27_adapter(entry,s,ram);        if(vf3_away_batch27_adapter_contains(entry)) return vf3_away_batch27_adapter(entry,s,ram);
        if(vf3_away_batch28_adapter_contains(entry)) return vf3_away_batch28_adapter(entry,s,ram);
        if(vf3_away_batch29_adapter_contains(entry)) return vf3_away_batch29_adapter(entry,s,ram);
        if(vf3_away_batch30_adapter_contains(entry)) return vf3_away_batch30_adapter(entry,s,ram);
        if(vf3_away_batch31_adapter_contains(entry)) return vf3_away_batch31_adapter(entry,s,ram);
        if(vf3_away_batch32_adapter_contains(entry)) return vf3_away_batch32_adapter(entry,s,ram);
        if(vf3_away_batch33_adapter_contains(entry)) return vf3_away_batch33_adapter(entry,s,ram);
        if(vf3_away_batch34_adapter_contains(entry)) return vf3_away_batch34_adapter(entry,s,ram);
        if(vf3_away_batch35_adapter_contains(entry)) return vf3_away_batch35_adapter(entry,s,ram);
        if(vf3_away_batch36_adapter_contains(entry)) return vf3_away_batch36_adapter(entry,s,ram);
        if(vf3_away_batch37_adapter_contains(entry)) return vf3_away_batch37_adapter(entry,s,ram);
        if(vf3_away_batch38_adapter_contains(entry)) return vf3_away_batch38_adapter(entry,s,ram);
        if(vf3_away_batch39_adapter_contains(entry)) return vf3_away_batch39_adapter(entry,s,ram);
        if(vf3_away_batch40_adapter_contains(entry)) return vf3_away_batch40_adapter(entry,s,ram);
        if(vf3_away_batch41_adapter_contains(entry)) return vf3_away_batch41_adapter(entry,s,ram);
        if(vf3_away_batch42_adapter_contains(entry)) return vf3_away_batch42_adapter(entry,s,ram);
        if(vf3_away_batch43_adapter_contains(entry)) return vf3_away_batch43_adapter(entry,s,ram);
        if(vf3_away_batch44_adapter_contains(entry)) return vf3_away_batch44_adapter(entry,s,ram);
        if(vf3_away_batch45_adapter_contains(entry)) return vf3_away_batch45_adapter(entry,s,ram);
        if(vf3_away_batch46_adapter_contains(entry)) return vf3_away_batch46_adapter(entry,s,ram);
        if(vf3_away_batch47_adapter_contains(entry)) return vf3_away_batch47_adapter(entry,s,ram);
        if(vf3_away_batch48_adapter_contains(entry)) return vf3_away_batch48_adapter(entry,s,ram);
        if(vf3_away_batch49_adapter_contains(entry)) return vf3_away_batch49_adapter(entry,s,ram);
        if(vf3_away_batch50_adapter_contains(entry)) return vf3_away_batch50_adapter(entry,s,ram);
        if(vf3_away_batch51_adapter_contains(entry)) return vf3_away_batch51_adapter(entry,s,ram);
        if(vf3_away_batch52_adapter_contains(entry)) return vf3_away_batch52_adapter(entry,s,ram);
        if(vf3_away_batch53_adapter_contains(entry)) return vf3_away_batch53_adapter(entry,s,ram);
        if(vf3_away_batch54_adapter_contains(entry)) return vf3_away_batch54_adapter(entry,s,ram);
        if(vf3_away_batch55_adapter_contains(entry)) return vf3_away_batch55_adapter(entry,s,ram);
        if(vf3_away_batch56_adapter_contains(entry)) return vf3_away_batch56_adapter(entry,s,ram);
        if(vf3_away_batch57_adapter_contains(entry)) return vf3_away_batch57_adapter(entry,s,ram);
        if(vf3_away_batch58_adapter_contains(entry)) return vf3_away_batch58_adapter(entry,s,ram);
        if(vf3_away_batch59_adapter_contains(entry)) return vf3_away_batch59_adapter(entry,s,ram);
        if(vf3_away_batch60_adapter_contains(entry)) return vf3_away_batch60_adapter(entry,s,ram);
        if(vf3_away_batch61_adapter_contains(entry)) return vf3_away_batch61_adapter(entry,s,ram);
        if(vf3_away_batch62_adapter_contains(entry)) return vf3_away_batch62_adapter(entry,s,ram);
        if(vf3_away_batch63_adapter_contains(entry)) return vf3_away_batch63_adapter(entry,s,ram);
        if(vf3_away_batch64_adapter_contains(entry)) return vf3_away_batch64_adapter(entry,s,ram);
        if(vf3_away_batch65_adapter_contains(entry)) return vf3_away_batch65_adapter(entry,s,ram);
        if(vf3_away_batch66_adapter_contains(entry)) return vf3_away_batch66_adapter(entry,s,ram);
        if(vf3_away_batch67_adapter_contains(entry)) return vf3_away_batch67_adapter(entry,s,ram);
        if(vf3_away_batch68_adapter_contains(entry)) return vf3_away_batch68_adapter(entry,s,ram);
        if(vf3_away_batch69_adapter_contains(entry)) return vf3_away_batch69_adapter(entry,s,ram);
        if(vf3_away_batch70_adapter_contains(entry)) return vf3_away_batch70_adapter(entry,s,ram);
        if(vf3_away_batch71_adapter_contains(entry)) return vf3_away_batch71_adapter(entry,s,ram);
        if(vf3_away_batch72_adapter_contains(entry)) return vf3_away_batch72_adapter(entry,s,ram);
        if(vf3_away_batch73_adapter_contains(entry)) return vf3_away_batch73_adapter(entry,s,ram);
        if(vf3_away_batch74_adapter_contains(entry)) return vf3_away_batch74_adapter(entry,s,ram);
        if(vf3_away_batch75_adapter_contains(entry)) return vf3_away_batch75_adapter(entry,s,ram);
        if(vf3_away_batch76_adapter_contains(entry)) return vf3_away_batch76_adapter(entry,s,ram);
        if(vf3_away_batch77_adapter_contains(entry)) return vf3_away_batch77_adapter(entry,s,ram);
        if(vf3_away_batch78_adapter_contains(entry)) return vf3_away_batch78_adapter(entry,s,ram);
        if(vf3_away_batch79_adapter_contains(entry)) return vf3_away_batch79_adapter(entry,s,ram);
        if(vf3_away_batch80_adapter_contains(entry)) return vf3_away_batch80_adapter(entry,s,ram);
        if(vf3_away_batch81_adapter_contains(entry)) return vf3_away_batch81_adapter(entry,s,ram);
        if(vf3_away_batch82_adapter_contains(entry)) return vf3_away_batch82_adapter(entry,s,ram);
        if(vf3_away_batch83_adapter_contains(entry)) return vf3_away_batch83_adapter(entry,s,ram);
        if(vf3_away_batch84_adapter_contains(entry)) return vf3_away_batch84_adapter(entry,s,ram);
        if(vf3_away_batch85_adapter_contains(entry)) return vf3_away_batch85_adapter(entry,s,ram);
        if(vf3_away_batch86_adapter_contains(entry)) return vf3_away_batch86_adapter(entry,s,ram);
        if(vf3_away_batch87_adapter_contains(entry)) return vf3_away_batch87_adapter(entry,s,ram);
        if(vf3_away_batch88_adapter_contains(entry)) return vf3_away_batch88_adapter(entry,s,ram);
        if(vf3_away_batch89_adapter_contains(entry)) return vf3_away_batch89_adapter(entry,s,ram);
        if(vf3_away_batch90_adapter_contains(entry)) return vf3_away_batch90_adapter(entry,s,ram);
        if(vf3_away_batch91_adapter_contains(entry)) return vf3_away_batch91_adapter(entry,s,ram);
        if(vf3_away_batch92_adapter_contains(entry)) return vf3_away_batch92_adapter(entry,s,ram);
        if(vf3_away_batch93_adapter_contains(entry)) return vf3_away_batch93_adapter(entry,s,ram);
        if(vf3_away_batch94_adapter_contains(entry)) return vf3_away_batch94_adapter(entry,s,ram);
        if(vf3_away_batch95_adapter_contains(entry)) return vf3_away_batch95_adapter(entry,s,ram);
        if(vf3_away_batch96_adapter_contains(entry)) return vf3_away_batch96_adapter(entry,s,ram);
        if(vf3_away_batch97_adapter_contains(entry)) return vf3_away_batch97_adapter(entry,s,ram);
        if(vf3_away_batch98_adapter_contains(entry)) return vf3_away_batch98_adapter(entry,s,ram);
        if(vf3_away_batch99_adapter_contains(entry)) return vf3_away_batch99_adapter(entry,s,ram);
        if(vf3_away_batch100_adapter_contains(entry)) return vf3_away_batch100_adapter(entry,s,ram);
        if(vf3_away_batch101_adapter_contains(entry)) return vf3_away_batch101_adapter(entry,s,ram);
        if(vf3_away_batch102_adapter_contains(entry)) return vf3_away_batch102_adapter(entry,s,ram);
        if(vf3_away_batch103_adapter_contains(entry)) return vf3_away_batch103_adapter(entry,s,ram);
        if(vf3_away_batch104_adapter_contains(entry)) return vf3_away_batch104_adapter(entry,s,ram);
        if(vf3_away_batch105_adapter_contains(entry)) return vf3_away_batch105_adapter(entry,s,ram);
        if(vf3_away_batch106_adapter_contains(entry)) return vf3_away_batch106_adapter(entry,s,ram);
        if(vf3_away_batch107_adapter_contains(entry)) return vf3_away_batch107_adapter(entry,s,ram);
        if(vf3_away_batch108_adapter_contains(entry)) return vf3_away_batch108_adapter(entry,s,ram);
        if(vf3_away_batch109_adapter_contains(entry)) return vf3_away_batch109_adapter(entry,s,ram);
        if(vf3_away_batch110_adapter_contains(entry)) return vf3_away_batch110_adapter(entry,s,ram);
        if(vf3_away_batch111_adapter_contains(entry)) return vf3_away_batch111_adapter(entry,s,ram);
        if(vf3_away_batch112_adapter_contains(entry)) return vf3_away_batch112_adapter(entry,s,ram);
        if(vf3_away_batch113_adapter_contains(entry)) return vf3_away_batch113_adapter(entry,s,ram);
        if(vf3_away_batch114_adapter_contains(entry)) return vf3_away_batch114_adapter(entry,s,ram);
        if(vf3_away_batch115_adapter_contains(entry)) return vf3_away_batch115_adapter(entry,s,ram);
        if(vf3_away_batch116_adapter_contains(entry)) return vf3_away_batch116_adapter(entry,s,ram);
        if(vf3_away_batch117_adapter_contains(entry)) return vf3_away_batch117_adapter(entry,s,ram);
        if(vf3_away_batch118_adapter_contains(entry)) return vf3_away_batch118_adapter(entry,s,ram);
        if(vf3_away_batch119_adapter_contains(entry)) return vf3_away_batch119_adapter(entry,s,ram);
        if(vf3_away_batch120_adapter_contains(entry)) return vf3_away_batch120_adapter(entry,s,ram);
        if(vf3_away_batch121_adapter_contains(entry)) return vf3_away_batch121_adapter(entry,s,ram);
        if(vf3_away_batch122_adapter_contains(entry)) return vf3_away_batch122_adapter(entry,s,ram);
        if(vf3_away_batch123_adapter_contains(entry)) return vf3_away_batch123_adapter(entry,s,ram);
        if(vf3_away_batch124_adapter_contains(entry)) return vf3_away_batch124_adapter(entry,s,ram);
        if(vf3_away_batch125_adapter_contains(entry)) return vf3_away_batch125_adapter(entry,s,ram);
        if(vf3_away_batch126_adapter_contains(entry)) return vf3_away_batch126_adapter(entry,s,ram);
        if(vf3_away_batch127_adapter_contains(entry)) return vf3_away_batch127_adapter(entry,s,ram);
        if(vf3_away_batch128_adapter_contains(entry)) return vf3_away_batch128_adapter(entry,s,ram);
        if(vf3_away_batch129_adapter_contains(entry)) return vf3_away_batch129_adapter(entry,s,ram);
        if(vf3_away_batch130_adapter_contains(entry)) return vf3_away_batch130_adapter(entry,s,ram);
        if(vf3_away_batch131_adapter_contains(entry)) return vf3_away_batch131_adapter(entry,s,ram);
        if(vf3_away_batch132_adapter_contains(entry)) return vf3_away_batch132_adapter(entry,s,ram);
        if(vf3_away_batch133_adapter_contains(entry)) return vf3_away_batch133_adapter(entry,s,ram);
        if(vf3_away_batch134_adapter_contains(entry)) return vf3_away_batch134_adapter(entry,s,ram);
        if(vf3_away_batch135_adapter_contains(entry)) return vf3_away_batch135_adapter(entry,s,ram);
        if(vf3_away_batch136_adapter_contains(entry)) return vf3_away_batch136_adapter(entry,s,ram);
        if(vf3_away_batch137_adapter_contains(entry)) return vf3_away_batch137_adapter(entry,s,ram);
        if(vf3_away_batch138_adapter_contains(entry)) return vf3_away_batch138_adapter(entry,s,ram);
        if(vf3_away_batch139_adapter_contains(entry)) return vf3_away_batch139_adapter(entry,s,ram);
        if(vf3_away_batch140_adapter_contains(entry)) return vf3_away_batch140_adapter(entry,s,ram);
        if(vf3_away_batch141_adapter_contains(entry)) return vf3_away_batch141_adapter(entry,s,ram);
        if(vf3_away_batch142_adapter_contains(entry)) return vf3_away_batch142_adapter(entry,s,ram);
        if(vf3_away_batch143_adapter_contains(entry)) return vf3_away_batch143_adapter(entry,s,ram);
        if(vf3_away_batch144_adapter_contains(entry)) return vf3_away_batch144_adapter(entry,s,ram);
        if(vf3_away_batch145_adapter_contains(entry)) return vf3_away_batch145_adapter(entry,s,ram);
        if(vf3_away_batch146_adapter_contains(entry)) return vf3_away_batch146_adapter(entry,s,ram);
        if(vf3_away_batch147_adapter_contains(entry)) return vf3_away_batch147_adapter(entry,s,ram);
        if(vf3_away_batch148_adapter_contains(entry)) return vf3_away_batch148_adapter(entry,s,ram);
        if(vf3_away_batch149_adapter_contains(entry)) return vf3_away_batch149_adapter(entry,s,ram);
        if(vf3_away_batch150_adapter_contains(entry)) return vf3_away_batch150_adapter(entry,s,ram);
        if(vf3_away_batch151_adapter_contains(entry)) return vf3_away_batch151_adapter(entry,s,ram);
        if(vf3_away_batch152_adapter_contains(entry)) return vf3_away_batch152_adapter(entry,s,ram);
        if(vf3_away_batch153_adapter_contains(entry)) return vf3_away_batch153_adapter(entry,s,ram);
        if(vf3_away_batch154_adapter_contains(entry)) return vf3_away_batch154_adapter(entry,s,ram);
        if(vf3_away_batch155_adapter_contains(entry)) return vf3_away_batch155_adapter(entry,s,ram);
        if(vf3_away_batch156_adapter_contains(entry)) return vf3_away_batch156_adapter(entry,s,ram);
        if(vf3_away_batch157_adapter_contains(entry)) return vf3_away_batch157_adapter(entry,s,ram);
        if(vf3_away_batch158_adapter_contains(entry)) return vf3_away_batch158_adapter(entry,s,ram);
        if(vf3_away_batch159_adapter_contains(entry)) return vf3_away_batch159_adapter(entry,s,ram);
        if(vf3_away_batch160_adapter_contains(entry)) return vf3_away_batch160_adapter(entry,s,ram);
        if(vf3_away_batch161_adapter_contains(entry)) return vf3_away_batch161_adapter(entry,s,ram);
        if(vf3_away_batch162_adapter_contains(entry)) return vf3_away_batch162_adapter(entry,s,ram);
        if(vf3_away_batch163_adapter_contains(entry)) return vf3_away_batch163_adapter(entry,s,ram);
        if(vf3_away_batch164_adapter_contains(entry)) return vf3_away_batch164_adapter(entry,s,ram);
        if(vf3_away_batch165_adapter_contains(entry)) return vf3_away_batch165_adapter(entry,s,ram);
        if(vf3_away_batch166_adapter_contains(entry)) return vf3_away_batch166_adapter(entry,s,ram);
        if(vf3_away_batch167_adapter_contains(entry)) return vf3_away_batch167_adapter(entry,s,ram);
        if(vf3_away_batch168_adapter_contains(entry)) return vf3_away_batch168_adapter(entry,s,ram);
        if(vf3_away_batch169_adapter_contains(entry)) return vf3_away_batch169_adapter(entry,s,ram);
        if(vf3_away_batch170_adapter_contains(entry)) return vf3_away_batch170_adapter(entry,s,ram);
        if(vf3_away_batch171_adapter_contains(entry)) return vf3_away_batch171_adapter(entry,s,ram);
        if(vf3_away_batch172_adapter_contains(entry)) return vf3_away_batch172_adapter(entry,s,ram);
        if(vf3_away_batch173_adapter_contains(entry)) return vf3_away_batch173_adapter(entry,s,ram);
        if(vf3_away_batch174_adapter_contains(entry)) return vf3_away_batch174_adapter(entry,s,ram);
        if(vf3_away_batch175_adapter_contains(entry)) return vf3_away_batch175_adapter(entry,s,ram);
        if(vf3_away_batch176_adapter_contains(entry)) return vf3_away_batch176_adapter(entry,s,ram);
        if(vf3_away_batch177_adapter_contains(entry)) return vf3_away_batch177_adapter(entry,s,ram);
        if(vf3_away_batch178_adapter_contains(entry)) return vf3_away_batch178_adapter(entry,s,ram);
        if(vf3_away_batch179_adapter_contains(entry)) return vf3_away_batch179_adapter(entry,s,ram);
        if(vf3_away_batch180_adapter_contains(entry)) return vf3_away_batch180_adapter(entry,s,ram);
        if(vf3_away_batch181_adapter_contains(entry)) return vf3_away_batch181_adapter(entry,s,ram);
        if(vf3_away_batch182_adapter_contains(entry)) return vf3_away_batch182_adapter(entry,s,ram);
        if(vf3_away_batch183_adapter_contains(entry)) return vf3_away_batch183_adapter(entry,s,ram);
        if(vf3_away_batch184_adapter_contains(entry)) return vf3_away_batch184_adapter(entry,s,ram);
        if(vf3_away_batch185_adapter_contains(entry)) return vf3_away_batch185_adapter(entry,s,ram);
        if(vf3_away_batch186_adapter_contains(entry)) return vf3_away_batch186_adapter(entry,s,ram);
        if(vf3_away_batch187_adapter_contains(entry)) return vf3_away_batch187_adapter(entry,s,ram);
        if(vf3_away_batch188_adapter_contains(entry)) return vf3_away_batch188_adapter(entry,s,ram);
        if(vf3_away_batch189_adapter_contains(entry)) return vf3_away_batch189_adapter(entry,s,ram);
        if(vf3_away_batch190_adapter_contains(entry)) return vf3_away_batch190_adapter(entry,s,ram);
        if(vf3_away_batch191_adapter_contains(entry)) return vf3_away_batch191_adapter(entry,s,ram);
        if(vf3_away_batch192_adapter_contains(entry)) return vf3_away_batch192_adapter(entry,s,ram);
        if(vf3_away_batch193_adapter_contains(entry)) return vf3_away_batch193_adapter(entry,s,ram);
        if(vf3_away_batch194_adapter_contains(entry)) return vf3_away_batch194_adapter(entry,s,ram);
        if(vf3_away_batch195_adapter_contains(entry)) return vf3_away_batch195_adapter(entry,s,ram);
        if(vf3_away_batch196_adapter_contains(entry)) return vf3_away_batch196_adapter(entry,s,ram);
        if(vf3_away_batch197_adapter_contains(entry)) return vf3_away_batch197_adapter(entry,s,ram);
        if(vf3_away_batch198_adapter_contains(entry)) return vf3_away_batch198_adapter(entry,s,ram);
        if(vf3_away_batch199_adapter_contains(entry)) return vf3_away_batch199_adapter(entry,s,ram);
        if(vf3_away_batch200_adapter_contains(entry)) return vf3_away_batch200_adapter(entry,s,ram);
        if(vf3_away_batch201_adapter_contains(entry)) return vf3_away_batch201_adapter(entry,s,ram);
        if(vf3_away_batch202_adapter_contains(entry)) return vf3_away_batch202_adapter(entry,s,ram);
        if(vf3_away_batch203_adapter_contains(entry)) return vf3_away_batch203_adapter(entry,s,ram);
        if(vf3_away_batch204_adapter_contains(entry)) return vf3_away_batch204_adapter(entry,s,ram);
        if(vf3_away_batch205_adapter_contains(entry)) return vf3_away_batch205_adapter(entry,s,ram);
        if(vf3_away_batch206_adapter_contains(entry)) return vf3_away_batch206_adapter(entry,s,ram);
        if(vf3_away_batch207_adapter_contains(entry)) return vf3_away_batch207_adapter(entry,s,ram);
        if(vf3_away_batch208_adapter_contains(entry)) return vf3_away_batch208_adapter(entry,s,ram);
        if(vf3_away_batch209_adapter_contains(entry)) return vf3_away_batch209_adapter(entry,s,ram);
        if(vf3_away_batch210_adapter_contains(entry)) return vf3_away_batch210_adapter(entry,s,ram);
        if(vf3_away_batch211_adapter_contains(entry)) return vf3_away_batch211_adapter(entry,s,ram);
        if(vf3_away_batch212_adapter_contains(entry)) return vf3_away_batch212_adapter(entry,s,ram);
        if(vf3_away_batch213_adapter_contains(entry)) return vf3_away_batch213_adapter(entry,s,ram);
        if(vf3_away_batch214_adapter_contains(entry)) return vf3_away_batch214_adapter(entry,s,ram);
        if(vf3_away_batch215_adapter_contains(entry)) return vf3_away_batch215_adapter(entry,s,ram);
        if(vf3_away_batch216_adapter_contains(entry)) return vf3_away_batch216_adapter(entry,s,ram);
        if(vf3_away_batch217_adapter_contains(entry)) return vf3_away_batch217_adapter(entry,s,ram);
        if(vf3_away_batch218_adapter_contains(entry)) return vf3_away_batch218_adapter(entry,s,ram);
        if(vf3_away_batch219_adapter_contains(entry)) return vf3_away_batch219_adapter(entry,s,ram);
        if(vf3_away_batch220_adapter_contains(entry)) return vf3_away_batch220_adapter(entry,s,ram);
        if(vf3_away_batch221_adapter_contains(entry)) return vf3_away_batch221_adapter(entry,s,ram);
        if(vf3_away_batch222_adapter_contains(entry)) return vf3_away_batch222_adapter(entry,s,ram);
        if(vf3_away_batch223_adapter_contains(entry)) return vf3_away_batch223_adapter(entry,s,ram);
        if(vf3_away_batch224_adapter_contains(entry)) return vf3_away_batch224_adapter(entry,s,ram);
        if(vf3_away_batch225_adapter_contains(entry)) return vf3_away_batch225_adapter(entry,s,ram);
        if(vf3_away_batch226_adapter_contains(entry)) return vf3_away_batch226_adapter(entry,s,ram);
        if(vf3_away_batch227_adapter_contains(entry)) return vf3_away_batch227_adapter(entry,s,ram);
        if(vf3_away_batch228_adapter_contains(entry)) return vf3_away_batch228_adapter(entry,s,ram);
        if(vf3_away_batch229_adapter_contains(entry)) return vf3_away_batch229_adapter(entry,s,ram);
        if(vf3_away_batch230_adapter_contains(entry)) return vf3_away_batch230_adapter(entry,s,ram);
        if(vf3_away_batch231_adapter_contains(entry)) return vf3_away_batch231_adapter(entry,s,ram);
        if(vf3_away_batch232_adapter_contains(entry)) return vf3_away_batch232_adapter(entry,s,ram);
        if(vf3_away_batch233_adapter_contains(entry)) return vf3_away_batch233_adapter(entry,s,ram);
        if(vf3_away_batch234_adapter_contains(entry)) return vf3_away_batch234_adapter(entry,s,ram);
        if(vf3_away_batch235_adapter_contains(entry)) return vf3_away_batch235_adapter(entry,s,ram);
        if(vf3_away_batch236_adapter_contains(entry)) return vf3_away_batch236_adapter(entry,s,ram);
        if(vf3_away_batch237_adapter_contains(entry)) return vf3_away_batch237_adapter(entry,s,ram);
        if(vf3_away_batch238_adapter_contains(entry)) return vf3_away_batch238_adapter(entry,s,ram);
        if(vf3_away_batch239_adapter_contains(entry)) return vf3_away_batch239_adapter(entry,s,ram);
        if(vf3_away_batch240_adapter_contains(entry)) return vf3_away_batch240_adapter(entry,s,ram);
        if(vf3_away_batch241_adapter_contains(entry)) return vf3_away_batch241_adapter(entry,s,ram);
        if(vf3_away_batch242_adapter_contains(entry)) return vf3_away_batch242_adapter(entry,s,ram);
        if(vf3_away_batch243_adapter_contains(entry)) return vf3_away_batch243_adapter(entry,s,ram);
        if(vf3_away_batch244_adapter_contains(entry)) return vf3_away_batch244_adapter(entry,s,ram);
        if(vf3_away_batch245_adapter_contains(entry)) return vf3_away_batch245_adapter(entry,s,ram);
        if(vf3_away_batch246_adapter_contains(entry)) return vf3_away_batch246_adapter(entry,s,ram);
        if(vf3_away_batch247_adapter_contains(entry)) return vf3_away_batch247_adapter(entry,s,ram);
        if(vf3_away_batch248_adapter_contains(entry)) return vf3_away_batch248_adapter(entry,s,ram);
        if(vf3_away_batch249_adapter_contains(entry)) return vf3_away_batch249_adapter(entry,s,ram);
        if(vf3_away_batch250_adapter_contains(entry)) return vf3_away_batch250_adapter(entry,s,ram);
        if(vf3_away_batch251_adapter_contains(entry)) return vf3_away_batch251_adapter(entry,s,ram);
        if(vf3_away_batch252_adapter_contains(entry)) return vf3_away_batch252_adapter(entry,s,ram);
        if(vf3_away_batch253_adapter_contains(entry)) return vf3_away_batch253_adapter(entry,s,ram);
        if(vf3_away_batch254_adapter_contains(entry)) return vf3_away_batch254_adapter(entry,s,ram);
        if(vf3_away_batch255_adapter_contains(entry)) return vf3_away_batch255_adapter(entry,s,ram);
        if(vf3_away_batch256_adapter_contains(entry)) return vf3_away_batch256_adapter(entry,s,ram);
        if(vf3_away_batch257_adapter_contains(entry)) return vf3_away_batch257_adapter(entry,s,ram);
        if(vf3_away_batch258_adapter_contains(entry)) return vf3_away_batch258_adapter(entry,s,ram);
        if(vf3_away_batch259_adapter_contains(entry)) return vf3_away_batch259_adapter(entry,s,ram);
        if(vf3_away_batch260_adapter_contains(entry)) return vf3_away_batch260_adapter(entry,s,ram);
        if(vf3_away_batch261_adapter_contains(entry)) return vf3_away_batch261_adapter(entry,s,ram);
        if(vf3_away_batch262_adapter_contains(entry)) return vf3_away_batch262_adapter(entry,s,ram);






        if(vf3_boot_rte_adapter_contains(entry)) return vf3_boot_rte_adapter(entry,s,ram);
        /* The off-inventory entry 0x8C0AE97E: the boot reaches it through a
         * function pointer, so the inventory's call graph never saw it and no
         * other module claims it. */
        if(vf3_offinv_adapter_contains(entry)) return vf3_offinv_adapter(entry,s,ram);
        if(vf3_offinv_b02_adapter_contains(entry)) return vf3_offinv_b02_adapter(entry,s,ram);
        if(vf3_offinv_b03_adapter_contains(entry)) return vf3_offinv_b03_adapter(entry,s,ram);
        if(vf3_offinv_b04_adapter_contains(entry)) return vf3_offinv_b04_adapter(entry,s,ram);
        extern int vf3_display_clip_recovery_contains(uint32_t);
        extern int vf3_display_clip_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        extern int vf3_display_light_recovery_contains(uint32_t);
        extern int vf3_display_light_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        extern int vf3_camera_dispatch_recovery_contains(uint32_t);
        extern int vf3_camera_dispatch_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        if(vf3_display_clip_recovery_contains(entry)) return vf3_display_clip_recovery(entry,s,ram);
        if(vf3_display_light_recovery_contains(entry)) return vf3_display_light_recovery(entry,s,ram);
        if(vf3_camera_dispatch_recovery_contains(entry)) return vf3_camera_dispatch_recovery(entry,s,ram);
        return vf3_matrix_adapter(entry,s,ram);
    }
    s->pc=R(16);
    return ram->oob==0;
}

/* Dispatcher entry. The two verification hooks wrap the generated chain so a
 * readable port can pre-empt any ported entry, and an entry no ported code
 * owns (the chain fails at that very address) can be answered by a recorded
 * oracle effect. Both hooks are NULL outside tests. */
static int vf3_matrix_family_dispatch(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    int ok, handled=0;
    /* The run's time is over (the budget hook has no more events to give): the
     * chain stopped at the address the budget ran out at, not at an address it
     * could not serve.  The missing hook is for the second case only: sending
     * the first one there makes the host report a missing port for a guest
     * that simply ran out of frames. */
    int out_of_time = 0;
    if(vf3_family_override) {
        ok=vf3_family_override(entry&0x1FFFFFFFu,s,ram,&handled);
        if(handled) return ok;
    }
    ok=vf3_matrix_family_core(entry,s,ram);
    /* A module that failed without naming the address it stopped at leaves
     * failed_pc empty; record the entry the chain could not serve so the
     * harness can name it instead of printing a bare zero. */
    if(!ok && !s->failed_pc && !s->lost_pc) s->lost_pc=entry;
    /* A module that reaches a register-indirect jump whose target it was not generated with stops at that target with the jump
     * already taken (delay slot done, pr kept). The target is owned by another module or by nobody: continue there as the tail
     * transfer it is. An exhausted step budget (counter wrapped) is not such a stop and is left to the caller. */
    while(!ok && s->failed_pc) {
        if(s->budget==0xFFFFFFFFu) {   /* the step budget ran out: the hook lets time pass (interrupts) and refills it, in place */
            const uint32_t more=vf3_family_budget_hook?vf3_family_budget_hook(s):0;
            if(!more) { out_of_time = 1; break; }
            s->budget=more;
        } else if(!vf3_family_tail_retry || (s->failed_pc&0x1FFFFFFFu)==(entry&0x1FFFFFFFu)) break;
        const uint32_t target=s->failed_pc;
        s->failed_pc=0;
        entry=target;
        /* A tail transfer resumes at a PC the caller never entered through a
         * jsr, so the entry hook above never sees it.  The hook here names
         * the address the dispatcher resumed at - the only way to tell which
         * code the guest actually ran. */
        if(vf3_family_tail_enter) vf3_family_tail_enter(target&0x1FFFFFFFu,s,ram,0);
        ok=vf3_matrix_family_core(entry,s,ram);
    }
    if(!ok && !out_of_time && vf3_family_missing && s->failed_pc==(entry&0x1FFFFFFFu)) {
        ok=vf3_family_missing(entry&0x1FFFFFFFu,s,ram,&handled);
        if(handled) return ok;
        ok=0;
    }
    if(!ok && vf3_family_fail) vf3_family_fail(entry&0x1FFFFFFFu,s,ram,&handled);
    return ok;
}
static int vf3_matrix_family_once(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    int ok;
    if(vf3_family_enter) vf3_family_enter(entry&0x1FFFFFFFu,s,ram,0);
    ok=vf3_matrix_family_dispatch(entry,s,ram);
    if(vf3_family_leave) vf3_family_leave(entry&0x1FFFFFFFu,s,ram,ok);
    return ok;
}
/* A call is finished when control is back at the address the caller put in pr.
 * The generated chain may hand back an earlier pc (a callee that tail-jumped
 * into a fragment, or whose own continuation lives in another adapter); with
 * vf3_family_complete_calls set, the continuation is run here, as a nested
 * dispatch, so its rts is consumed by this call and not by the caller adapter
 * that would otherwise execute the callee's tail inline and then return with
 * the caller's own resume address still pending. */
/* The budget hook: the guest's step budget ran out.  It gets the machine
 * state, because the events it dispatches (the interrupt handlers) have to
 * run with the registers the guest had at that point. */
uint32_t (*vf3_family_budget_hook)(vf3_matrix_state *s);
int vf3_family_tail_retry;      /* continue at the target of an indirect jump a module was not generated with */
uint32_t vf3_family_extra_stop;   /* a second address that ends a completion loop (0: none) */
int vf3_family_complete_calls;
int (*vf3_family_call_entry)(uint32_t entry);
int vf3_matrix_family(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    uint32_t want=s->v[16]&0x1FFFFFFFu;
    int ok=vf3_matrix_family_once(entry,s,ram);
    /* only a real call target owns its pr: a fragment seed entered in the middle of a function sees a
     * stale pr left by an inner call, and must hand its continuation back to the adapter that forwarded it */
    int complete=vf3_family_complete_calls && (!vf3_family_call_entry || vf3_family_call_entry(entry&0x1FFFFFFFu));
    while(complete && ok && (s->pc&0x1FFFFFFFu)!=want && (!vf3_family_extra_stop || (s->pc&0x1FFFFFFFu)!=(vf3_family_extra_stop&0x1FFFFFFFu))) {
        uint32_t next=s->pc;
        if((next&0x1FFFFFFFu)==(entry&0x1FFFFFFFu) && next==entry) break;
        ok=vf3_matrix_family_once(next,s,ram);
        if(ok && s->pc==next) break;
        entry=next;
    }
    return ok;
}
int vf3_matrix_family_readable(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    if(!vf3_fpu_supported(FPSCR)) return 0;
    return vf3_matrix_family_core(entry,s,ram);
}
