idf_component_register(
    SRCS "text_reader_service.cpp"
    INCLUDE_DIRS "include"
    REQUIRES cover_image library storage_service
    PRIV_REQUIRES big_stack epub_engine
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
