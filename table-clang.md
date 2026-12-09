| # | forme | V1 attendu | V1 main | V1 candidat | V2 attendu | V2 main | V2 candidat |
|---|---|---|---|---|---|---|---|
| 1 | external_function_joining_on_aliasing_parameters | handle | handle | handle | shared | **0** | shared |
| 2 | external_restart_hands_aliasing_parameter | handle | **handle, shared** | handle | shared | **0** | shared |
| 3 | function_address_in_unread_local_aliasing_parameters | handle | handle | handle | shared | **0** | shared |
| 4 | function_starting_and_joining_on_aliasing_parameters | handle | handle | handle | shared | **0** | shared |
| 5 | global_handle_helper_hands_parameter_aliasing_it | handle | **MJ, handle, shared** | handle | shared | **0** | shared |
| 6 | handle_through_global_pointer_handed_to_thread | handle | handle | handle | shared | **0** | shared |
| 7 | handle_through_global_pointer_read_again_after_a_call | handle | handle | handle | shared | **0** | shared |
| 8 | heap_handle_through_global_pointer_handed_to_thread | handle | handle | handle | shared | **0** | shared |
| 9 | helper_handed_handle_and_its_object_thread_rewrites_handle | handle | **MJ, handle, shared** | handle | shared | **0** | shared |
| 10 | helper_hands_thread_global_caller_passes_as_handle_object | handle | **MJ, handle, shared** | handle | shared | **0** | shared |
| 11 | helper_two_frames_down_handed_handle_and_its_object | handle | **MJ, handle, shared** | handle | shared | **0** | shared |
| 12 | restart_after_join_reads_pointer_joined_thread_rewrote | handle | **MJ, handle, shared** | handle | shared | **0** | shared |
| 13 | restart_hands_thread_parameter_aliasing_handle_object | handle | **handle, shared** | handle | shared | **0** | shared |
| 14 | restart_hands_thread_pointer_read_from_handle_object | handle | **TAEF, handle, shared** | handle | shared | **0** | shared |
| 15 | restart_one_call_down_hands_aliasing_parameter | handle | **handle, shared** | handle | shared | **0** | shared |
| 16 | restart_reads_pointer_an_unjoined_thread_rewrites | handle, meddler | **TAEF, handle, meddler, shared** | handle, meddler | meddler, shared | **meddler** | meddler, shared |
| 17 | restart_hands_interior_pointer_to_handle | handle | **handle, shared** | handle | shared | **0** | shared |

