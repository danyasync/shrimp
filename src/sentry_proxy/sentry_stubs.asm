.data
PUBLIC slots
slots QWORD 395 DUP(0)
.code
sentry__backend_preload PROC
    jmp QWORD PTR [slots + 0]
sentry__backend_preload ENDP
sentry__value_from_json PROC
    jmp QWORD PTR [slots + 8]
sentry__value_from_json ENDP
sentry_add_breadcrumb PROC
    jmp QWORD PTR [slots + 16]
sentry_add_breadcrumb ENDP
sentry_app_hang_heartbeat PROC
    jmp QWORD PTR [slots + 24]
sentry_app_hang_heartbeat ENDP
sentry_attach_bytes PROC
    jmp QWORD PTR [slots + 32]
sentry_attach_bytes ENDP
sentry_attach_bytes_n PROC
    jmp QWORD PTR [slots + 40]
sentry_attach_bytes_n ENDP
sentry_attach_bytesw PROC
    jmp QWORD PTR [slots + 48]
sentry_attach_bytesw ENDP
sentry_attach_bytesw_n PROC
    jmp QWORD PTR [slots + 56]
sentry_attach_bytesw_n ENDP
sentry_attach_file PROC
    jmp QWORD PTR [slots + 64]
sentry_attach_file ENDP
sentry_attach_file_n PROC
    jmp QWORD PTR [slots + 72]
sentry_attach_file_n ENDP
sentry_attach_filew PROC
    jmp QWORD PTR [slots + 80]
sentry_attach_filew ENDP
sentry_attach_filew_n PROC
    jmp QWORD PTR [slots + 88]
sentry_attach_filew_n ENDP
sentry_attachment_set_content_type PROC
    jmp QWORD PTR [slots + 96]
sentry_attachment_set_content_type ENDP
sentry_attachment_set_content_type_n PROC
    jmp QWORD PTR [slots + 104]
sentry_attachment_set_content_type_n ENDP
sentry_attachment_set_filename PROC
    jmp QWORD PTR [slots + 112]
sentry_attachment_set_filename ENDP
sentry_attachment_set_filename_n PROC
    jmp QWORD PTR [slots + 120]
sentry_attachment_set_filename_n ENDP
sentry_attachment_set_filenamew PROC
    jmp QWORD PTR [slots + 128]
sentry_attachment_set_filenamew ENDP
sentry_attachment_set_filenamew_n PROC
    jmp QWORD PTR [slots + 136]
sentry_attachment_set_filenamew_n ENDP
sentry_attachment_set_type PROC
    jmp QWORD PTR [slots + 144]
sentry_attachment_set_type ENDP
sentry_attachment_set_type_n PROC
    jmp QWORD PTR [slots + 152]
sentry_attachment_set_type_n ENDP
sentry_capture_envelope PROC
    jmp QWORD PTR [slots + 160]
sentry_capture_envelope ENDP
sentry_capture_event PROC
    jmp QWORD PTR [slots + 168]
sentry_capture_event ENDP
sentry_capture_event_with_scope PROC
    jmp QWORD PTR [slots + 176]
sentry_capture_event_with_scope ENDP
sentry_capture_feedback PROC
    jmp QWORD PTR [slots + 184]
sentry_capture_feedback ENDP
sentry_capture_feedback_with_hint PROC
    jmp QWORD PTR [slots + 192]
sentry_capture_feedback_with_hint ENDP
sentry_capture_minidump PROC
    jmp QWORD PTR [slots + 200]
sentry_capture_minidump ENDP
sentry_capture_minidump_n PROC
    jmp QWORD PTR [slots + 208]
sentry_capture_minidump_n ENDP
sentry_capture_minidumpw PROC
    jmp QWORD PTR [slots + 216]
sentry_capture_minidumpw ENDP
sentry_capture_minidumpw_n PROC
    jmp QWORD PTR [slots + 224]
sentry_capture_minidumpw_n ENDP
sentry_capture_user_feedback PROC
    jmp QWORD PTR [slots + 232]
sentry_capture_user_feedback ENDP
sentry_clear_attachments PROC
    jmp QWORD PTR [slots + 240]
sentry_clear_attachments ENDP
sentry_clear_crashed_last_run PROC
    jmp QWORD PTR [slots + 248]
sentry_clear_crashed_last_run ENDP
sentry_clear_modulecache PROC
    jmp QWORD PTR [slots + 256]
sentry_clear_modulecache ENDP
sentry_close PROC
    jmp QWORD PTR [slots + 264]
sentry_close ENDP
sentry_end_session PROC
    jmp QWORD PTR [slots + 272]
sentry_end_session ENDP
sentry_end_session_with_status PROC
    jmp QWORD PTR [slots + 280]
sentry_end_session_with_status ENDP
sentry_envelope_deserialize PROC
    jmp QWORD PTR [slots + 288]
sentry_envelope_deserialize ENDP
sentry_envelope_free PROC
    jmp QWORD PTR [slots + 296]
sentry_envelope_free ENDP
sentry_envelope_get_event PROC
    jmp QWORD PTR [slots + 304]
sentry_envelope_get_event ENDP
sentry_envelope_get_header PROC
    jmp QWORD PTR [slots + 312]
sentry_envelope_get_header ENDP
sentry_envelope_get_header_n PROC
    jmp QWORD PTR [slots + 320]
sentry_envelope_get_header_n ENDP
sentry_envelope_get_transaction PROC
    jmp QWORD PTR [slots + 328]
sentry_envelope_get_transaction ENDP
sentry_envelope_read_from_file PROC
    jmp QWORD PTR [slots + 336]
sentry_envelope_read_from_file ENDP
sentry_envelope_read_from_file_n PROC
    jmp QWORD PTR [slots + 344]
sentry_envelope_read_from_file_n ENDP
sentry_envelope_read_from_filew PROC
    jmp QWORD PTR [slots + 352]
sentry_envelope_read_from_filew ENDP
sentry_envelope_read_from_filew_n PROC
    jmp QWORD PTR [slots + 360]
sentry_envelope_read_from_filew_n ENDP
sentry_envelope_serialize PROC
    jmp QWORD PTR [slots + 368]
sentry_envelope_serialize ENDP
sentry_envelope_write_to_file PROC
    jmp QWORD PTR [slots + 376]
sentry_envelope_write_to_file ENDP
sentry_envelope_write_to_file_n PROC
    jmp QWORD PTR [slots + 384]
sentry_envelope_write_to_file_n ENDP
sentry_event_add_exception PROC
    jmp QWORD PTR [slots + 392]
