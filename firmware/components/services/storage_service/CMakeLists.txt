idf_component_register(
    SRCS
        "storage_service.cpp"
        "usb_storage_backend.cpp"
    INCLUDE_DIRS "include"
    REQUIRES board power_service sd_card fatfs task_config esp_timer
             esp_driver_sdmmc sdmmc espressif__esp_tinyusb
    PRIV_REQUIRES usb  # esp_private/usb_phy.h: give the PHY back to USB-Serial-JTAG (#181)
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