| fixture | main | candidat |
|---|---|---|
| data_race_caller_keeps_another_object_address_in_global_no_fp.c | 0 | 0 (=) |
| data_race_external_function_joining_on_distinct_parameters_no_fp.c | 0 | 0 (=) |
| data_race_external_global_handle_thread_calls_library_function_no_fp.c | 0 | 0 (=) |
| data_race_external_global_handle_thread_calls_unknown_function_race.c | 0 | DR main:26~writer:19 |
| data_race_external_global_handle_thread_handed_pointer_read_no_fp.c | 0 | 0 (=) |
| data_race_external_global_handle_thread_sorts_with_unknown_comparator_race.c | 0 | DR main:34~sorting:26 |
| data_race_external_restart_hands_another_object_no_fp.c | 0 | 0 (=) |
| data_race_function_address_in_unread_local_distinct_parameters_no_fp.c | 0 | 0 (=) |
| data_race_function_called_by_caller_keeps_another_object_address_no_fp.c | 0 | 0 (=) |
| data_race_function_starting_and_joining_on_distinct_parameters_no_fp.c | 0 | 0 (=) |
| data_race_global_handle_helper_hands_parameter_of_another_global_no_fp.c | 0 | 0 (=) |
| data_race_global_handle_thread_handed_heap_object_no_fp.c | 0 | 0 (=) |
| data_race_global_handle_thread_handed_pointer_read_from_memory_no_fp.c | 0 | 0 (=) |
| data_race_global_pointer_handle_thread_writing_value_no_fp.c | 0 | 0 (=) |
| data_race_handle_in_global_thread_writes_its_other_field_no_fp.c | 0 | 0 (=) |
| data_race_handle_through_global_pointer_thread_counts_atomically_no_fp.c | 0 | 0 (=) |
| data_race_handle_through_global_pointer_thread_handed_atomic_counter_no_fp.c | 0 | 0 (=) |
| data_race_handle_through_global_pointer_thread_handed_nothing_no_fp.c | 0 | 0 (=) |
| data_race_helper_handed_handle_and_another_object_no_fp.c | 0 | 0 (=) |
| data_race_helper_handed_handle_object_thread_writing_value_no_fp.c | 0 | 0 (=) |
| data_race_helper_handle_in_external_global_thread_calls_unknown_function_race.c | 0 | DR run:26~writer:19 |
| data_race_helper_hands_thread_another_global_than_handle_object_no_fp.c | 0 | 0 (=) |
| data_race_helper_reading_handle_and_thread_objects_in_two_fields_no_fp.c | 0 | 0 (=) |
| data_race_helper_reading_handle_object_thread_writing_value_no_fp.c | 0 | 0 (=) |
| data_race_helper_returned_identifier_never_joined_race.c | DR main:24~worker:11; MJ start_worker:17 | DR main:24~worker:11; MJ start_worker:17 (=) |
| data_race_helper_returns_identifier_of_thread_it_starts_no_fp.c | DR main:24~worker:11; MJ start_worker:17 | 0 |
| data_race_helper_returns_identifier_thread_may_rewrite_race.c | DR main:33~worker:19; DR start_worker:26~worker:18; MJ main:30; MJ start_worker:25; TAEF start_worker:25 | DR main:33~worker:19; DR start_worker:26~worker:18; MJ main:30; MJ start_worker:25; TAEF start_worker:25 (=) |
| data_race_helper_returns_last_identifier_of_loop_race.c | DR main:25~worker:11; DR worker:11~worker:11; MJ start_worker:18 | DR main:25~worker:11; DR worker:11~worker:11; MJ start_worker:18 (=) |
| data_race_helper_starting_in_loop_returns_last_saved_identifier_race.c | DR main:62~rewriting:38; DR main:64~rewriting:40; DR rewriting:40~rewriting:40; MJ restart:50 | DR main:62~rewriting:38; DR main:64~rewriting:40; DR rewriting:40~rewriting:40; MJ restart:50 (=) |
| data_race_helper_two_frames_down_thread_writing_another_field_no_fp.c | 0 | 0 (=) |
| data_race_join_result_written_into_field_read_next_no_fp.c | 0 | 0 (=) |
| data_race_local_handle_address_kept_thread_calls_unknown_function_race.c | 0 | DR main:28~writer:19 |
| data_race_locked_external_global_handle_address_read_from_memory_race.c | 0 | DR main:61~rewriting:38 |
| data_race_locked_function_called_through_global_pointer_with_one_object_race.c | 0 | DR work:55~rewriting:38 |
| data_race_locked_global_handle_address_in_pointer_initializer_race.c | 0 | DR main:61~rewriting:37 |
| data_race_locked_global_handle_thread_handed_pointer_read_from_global_race.c | 0 | DR main:58~rewriting:37 |
| data_race_locked_handle_address_in_local_written_twice_race.c | 0 | DR main:80~rewriting:42 |
| data_race_locked_handle_address_kept_by_recursive_helper_race.c | 0 | DR main:70~rewriting:50 |
| data_race_locked_handle_address_returned_by_function_race.c | 0 | DR main:81~rewriting:42 |
| data_race_locked_handle_callee_keeps_address_before_creation_race.c | 0 | DR main:79~rewriting:43 |
| data_race_locked_handle_callee_writes_other_object_before_reading_it_no_fp.c | 0 | 0 (=) |
| data_race_locked_handle_callee_writes_parameter_object_before_reading_it_race.c | 0 | DR start:63~rewriting:38 |
| data_race_locked_handle_caller_keeps_address_in_global_race.c | 0 | DR main:79~rewriting:43 |
| data_race_locked_handle_caller_writes_other_object_before_the_call_no_fp.c | 0 | 0 (=) |
| data_race_locked_handle_caller_writes_parameter_object_before_the_call_race.c | 0 | DR start:62~rewriting:38 |
| data_race_locked_handle_function_caller_calls_keeps_address_race.c | 0 | DR main:84~rewriting:43 |
| data_race_locked_handle_global_read_twice_around_a_local_write_no_fp.c | 0 | 0 (=) |
| data_race_locked_handle_global_read_twice_around_its_write_race.c | 0 | DR start:61~rewriting_next:39 |
| data_race_locked_handle_in_global_object_through_local_pointer_race.c | 0 | DR main:59~rewriting:37 |
| data_race_locked_handle_object_published_by_atomic_exchange_race.c | 0 | DR main:60~rewriting:40 |
| data_race_locked_handle_read_in_parameter_thread_handed_global_pointer_race.c | 0 | DR start:64~rewriting:39 |
| data_race_locked_handle_read_in_parameter_thread_handed_other_task_no_fp.c | 0 | 0 (=) |
| data_race_locked_handle_swapped_through_global_by_its_thread_race.c | 0 | DR main:56~rewriting:37 |
| data_race_locked_handle_thread_handed_pointer_a_call_returns_race.c | 0 | DR main:79~rewriting:42 |
| data_race_locked_handle_through_field_pointer_other_field_same_object_race.c | 0 | DR main:74~rewriting:42 |
| data_race_locked_handle_through_field_pointer_thread_handed_it_race.c | 0 | DR main:67~rewriting:37 |
| data_race_locked_handle_undefined_function_may_keep_address_race.c | 0 | DR main:83~rewriting:45 |
| data_race_locked_handle_weak_function_may_keep_address_race.c | 0 | DR main:87~rewriting:46 |
| data_race_locked_helper_called_through_address_with_one_object_race.c | 0 | DR work:54~rewriting:37 |
| data_race_locked_recursive_helper_hands_one_task_for_both_race.c | 0 | DR start:57~rewriting:37 |
| data_race_locked_static_helper_one_call_of_two_with_one_object_race.c | 0 | DR main:65~rewriting:37 |
| data_race_locked_thread_calls_pointer_swapping_its_handle_race.c | 0 | DR main:61~calling:44 |
| data_race_locked_thread_calls_weak_function_swapping_its_handle_race.c | 0 | DR main:60~calling:43 |
| data_race_locked_thread_sorts_with_comparator_read_from_memory_race.c | 0 | DR main:69~sorting:52 |
| data_race_locked_thread_sorts_with_comparator_swapping_its_handle_race.c | 0 | DR main:67~sorting:50 |
| data_race_locked_weak_thread_entry_may_be_replaced_race.c | 0 | DR rewriting:35~main:55 |
| data_race_recursion_starting_again_after_its_recursive_call_race.c | DR main:36~writing:20; DR writing:20~writing:20 | DR main:36~writing:20; DR writing:20~writing:20 (=) |
| data_race_recursion_starting_once_on_either_branch_no_fp.c | DR main:60~rewriting:37 | 0 |
| data_race_recursive_helper_bumps_handed_counter_no_fp.c | 0 | 0 (=) |
| data_race_recursive_helper_hands_other_task_no_fp.c | 0 | 0 (=) |
| data_race_recursive_helper_starts_two_threads_in_turn_no_fp.c | 0 | 0 (=) |
| data_race_restart_after_join_hands_pointer_read_from_object_no_fp.c | DR main:51~rewriting:32 | 0 |
| data_race_restart_after_join_reads_pointer_joined_thread_left_no_fp.c | DR main:53~rewriting:35 | 0 |
| data_race_restart_hands_handle_object_to_thread_writing_nothing_no_fp.c | 0 | 0 (=) |
| data_race_restart_hands_thread_another_object_no_fp.c | 0 | 0 (=) |
| data_race_restart_one_call_down_hands_another_object_no_fp.c | 0 | 0 (=) |
| data_race_restart_returning_saved_identifier_called_in_loop_race.c | DR main:60~rewriting:38,main:59; DR main:62~rewriting:40; DR rewriting:40~rewriting:40; MJ restart:47 | DR main:60~rewriting:38,main:59; DR main:62~rewriting:40; DR rewriting:40~rewriting:40; MJ restart:47 (=) |
| data_race_restart_returns_saved_identifier_shared_read_before_join_race.c | DR main:60~rewriting:38; DR main:61~rewriting:40 | DR main:60~rewriting:38; DR main:61~rewriting:40 (=) |
| data_race_restart_saved_identifier_join_failure_branch_race.c | DR main:59~rewriting:37; DR main:62~rewriting:39 | DR main:59~rewriting:37; DR main:62~rewriting:39 (=) |
| data_race_restart_saved_identifier_join_success_branch_race.c | DR main:59~rewriting:37; DR main:62~rewriting:39 | DR main:59~rewriting:37 |
| data_race_restart_saved_identifier_returned_through_wrapper_race.c | DR main:66~rewriting:38; DR main:68~rewriting:40 | DR main:66~rewriting:38 |
| data_race_restart_whose_address_is_kept_hands_another_object_no_fp.c | 0 | 0 (=) |
| data_race_saved_identifier_other_thread_rewrites_handle_race.c | DR main:50~writer:25; DR start:38~meddler:31,main:48; MJ start:37 | DR main:50~writer:25; DR start:38~meddler:31,main:48; MJ start:37 (=) |
| data_race_saved_identifier_other_thread_writes_other_field_no_fp.c | DR main:48~writer:23; MJ start:35 | 0 |
| data_race_static_global_handle_thread_calls_unknown_function_no_fp.c | 0 | 0 (=) |
| data_race_static_global_handle_thread_sorts_with_unknown_comparator_no_fp.c | 0 | 0 (=) |
| data_race_thread_calls_helper_starting_into_global_holding_its_handle_race.c | 0 | DR main:58~restarting:41 |
| data_race_thread_calls_pointer_leaving_its_handle_no_fp.c | 0 | 0 (=) |
| data_race_thread_sorts_with_comparator_leaving_its_handle_no_fp.c | 0 | 0 (=) |
| data_race_thread_starts_another_into_global_holding_its_handle_race.c | 0 | DR main:53~restarting:36 |
| thread_argument_handle_rewritten_between_creation_and_helper_join.c | MJ main:30; TAEF main:31 | MJ main:30; TAEF main:31 (=) |
| thread_argument_helper_reads_task_address_back_before_its_join.c | MJ main:33; TAEF main:34 | MJ main:33; TAEF main:34 (=) |
| thread_argument_joined_by_helper_returning_compared_identifier_no_fp.c | 0 | 0 (=) |
| thread_argument_task_address_read_back_before_helper_join.c | MJ main:31; TAEF main:32 | MJ main:31; TAEF main:32 (=) |
| thread_argument_task_address_read_back_by_thread_before_join.c | MJ main:39; TAEF main:40 | MJ main:39; TAEF main:40 (=) |
| thread_argument_thread_started_before_helper_join_rewrites_handle.c | DR stop:31~meddler:26; MJ main:37; TAEF main:38 | DR stop:31~meddler:26; MJ main:37; TAEF main:38 (=) |
| thread_argument_thread_started_before_helper_join_writes_other_field_no_fp.c | TAEF main:38 | 0 |
| thread_argument_thread_stores_task_address_and_rewrites_through_it.c | MJ main:40; TAEF main:41 | MJ main:40; TAEF main:41 (=) |
| thread_argument_thread_stores_task_address_main_reads_it_back.c | MJ main:38; TAEF main:39 | MJ main:38; TAEF main:39 (=) |
| data_race_helper_copying_identifier_in_loop_returns_last_copy_race.c | DR main:30~worker:12; DR worker:12~worker:12; MJ start_workers:21 | DR main:30~worker:12; DR worker:12~worker:12; MJ start_workers:21 (=) |
| data_race_helper_called_in_loop_returns_identifier_joined_once_race.c | DR main:28~worker:13; DR worker:13~worker:13; MJ start_worker:19 | DR main:28~worker:13; DR worker:13~worker:13; MJ start_worker:19 (=) |
| data_race_saved_identifier_handle_restarted_before_copy_race.c | DR main:40~writer:24; MJ start:30 | DR main:40~writer:24; MJ start:30 (=) |
| data_race_saved_identifier_thread_replaces_global_handle_without_gate_race.c | DR main:44~writer:28; DR start:35~writer:27; MJ main:41; MJ start:34 | DR main:44~writer:28; DR start:35~writer:27; MJ main:41; MJ start:34 (=) |
| data_race_saved_identifier_escaping_helper_beside_main_writing_handle_race.c | DR main:49~rewriting:29; DR run_task:41~rewriting:31; MJ main:48 | DR main:49~rewriting:29; DR run_task:41~rewriting:31; MJ main:48 (=) |
| data_race_thread_storing_pointer_read_from_its_object_in_global_peer_swaps_handles_race.c | DR main:80~writer:40 | DR main:80~writer:40 (=) |
| data_race_thread_storing_its_object_in_itself_through_condition_peer_swaps_handles_race.c | DR main:77~writer:39 | DR main:77~writer:39 (=) |
| data_race_locked_thread_moving_neighbours_spare_into_its_handle_no_fp.c | 0 | 0 (=) |
| data_race_thread_copying_pointer_within_next_task_no_fp.c | 0 | 0 (=) |