sentry_event_add_exception ENDP
sentry_event_add_thread PROC
    jmp QWORD PTR [slots + 400]
sentry_event_add_thread ENDP
sentry_event_value_add_stacktrace PROC
    jmp QWORD PTR [slots + 408]
sentry_event_value_add_stacktrace ENDP
sentry_flush PROC
    jmp QWORD PTR [slots + 416]
sentry_flush ENDP
sentry_free PROC
    jmp QWORD PTR [slots + 424]
sentry_free ENDP
sentry_get_crashed_last_run PROC
    jmp QWORD PTR [slots + 432]
sentry_get_crashed_last_run ENDP
sentry_get_modules_list PROC
    jmp QWORD PTR [slots + 440]
sentry_get_modules_list ENDP
sentry_handle_exception PROC
    jmp QWORD PTR [slots + 448]
sentry_handle_exception ENDP
sentry_hint_attach_bytes PROC
    jmp QWORD PTR [slots + 456]
sentry_hint_attach_bytes ENDP
sentry_hint_attach_bytes_n PROC
    jmp QWORD PTR [slots + 464]
sentry_hint_attach_bytes_n ENDP
sentry_hint_attach_bytesw PROC
    jmp QWORD PTR [slots + 472]
sentry_hint_attach_bytesw ENDP
sentry_hint_attach_bytesw_n PROC
    jmp QWORD PTR [slots + 480]
sentry_hint_attach_bytesw_n ENDP
sentry_hint_attach_file PROC
    jmp QWORD PTR [slots + 488]
sentry_hint_attach_file ENDP
sentry_hint_attach_file_n PROC
    jmp QWORD PTR [slots + 496]
sentry_hint_attach_file_n ENDP
sentry_hint_attach_filew PROC
    jmp QWORD PTR [slots + 504]
sentry_hint_attach_filew ENDP
sentry_hint_attach_filew_n PROC
    jmp QWORD PTR [slots + 512]
sentry_hint_attach_filew_n ENDP
sentry_hint_new PROC
    jmp QWORD PTR [slots + 520]
sentry_hint_new ENDP
sentry_init PROC
    jmp QWORD PTR [slots + 528]
sentry_init ENDP
sentry_local_scope_new PROC
    jmp QWORD PTR [slots + 536]
sentry_local_scope_new ENDP
sentry_log PROC
    jmp QWORD PTR [slots + 544]
sentry_log ENDP
sentry_log_debug PROC
    jmp QWORD PTR [slots + 552]
sentry_log_debug ENDP
sentry_log_error PROC
    jmp QWORD PTR [slots + 560]
sentry_log_error ENDP
sentry_log_fatal PROC
    jmp QWORD PTR [slots + 568]
sentry_log_fatal ENDP
sentry_log_info PROC
    jmp QWORD PTR [slots + 576]
sentry_log_info ENDP
sentry_log_trace PROC
    jmp QWORD PTR [slots + 584]
sentry_log_trace ENDP
sentry_log_warn PROC
    jmp QWORD PTR [slots + 592]
sentry_log_warn ENDP
sentry_malloc PROC
    jmp QWORD PTR [slots + 600]
sentry_malloc ENDP
sentry_metrics_count PROC
    jmp QWORD PTR [slots + 608]
sentry_metrics_count ENDP
sentry_metrics_distribution PROC
    jmp QWORD PTR [slots + 616]
sentry_metrics_distribution ENDP
sentry_metrics_gauge PROC
    jmp QWORD PTR [slots + 624]
sentry_metrics_gauge ENDP
sentry_new_function_transport PROC
    jmp QWORD PTR [slots + 632]
sentry_new_function_transport ENDP
sentry_options_add_attachment PROC
    jmp QWORD PTR [slots + 640]
sentry_options_add_attachment ENDP
sentry_options_add_attachment_n PROC
    jmp QWORD PTR [slots + 648]
sentry_options_add_attachment_n ENDP
sentry_options_add_attachmentw PROC
    jmp QWORD PTR [slots + 656]
sentry_options_add_attachmentw ENDP
sentry_options_add_attachmentw_n PROC
    jmp QWORD PTR [slots + 664]
sentry_options_add_attachmentw_n ENDP
sentry_options_add_view_hierarchy PROC
    jmp QWORD PTR [slots + 672]
sentry_options_add_view_hierarchy ENDP
sentry_options_add_view_hierarchy_n PROC
    jmp QWORD PTR [slots + 680]
sentry_options_add_view_hierarchy_n ENDP
sentry_options_add_view_hierarchyw PROC
    jmp QWORD PTR [slots + 688]
sentry_options_add_view_hierarchyw ENDP
sentry_options_add_view_hierarchyw_n PROC
    jmp QWORD PTR [slots + 696]
sentry_options_add_view_hierarchyw_n ENDP
sentry_options_free PROC
    jmp QWORD PTR [slots + 704]
sentry_options_free ENDP
sentry_options_get_app_hang_timeout PROC
    jmp QWORD PTR [slots + 712]
sentry_options_get_app_hang_timeout ENDP
sentry_options_get_auto_session_tracking PROC
    jmp QWORD PTR [slots + 720]
sentry_options_get_auto_session_tracking ENDP
sentry_options_get_ca_certs PROC
    jmp QWORD PTR [slots + 728]
sentry_options_get_ca_certs ENDP
sentry_options_get_cache_keep PROC
    jmp QWORD PTR [slots + 736]
sentry_options_get_cache_keep ENDP
sentry_options_get_crash_reporting_mode PROC
    jmp QWORD PTR [slots + 744]
sentry_options_get_crash_reporting_mode ENDP
sentry_options_get_crash_upload_mode PROC
    jmp QWORD PTR [slots + 752]
sentry_options_get_crash_upload_mode ENDP
sentry_options_get_debug PROC
    jmp QWORD PTR [slots + 760]
sentry_options_get_debug ENDP
sentry_options_get_dist PROC
    jmp QWORD PTR [slots + 768]
sentry_options_get_dist ENDP
sentry_options_get_dsn PROC
    jmp QWORD PTR [slots + 776]
sentry_options_get_dsn ENDP
sentry_options_get_enable_app_hang_tracking PROC
    jmp QWORD PTR [slots + 784]
sentry_options_get_enable_app_hang_tracking ENDP
sentry_options_get_enable_large_attachments PROC
    jmp QWORD PTR [slots + 792]
sentry_options_get_enable_large_attachments ENDP
sentry_options_get_enable_logs PROC
    jmp QWORD PTR [slots + 800]
