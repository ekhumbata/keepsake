idf_component_register(
    SRCS "voice_memo_service.cpp"
    INCLUDE_DIRS "include"
    REQUIRES gemini_service net_jobs net_jobs_service playback_service recording_service
             storage_service system_sound_service task_config voice_notes
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
