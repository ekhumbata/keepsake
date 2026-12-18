# Portable voice-note logic (#207): file names, lengths, labels, what a note's transcript area says.
idf_component_register(
    SRCS "voice_notes.cpp"
    INCLUDE_DIRS "include"
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