sentry_options_get_enable_logs ENDP
sentry_options_get_enable_metrics PROC
    jmp QWORD PTR [slots + 808]
sentry_options_get_enable_metrics ENDP
sentry_options_get_environment PROC
    jmp QWORD PTR [slots + 816]
sentry_options_get_environment ENDP
sentry_options_get_http_proxy PROC
    jmp QWORD PTR [slots + 824]
sentry_options_get_http_proxy ENDP
sentry_options_get_http_retry PROC
    jmp QWORD PTR [slots + 832]
sentry_options_get_http_retry ENDP
sentry_options_get_logs_with_attributes PROC
    jmp QWORD PTR [slots + 840]
sentry_options_get_logs_with_attributes ENDP
sentry_options_get_max_breadcrumbs PROC
    jmp QWORD PTR [slots + 848]
sentry_options_get_max_breadcrumbs ENDP
sentry_options_get_max_spans PROC
    jmp QWORD PTR [slots + 856]
sentry_options_get_max_spans ENDP
sentry_options_get_propagate_traceparent PROC
    jmp QWORD PTR [slots + 864]
sentry_options_get_propagate_traceparent ENDP
sentry_options_get_proxy PROC
    jmp QWORD PTR [slots + 872]
sentry_options_get_proxy ENDP
sentry_options_get_release PROC
    jmp QWORD PTR [slots + 880]
sentry_options_get_release ENDP
sentry_options_get_require_user_consent PROC
    jmp QWORD PTR [slots + 888]
sentry_options_get_require_user_consent ENDP
sentry_options_get_sample_rate PROC
    jmp QWORD PTR [slots + 896]
sentry_options_get_sample_rate ENDP
sentry_options_get_sdk_name PROC
    jmp QWORD PTR [slots + 904]
sentry_options_get_sdk_name ENDP
sentry_options_get_send_client_reports PROC
    jmp QWORD PTR [slots + 912]
sentry_options_get_send_client_reports ENDP
sentry_options_get_shutdown_timeout PROC
    jmp QWORD PTR [slots + 920]
sentry_options_get_shutdown_timeout ENDP
sentry_options_get_strict_trace_continuation PROC
    jmp QWORD PTR [slots + 928]
sentry_options_get_strict_trace_continuation ENDP
sentry_options_get_symbolize_stacktraces PROC
    jmp QWORD PTR [slots + 936]
sentry_options_get_symbolize_stacktraces ENDP
sentry_options_get_traces_sample_rate PROC
    jmp QWORD PTR [slots + 944]
sentry_options_get_traces_sample_rate ENDP
sentry_options_get_transfer_timeout PROC
    jmp QWORD PTR [slots + 952]
sentry_options_get_transfer_timeout ENDP
sentry_options_get_transport_thread_name PROC
    jmp QWORD PTR [slots + 960]
sentry_options_get_transport_thread_name ENDP
sentry_options_get_user_agent PROC
    jmp QWORD PTR [slots + 968]
sentry_options_get_user_agent ENDP
sentry_options_new PROC
    jmp QWORD PTR [slots + 976]
sentry_options_new ENDP
sentry_options_set_app_hang_timeout PROC
    jmp QWORD PTR [slots + 984]
sentry_options_set_app_hang_timeout ENDP
sentry_options_set_attach_screenshot PROC
    jmp QWORD PTR [slots + 992]
sentry_options_set_attach_screenshot ENDP
sentry_options_set_attach_session_replay PROC
    jmp QWORD PTR [slots + 1000]
sentry_options_set_attach_session_replay ENDP
sentry_options_set_auto_session_tracking PROC
    jmp QWORD PTR [slots + 1008]
sentry_options_set_auto_session_tracking ENDP
sentry_options_set_backend PROC
    jmp QWORD PTR [slots + 1016]
sentry_options_set_backend ENDP
sentry_options_set_before_breadcrumb PROC
    jmp QWORD PTR [slots + 1024]
sentry_options_set_before_breadcrumb ENDP
sentry_options_set_before_screenshot PROC
    jmp QWORD PTR [slots + 1032]
sentry_options_set_before_screenshot ENDP
sentry_options_set_before_send PROC
    jmp QWORD PTR [slots + 1040]
sentry_options_set_before_send ENDP
sentry_options_set_before_send_log PROC
    jmp QWORD PTR [slots + 1048]
sentry_options_set_before_send_log ENDP
sentry_options_set_before_send_metric PROC
    jmp QWORD PTR [slots + 1056]
sentry_options_set_before_send_metric ENDP
sentry_options_set_before_transaction PROC
    jmp QWORD PTR [slots + 1064]
sentry_options_set_before_transaction ENDP
sentry_options_set_ca_certs PROC
    jmp QWORD PTR [slots + 1072]
sentry_options_set_ca_certs ENDP
sentry_options_set_ca_certs_n PROC
    jmp QWORD PTR [slots + 1080]
sentry_options_set_ca_certs_n ENDP
sentry_options_set_cache_keep PROC
    jmp QWORD PTR [slots + 1088]
sentry_options_set_cache_keep ENDP
sentry_options_set_cache_max_age PROC
    jmp QWORD PTR [slots + 1096]
sentry_options_set_cache_max_age ENDP
sentry_options_set_cache_max_items PROC
    jmp QWORD PTR [slots + 1104]
sentry_options_set_cache_max_items ENDP
sentry_options_set_cache_max_size PROC
    jmp QWORD PTR [slots + 1112]
sentry_options_set_cache_max_size ENDP
sentry_options_set_crash_reporting_mode PROC
    jmp QWORD PTR [slots + 1120]
sentry_options_set_crash_reporting_mode ENDP
sentry_options_set_crash_upload_mode PROC
    jmp QWORD PTR [slots + 1128]
sentry_options_set_crash_upload_mode ENDP
sentry_options_set_crashpad_limit_stack_capture_to_sp PROC
    jmp QWORD PTR [slots + 1136]
sentry_options_set_crashpad_limit_stack_capture_to_sp ENDP
sentry_options_set_crashpad_wait_for_upload PROC
    jmp QWORD PTR [slots + 1144]
sentry_options_set_crashpad_wait_for_upload ENDP
sentry_options_set_database_path PROC
    jmp QWORD PTR [slots + 1152]
sentry_options_set_database_path ENDP
sentry_options_set_database_path_n PROC
    jmp QWORD PTR [slots + 1160]
sentry_options_set_database_path_n ENDP
sentry_options_set_database_pathw PROC
    jmp QWORD PTR [slots + 1168]
