# Runs heavy work (image decoding) on a worker with a big stack, for callers whose own task
# stacks are small (#203).
idf_component_register(
    SRCS "big_stack.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES freertos task_config
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