sentry_options_set_database_pathw ENDP
sentry_options_set_database_pathw_n PROC
    jmp QWORD PTR [slots + 1176]
sentry_options_set_database_pathw_n ENDP
sentry_options_set_debug PROC
    jmp QWORD PTR [slots + 1184]
sentry_options_set_debug ENDP
sentry_options_set_dist PROC
    jmp QWORD PTR [slots + 1192]
sentry_options_set_dist ENDP
sentry_options_set_dist_n PROC
    jmp QWORD PTR [slots + 1200]
sentry_options_set_dist_n ENDP
sentry_options_set_dsn PROC
    jmp QWORD PTR [slots + 1208]
sentry_options_set_dsn ENDP
sentry_options_set_dsn_n PROC
    jmp QWORD PTR [slots + 1216]
sentry_options_set_dsn_n ENDP
sentry_options_set_enable_app_hang_tracking PROC
    jmp QWORD PTR [slots + 1224]
sentry_options_set_enable_app_hang_tracking ENDP
sentry_options_set_enable_large_attachments PROC
    jmp QWORD PTR [slots + 1232]
sentry_options_set_enable_large_attachments ENDP
sentry_options_set_enable_logs PROC
    jmp QWORD PTR [slots + 1240]
sentry_options_set_enable_logs ENDP
sentry_options_set_enable_metrics PROC
    jmp QWORD PTR [slots + 1248]
sentry_options_set_enable_metrics ENDP
sentry_options_set_environment PROC
    jmp QWORD PTR [slots + 1256]
sentry_options_set_environment ENDP
sentry_options_set_environment_n PROC
    jmp QWORD PTR [slots + 1264]
sentry_options_set_environment_n ENDP
sentry_options_set_external_crash_reporter_path PROC
    jmp QWORD PTR [slots + 1272]
sentry_options_set_external_crash_reporter_path ENDP
sentry_options_set_external_crash_reporter_path_n PROC
    jmp QWORD PTR [slots + 1280]
sentry_options_set_external_crash_reporter_path_n ENDP
sentry_options_set_external_crash_reporter_pathw PROC
    jmp QWORD PTR [slots + 1288]
sentry_options_set_external_crash_reporter_pathw ENDP
sentry_options_set_external_crash_reporter_pathw_n PROC
    jmp QWORD PTR [slots + 1296]
sentry_options_set_external_crash_reporter_pathw_n ENDP
sentry_options_set_handler_path PROC
    jmp QWORD PTR [slots + 1304]
sentry_options_set_handler_path ENDP
sentry_options_set_handler_path_n PROC
    jmp QWORD PTR [slots + 1312]
sentry_options_set_handler_path_n ENDP
sentry_options_set_handler_pathw PROC
    jmp QWORD PTR [slots + 1320]
sentry_options_set_handler_pathw ENDP
sentry_options_set_handler_pathw_n PROC
    jmp QWORD PTR [slots + 1328]
sentry_options_set_handler_pathw_n ENDP
sentry_options_set_http_proxy PROC
    jmp QWORD PTR [slots + 1336]
sentry_options_set_http_proxy ENDP
sentry_options_set_http_proxy_n PROC
    jmp QWORD PTR [slots + 1344]
sentry_options_set_http_proxy_n ENDP
sentry_options_set_http_retry PROC
    jmp QWORD PTR [slots + 1352]
sentry_options_set_http_retry ENDP
sentry_options_set_logger PROC
    jmp QWORD PTR [slots + 1360]
sentry_options_set_logger ENDP
sentry_options_set_logger_enabled_when_crashed PROC
    jmp QWORD PTR [slots + 1368]
sentry_options_set_logger_enabled_when_crashed ENDP
sentry_options_set_logger_level PROC
    jmp QWORD PTR [slots + 1376]
sentry_options_set_logger_level ENDP
sentry_options_set_logs_with_attributes PROC
    jmp QWORD PTR [slots + 1384]
sentry_options_set_logs_with_attributes ENDP
sentry_options_set_max_breadcrumbs PROC
    jmp QWORD PTR [slots + 1392]
sentry_options_set_max_breadcrumbs ENDP
sentry_options_set_max_spans PROC
    jmp QWORD PTR [slots + 1400]
sentry_options_set_max_spans ENDP
sentry_options_set_minidump_mode PROC
    jmp QWORD PTR [slots + 1408]
sentry_options_set_minidump_mode ENDP
sentry_options_set_on_crash PROC
    jmp QWORD PTR [slots + 1416]
sentry_options_set_on_crash ENDP
sentry_options_set_org_id PROC
    jmp QWORD PTR [slots + 1424]
sentry_options_set_org_id ENDP
sentry_options_set_org_id_n PROC
    jmp QWORD PTR [slots + 1432]
sentry_options_set_org_id_n ENDP
sentry_options_set_propagate_traceparent PROC
    jmp QWORD PTR [slots + 1440]
sentry_options_set_propagate_traceparent ENDP
sentry_options_set_proxy PROC
    jmp QWORD PTR [slots + 1448]
sentry_options_set_proxy ENDP
sentry_options_set_proxy_n PROC
    jmp QWORD PTR [slots + 1456]
sentry_options_set_proxy_n ENDP
sentry_options_set_release PROC
    jmp QWORD PTR [slots + 1464]
sentry_options_set_release ENDP
sentry_options_set_release_n PROC
    jmp QWORD PTR [slots + 1472]
sentry_options_set_release_n ENDP
sentry_options_set_require_user_consent PROC
    jmp QWORD PTR [slots + 1480]
sentry_options_set_require_user_consent ENDP
sentry_options_set_sample_rate PROC
    jmp QWORD PTR [slots + 1488]
sentry_options_set_sample_rate ENDP
sentry_options_set_sdk_name PROC
    jmp QWORD PTR [slots + 1496]
sentry_options_set_sdk_name ENDP
sentry_options_set_sdk_name_n PROC
    jmp QWORD PTR [slots + 1504]
sentry_options_set_sdk_name_n ENDP
sentry_options_set_send_client_reports PROC
    jmp QWORD PTR [slots + 1512]
sentry_options_set_send_client_reports ENDP
sentry_options_set_session_replay_duration PROC
    jmp QWORD PTR [slots + 1520]
sentry_options_set_session_replay_duration ENDP
sentry_options_set_shutdown_timeout PROC
    jmp QWORD PTR [slots + 1528]
sentry_options_set_shutdown_timeout ENDP
sentry_options_set_strict_trace_continuation PROC
    jmp QWORD PTR [slots + 1536]
sentry_options_set_strict_trace_continuation ENDP
sentry_options_set_symbolize_stacktraces PROC
    jmp QWORD PTR [slots + 1544]
sentry_options_set_symbolize_stacktraces ENDP
sentry_options_set_system_crash_reporter_enabled PROC
    jmp QWORD PTR [slots + 1552]
sentry_options_set_system_crash_reporter_enabled ENDP
sentry_options_set_traces_sample_rate PROC
    jmp QWORD PTR [slots + 1560]
sentry_options_set_traces_sample_rate ENDP
sentry_options_set_traces_sampler PROC
    jmp QWORD PTR [slots + 1568]
sentry_options_set_traces_sampler ENDP
sentry_options_set_transfer_timeout PROC
    jmp QWORD PTR [slots + 1576]
sentry_options_set_transfer_timeout ENDP
sentry_options_set_transport PROC
    jmp QWORD PTR [slots + 1584]
sentry_options_set_transport ENDP
sentry_options_set_transport_thread_name PROC
    jmp QWORD PTR [slots + 1592]
sentry_options_set_transport_thread_name ENDP
sentry_options_set_transport_thread_name_n PROC
    jmp QWORD PTR [slots + 1600]
sentry_options_set_transport_thread_name_n ENDP
sentry_regenerate_trace PROC
    jmp QWORD PTR [slots + 1608]
sentry_regenerate_trace ENDP
sentry_reinstall_backend PROC
    jmp QWORD PTR [slots + 1616]
sentry_reinstall_backend ENDP
sentry_remove_attachment PROC
    jmp QWORD PTR [slots + 1624]
sentry_remove_attachment ENDP
sentry_remove_attribute PROC
    jmp QWORD PTR [slots + 1632]
sentry_remove_attribute ENDP
sentry_remove_attribute_n PROC
    jmp QWORD PTR [slots + 1640]
sentry_remove_attribute_n ENDP
sentry_remove_context PROC
    jmp QWORD PTR [slots + 1648]
sentry_remove_context ENDP
sentry_remove_context_n PROC
    jmp QWORD PTR [slots + 1656]
sentry_remove_context_n ENDP
sentry_remove_extra PROC
    jmp QWORD PTR [slots + 1664]
sentry_remove_extra ENDP
sentry_remove_extra_n PROC
    jmp QWORD PTR [slots + 1672]
sentry_remove_extra_n ENDP
sentry_remove_fingerprint PROC
    jmp QWORD PTR [slots + 1680]
sentry_remove_fingerprint ENDP
sentry_remove_tag PROC
    jmp QWORD PTR [slots + 1688]
sentry_remove_tag ENDP
sentry_remove_tag_n PROC
    jmp QWORD PTR [slots + 1696]
sentry_remove_tag_n ENDP
sentry_remove_user PROC
    jmp QWORD PTR [slots + 1704]
sentry_remove_user ENDP
sentry_scope_add_breadcrumb PROC
    jmp QWORD PTR [slots + 1712]
sentry_scope_add_breadcrumb ENDP
sentry_scope_attach_bytes PROC
    jmp QWORD PTR [slots + 1720]
sentry_scope_attach_bytes ENDP
sentry_scope_attach_bytes_n PROC
    jmp QWORD PTR [slots + 1728]
sentry_scope_attach_bytes_n ENDP
sentry_scope_attach_bytesw PROC
    jmp QWORD PTR [slots + 1736]
sentry_scope_attach_bytesw ENDP
sentry_scope_attach_bytesw_n PROC
    jmp QWORD PTR [slots + 1744]
sentry_scope_attach_bytesw_n ENDP
sentry_scope_attach_file PROC
    jmp QWORD PTR [slots + 1752]
sentry_scope_attach_file ENDP
sentry_scope_attach_file_n PROC
    jmp QWORD PTR [slots + 1760]
sentry_scope_attach_file_n ENDP
sentry_scope_attach_filew PROC
    jmp QWORD PTR [slots + 1768]
sentry_scope_attach_filew ENDP
sentry_scope_attach_filew_n PROC
    jmp QWORD PTR [slots + 1776]
sentry_scope_attach_filew_n ENDP
sentry_scope_set_context PROC
    jmp QWORD PTR [slots + 1784]
sentry_scope_set_context ENDP
sentry_scope_set_context_n PROC
    jmp QWORD PTR [slots + 1792]
sentry_scope_set_context_n ENDP
sentry_scope_set_extra PROC
    jmp QWORD PTR [slots + 1800]
sentry_scope_set_extra ENDP
sentry_scope_set_extra_n PROC
    jmp QWORD PTR [slots + 1808]
sentry_scope_set_extra_n ENDP
sentry_scope_set_fingerprint PROC
    jmp QWORD PTR [slots + 1816]
sentry_scope_set_fingerprint ENDP
sentry_scope_set_fingerprint_n PROC
    jmp QWORD PTR [slots + 1824]
sentry_scope_set_fingerprint_n ENDP
sentry_scope_set_fingerprints PROC
    jmp QWORD PTR [slots + 1832]
sentry_scope_set_fingerprints ENDP
sentry_scope_set_level PROC
    jmp QWORD PTR [slots + 1840]
sentry_scope_set_level ENDP
sentry_scope_set_tag PROC
    jmp QWORD PTR [slots + 1848]
sentry_scope_set_tag ENDP
sentry_scope_set_tag_n PROC
    jmp QWORD PTR [slots + 1856]
sentry_scope_set_tag_n ENDP
sentry_scope_set_user PROC
    jmp QWORD PTR [slots + 1864]
sentry_scope_set_user ENDP
sentry_scope_update_context PROC
    jmp QWORD PTR [slots + 1872]
sentry_scope_update_context ENDP
sentry_scope_update_context_n PROC
    jmp QWORD PTR [slots + 1880]
sentry_scope_update_context_n ENDP
sentry_sdk_name PROC
    jmp QWORD PTR [slots + 1888]
sentry_sdk_name ENDP
sentry_sdk_user_agent PROC
    jmp QWORD PTR [slots + 1896]
sentry_sdk_user_agent ENDP
sentry_sdk_version PROC
    jmp QWORD PTR [slots + 1904]
sentry_sdk_version ENDP
sentry_set_attribute PROC
    jmp QWORD PTR [slots + 1912]
sentry_set_attribute ENDP
sentry_set_attribute_n PROC
    jmp QWORD PTR [slots + 1920]
sentry_set_attribute_n ENDP
sentry_set_context PROC
    jmp QWORD PTR [slots + 1928]
sentry_set_context ENDP
sentry_set_context_n PROC
    jmp QWORD PTR [slots + 1936]
sentry_set_context_n ENDP
sentry_set_environment PROC
    jmp QWORD PTR [slots + 1944]
sentry_set_environment ENDP
sentry_set_environment_n PROC
    jmp QWORD PTR [slots + 1952]
sentry_set_environment_n ENDP
sentry_set_extra PROC
    jmp QWORD PTR [slots + 1960]
sentry_set_extra ENDP
sentry_set_extra_n PROC
    jmp QWORD PTR [slots + 1968]
sentry_set_extra_n ENDP
sentry_set_fingerprint PROC
    jmp QWORD PTR [slots + 1976]
sentry_set_fingerprint ENDP
sentry_set_fingerprint_n PROC
    jmp QWORD PTR [slots + 1984]
sentry_set_fingerprint_n ENDP
sentry_set_level PROC
    jmp QWORD PTR [slots + 1992]
sentry_set_level ENDP
sentry_set_release PROC
    jmp QWORD PTR [slots + 2000]
sentry_set_release ENDP
sentry_set_release_n PROC
    jmp QWORD PTR [slots + 2008]
sentry_set_release_n ENDP
sentry_set_span PROC
    jmp QWORD PTR [slots + 2016]
sentry_set_span ENDP
sentry_set_tag PROC
    jmp QWORD PTR [slots + 2024]
sentry_set_tag ENDP
sentry_set_tag_n PROC
    jmp QWORD PTR [slots + 2032]
sentry_set_tag_n ENDP
sentry_set_thread_stack_guarantee PROC
    jmp QWORD PTR [slots + 2040]
sentry_set_thread_stack_guarantee ENDP
sentry_set_trace PROC
    jmp QWORD PTR [slots + 2048]
sentry_set_trace ENDP
sentry_set_trace_n PROC
    jmp QWORD PTR [slots + 2056]
sentry_set_trace_n ENDP
sentry_set_transaction PROC
    jmp QWORD PTR [slots + 2064]
sentry_set_transaction ENDP
sentry_set_transaction_n PROC
    jmp QWORD PTR [slots + 2072]
sentry_set_transaction_n ENDP
sentry_set_transaction_object PROC
    jmp QWORD PTR [slots + 2080]
sentry_set_transaction_object ENDP
sentry_set_user PROC
    jmp QWORD PTR [slots + 2088]
sentry_set_user ENDP
sentry_shutdown PROC
    jmp QWORD PTR [slots + 2096]
sentry_shutdown ENDP
sentry_span_finish PROC
    jmp QWORD PTR [slots + 2104]
sentry_span_finish ENDP
sentry_span_finish_ts PROC
    jmp QWORD PTR [slots + 2112]
sentry_span_finish_ts ENDP
sentry_span_iter_headers PROC
    jmp QWORD PTR [slots + 2120]
sentry_span_iter_headers ENDP
sentry_span_remove_data PROC
    jmp QWORD PTR [slots + 2128]
sentry_span_remove_data ENDP
sentry_span_remove_data_n PROC
    jmp QWORD PTR [slots + 2136]
sentry_span_remove_data_n ENDP
sentry_span_remove_tag PROC
    jmp QWORD PTR [slots + 2144]
sentry_span_remove_tag ENDP
sentry_span_remove_tag_n PROC
    jmp QWORD PTR [slots + 2152]
sentry_span_remove_tag_n ENDP
sentry_span_set_data PROC
    jmp QWORD PTR [slots + 2160]
sentry_span_set_data ENDP
sentry_span_set_data_n PROC
    jmp QWORD PTR [slots + 2168]
sentry_span_set_data_n ENDP
sentry_span_set_status PROC
    jmp QWORD PTR [slots + 2176]
sentry_span_set_status ENDP
sentry_span_set_tag PROC
    jmp QWORD PTR [slots + 2184]
sentry_span_set_tag ENDP
sentry_span_set_tag_n PROC
    jmp QWORD PTR [slots + 2192]
sentry_span_set_tag_n ENDP
sentry_span_start_child PROC
    jmp QWORD PTR [slots + 2200]
sentry_span_start_child ENDP
sentry_span_start_child_n PROC
    jmp QWORD PTR [slots + 2208]
sentry_span_start_child_n ENDP
sentry_span_start_child_ts PROC
    jmp QWORD PTR [slots + 2216]
sentry_span_start_child_ts ENDP
sentry_span_start_child_ts_n PROC
    jmp QWORD PTR [slots + 2224]
sentry_span_start_child_ts_n ENDP
sentry_start_session PROC
    jmp QWORD PTR [slots + 2232]
sentry_start_session ENDP
sentry_transaction_context_get_name PROC
    jmp QWORD PTR [slots + 2240]
sentry_transaction_context_get_name ENDP
sentry_transaction_context_get_operation PROC
    jmp QWORD PTR [slots + 2248]
sentry_transaction_context_get_operation ENDP
sentry_transaction_context_new PROC
    jmp QWORD PTR [slots + 2256]
sentry_transaction_context_new ENDP
sentry_transaction_context_new_n PROC
    jmp QWORD PTR [slots + 2264]
sentry_transaction_context_new_n ENDP
sentry_transaction_context_remove_sampled PROC
    jmp QWORD PTR [slots + 2272]
sentry_transaction_context_remove_sampled ENDP
sentry_transaction_context_set_name PROC
    jmp QWORD PTR [slots + 2280]
sentry_transaction_context_set_name ENDP
sentry_transaction_context_set_name_n PROC
    jmp QWORD PTR [slots + 2288]
sentry_transaction_context_set_name_n ENDP
sentry_transaction_context_set_operation PROC
    jmp QWORD PTR [slots + 2296]
sentry_transaction_context_set_operation ENDP
sentry_transaction_context_set_operation_n PROC
    jmp QWORD PTR [slots + 2304]
sentry_transaction_context_set_operation_n ENDP
sentry_transaction_context_set_sampled PROC
    jmp QWORD PTR [slots + 2312]
sentry_transaction_context_set_sampled ENDP
sentry_transaction_context_update_from_header PROC
    jmp QWORD PTR [slots + 2320]
sentry_transaction_context_update_from_header ENDP
sentry_transaction_context_update_from_header_n PROC
    jmp QWORD PTR [slots + 2328]
sentry_transaction_context_update_from_header_n ENDP
sentry_transaction_finish PROC
    jmp QWORD PTR [slots + 2336]
sentry_transaction_finish ENDP
sentry_transaction_finish_ts PROC
    jmp QWORD PTR [slots + 2344]
sentry_transaction_finish_ts ENDP
sentry_transaction_iter_headers PROC
    jmp QWORD PTR [slots + 2352]
sentry_transaction_iter_headers ENDP
sentry_transaction_remove_data PROC
    jmp QWORD PTR [slots + 2360]
sentry_transaction_remove_data ENDP
sentry_transaction_remove_data_n PROC
    jmp QWORD PTR [slots + 2368]
sentry_transaction_remove_data_n ENDP
sentry_transaction_remove_tag PROC
    jmp QWORD PTR [slots + 2376]
sentry_transaction_remove_tag ENDP
sentry_transaction_remove_tag_n PROC
    jmp QWORD PTR [slots + 2384]
sentry_transaction_remove_tag_n ENDP
sentry_transaction_set_data PROC
    jmp QWORD PTR [slots + 2392]
sentry_transaction_set_data ENDP
sentry_transaction_set_data_n PROC
    jmp QWORD PTR [slots + 2400]
sentry_transaction_set_data_n ENDP
sentry_transaction_set_name PROC
    jmp QWORD PTR [slots + 2408]
sentry_transaction_set_name ENDP
sentry_transaction_set_name_n PROC
    jmp QWORD PTR [slots + 2416]
sentry_transaction_set_name_n ENDP
sentry_transaction_set_status PROC
    jmp QWORD PTR [slots + 2424]
sentry_transaction_set_status ENDP
sentry_transaction_set_tag PROC
    jmp QWORD PTR [slots + 2432]
sentry_transaction_set_tag ENDP
sentry_transaction_set_tag_n PROC
    jmp QWORD PTR [slots + 2440]
sentry_transaction_set_tag_n ENDP
sentry_transaction_start PROC
    jmp QWORD PTR [slots + 2448]
sentry_transaction_start ENDP
sentry_transaction_start_child PROC
    jmp QWORD PTR [slots + 2456]
sentry_transaction_start_child ENDP
sentry_transaction_start_child_n PROC
    jmp QWORD PTR [slots + 2464]
sentry_transaction_start_child_n ENDP
sentry_transaction_start_child_ts PROC
    jmp QWORD PTR [slots + 2472]
sentry_transaction_start_child_ts ENDP
sentry_transaction_start_child_ts_n PROC
    jmp QWORD PTR [slots + 2480]
sentry_transaction_start_child_ts_n ENDP
sentry_transaction_start_ts PROC
    jmp QWORD PTR [slots + 2488]
sentry_transaction_start_ts ENDP
sentry_transport_free PROC
    jmp QWORD PTR [slots + 2496]
sentry_transport_free ENDP
sentry_transport_new PROC
    jmp QWORD PTR [slots + 2504]
sentry_transport_new ENDP
sentry_transport_retry PROC
    jmp QWORD PTR [slots + 2512]
sentry_transport_retry ENDP
sentry_transport_set_flush_func PROC
    jmp QWORD PTR [slots + 2520]
sentry_transport_set_flush_func ENDP
sentry_transport_set_free_func PROC
    jmp QWORD PTR [slots + 2528]
sentry_transport_set_free_func ENDP
sentry_transport_set_shutdown_func PROC
    jmp QWORD PTR [slots + 2536]
sentry_transport_set_shutdown_func ENDP
sentry_transport_set_startup_func PROC
    jmp QWORD PTR [slots + 2544]
sentry_transport_set_startup_func ENDP
sentry_transport_set_state PROC
    jmp QWORD PTR [slots + 2552]
sentry_transport_set_state ENDP
sentry_unwind_stack PROC
    jmp QWORD PTR [slots + 2560]
sentry_unwind_stack ENDP
sentry_unwind_stack_from_ucontext PROC
    jmp QWORD PTR [slots + 2568]
sentry_unwind_stack_from_ucontext ENDP
sentry_update_context PROC
    jmp QWORD PTR [slots + 2576]
sentry_update_context ENDP
sentry_update_context_n PROC
    jmp QWORD PTR [slots + 2584]
sentry_update_context_n ENDP
sentry_user_consent_get PROC
    jmp QWORD PTR [slots + 2592]
sentry_user_consent_get ENDP
sentry_user_consent_give PROC
    jmp QWORD PTR [slots + 2600]
sentry_user_consent_give ENDP
sentry_user_consent_is_required PROC
    jmp QWORD PTR [slots + 2608]
sentry_user_consent_is_required ENDP
sentry_user_consent_reset PROC
    jmp QWORD PTR [slots + 2616]
sentry_user_consent_reset ENDP
sentry_user_consent_revoke PROC
    jmp QWORD PTR [slots + 2624]
sentry_user_consent_revoke ENDP
sentry_uuid_as_bytes PROC
    jmp QWORD PTR [slots + 2632]
sentry_uuid_as_bytes ENDP
sentry_uuid_as_string PROC
    jmp QWORD PTR [slots + 2640]
sentry_uuid_as_string ENDP
sentry_uuid_from_bytes PROC
    jmp QWORD PTR [slots + 2648]
sentry_uuid_from_bytes ENDP
sentry_uuid_from_string PROC
    jmp QWORD PTR [slots + 2656]
sentry_uuid_from_string ENDP
sentry_uuid_from_string_n PROC
    jmp QWORD PTR [slots + 2664]
sentry_uuid_from_string_n ENDP
sentry_uuid_is_nil PROC
    jmp QWORD PTR [slots + 2672]
sentry_uuid_is_nil ENDP
sentry_uuid_new_v4 PROC
    jmp QWORD PTR [slots + 2680]
sentry_uuid_new_v4 ENDP
sentry_uuid_nil PROC
    jmp QWORD PTR [slots + 2688]
sentry_uuid_nil ENDP
sentry_value_append PROC
    jmp QWORD PTR [slots + 2696]
sentry_value_append ENDP
sentry_value_as_double PROC
    jmp QWORD PTR [slots + 2704]
sentry_value_as_double ENDP
sentry_value_as_int32 PROC
    jmp QWORD PTR [slots + 2712]
sentry_value_as_int32 ENDP
sentry_value_as_int64 PROC
    jmp QWORD PTR [slots + 2720]
sentry_value_as_int64 ENDP
sentry_value_as_string PROC
    jmp QWORD PTR [slots + 2728]
sentry_value_as_string ENDP
sentry_value_as_uint64 PROC
    jmp QWORD PTR [slots + 2736]
sentry_value_as_uint64 ENDP
sentry_value_decref PROC
    jmp QWORD PTR [slots + 2744]
sentry_value_decref ENDP
sentry_value_freeze PROC
    jmp QWORD PTR [slots + 2752]
sentry_value_freeze ENDP
sentry_value_get_by_index PROC
    jmp QWORD PTR [slots + 2760]
sentry_value_get_by_index ENDP
sentry_value_get_by_index_owned PROC
    jmp QWORD PTR [slots + 2768]
sentry_value_get_by_index_owned ENDP
sentry_value_get_by_key PROC
    jmp QWORD PTR [slots + 2776]
sentry_value_get_by_key ENDP
sentry_value_get_by_key_n PROC
    jmp QWORD PTR [slots + 2784]
sentry_value_get_by_key_n ENDP
sentry_value_get_by_key_owned PROC
    jmp QWORD PTR [slots + 2792]
sentry_value_get_by_key_owned ENDP
sentry_value_get_by_key_owned_n PROC
    jmp QWORD PTR [slots + 2800]
sentry_value_get_by_key_owned_n ENDP
sentry_value_get_length PROC
    jmp QWORD PTR [slots + 2808]
sentry_value_get_length ENDP
sentry_value_get_type PROC
    jmp QWORD PTR [slots + 2816]
sentry_value_get_type ENDP
sentry_value_incref PROC
    jmp QWORD PTR [slots + 2824]
sentry_value_incref ENDP
sentry_value_is_frozen PROC
    jmp QWORD PTR [slots + 2832]
sentry_value_is_frozen ENDP
sentry_value_is_null PROC
    jmp QWORD PTR [slots + 2840]
sentry_value_is_null ENDP
sentry_value_is_true PROC
    jmp QWORD PTR [slots + 2848]
sentry_value_is_true ENDP
sentry_value_new_attribute PROC
    jmp QWORD PTR [slots + 2856]
sentry_value_new_attribute ENDP
sentry_value_new_attribute_n PROC
    jmp QWORD PTR [slots + 2864]
sentry_value_new_attribute_n ENDP
sentry_value_new_bool PROC
    jmp QWORD PTR [slots + 2872]
sentry_value_new_bool ENDP
sentry_value_new_breadcrumb PROC
    jmp QWORD PTR [slots + 2880]
sentry_value_new_breadcrumb ENDP
sentry_value_new_breadcrumb_n PROC
    jmp QWORD PTR [slots + 2888]
sentry_value_new_breadcrumb_n ENDP
sentry_value_new_double PROC
    jmp QWORD PTR [slots + 2896]
sentry_value_new_double ENDP
sentry_value_new_event PROC
    jmp QWORD PTR [slots + 2904]
sentry_value_new_event ENDP
sentry_value_new_exception PROC
    jmp QWORD PTR [slots + 2912]
sentry_value_new_exception ENDP
sentry_value_new_exception_n PROC
    jmp QWORD PTR [slots + 2920]
sentry_value_new_exception_n ENDP
sentry_value_new_feedback PROC
    jmp QWORD PTR [slots + 2928]
sentry_value_new_feedback ENDP
sentry_value_new_feedback_n PROC
    jmp QWORD PTR [slots + 2936]
sentry_value_new_feedback_n ENDP
sentry_value_new_int32 PROC
    jmp QWORD PTR [slots + 2944]
sentry_value_new_int32 ENDP
sentry_value_new_int64 PROC
    jmp QWORD PTR [slots + 2952]
sentry_value_new_int64 ENDP
sentry_value_new_list PROC
    jmp QWORD PTR [slots + 2960]
sentry_value_new_list ENDP
sentry_value_new_message_event PROC
    jmp QWORD PTR [slots + 2968]
sentry_value_new_message_event ENDP
sentry_value_new_message_event_n PROC
    jmp QWORD PTR [slots + 2976]
sentry_value_new_message_event_n ENDP
sentry_value_new_null PROC
    jmp QWORD PTR [slots + 2984]
sentry_value_new_null ENDP
sentry_value_new_object PROC
    jmp QWORD PTR [slots + 2992]
sentry_value_new_object ENDP
sentry_value_new_stacktrace PROC
    jmp QWORD PTR [slots + 3000]
sentry_value_new_stacktrace ENDP
sentry_value_new_string PROC
    jmp QWORD PTR [slots + 3008]
sentry_value_new_string ENDP
sentry_value_new_string_n PROC
    jmp QWORD PTR [slots + 3016]
sentry_value_new_string_n ENDP
sentry_value_new_thread PROC
    jmp QWORD PTR [slots + 3024]
sentry_value_new_thread ENDP
sentry_value_new_thread_n PROC
    jmp QWORD PTR [slots + 3032]
sentry_value_new_thread_n ENDP
sentry_value_new_uint64 PROC
    jmp QWORD PTR [slots + 3040]
sentry_value_new_uint64 ENDP
sentry_value_new_user PROC
    jmp QWORD PTR [slots + 3048]
sentry_value_new_user ENDP
sentry_value_new_user_feedback PROC
    jmp QWORD PTR [slots + 3056]
sentry_value_new_user_feedback ENDP
sentry_value_new_user_feedback_n PROC
    jmp QWORD PTR [slots + 3064]
sentry_value_new_user_feedback_n ENDP
sentry_value_new_user_n PROC
    jmp QWORD PTR [slots + 3072]
sentry_value_new_user_n ENDP
sentry_value_refcount PROC
    jmp QWORD PTR [slots + 3080]
sentry_value_refcount ENDP
sentry_value_remove_by_index PROC
    jmp QWORD PTR [slots + 3088]
sentry_value_remove_by_index ENDP
sentry_value_remove_by_key PROC
    jmp QWORD PTR [slots + 3096]
sentry_value_remove_by_key ENDP
sentry_value_remove_by_key_n PROC
    jmp QWORD PTR [slots + 3104]
sentry_value_remove_by_key_n ENDP
sentry_value_set_by_index PROC
    jmp QWORD PTR [slots + 3112]
sentry_value_set_by_index ENDP
sentry_value_set_by_key PROC
    jmp QWORD PTR [slots + 3120]
sentry_value_set_by_key ENDP
sentry_value_set_by_key_n PROC
    jmp QWORD PTR [slots + 3128]
sentry_value_set_by_key_n ENDP
sentry_value_set_stacktrace PROC
    jmp QWORD PTR [slots + 3136]
sentry_value_set_stacktrace ENDP
sentry_value_to_json PROC
    jmp QWORD PTR [slots + 3144]
sentry_value_to_json ENDP
sentry_value_to_msgpack PROC
    jmp QWORD PTR [slots + 3152]
sentry_value_to_msgpack ENDP
END
