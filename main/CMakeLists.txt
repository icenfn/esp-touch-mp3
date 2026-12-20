idf_component_register(
    SRCS "main.cpp" "core.cpp" "storage.cpp" "board.cpp" "audio.cpp" "ime.cpp" "ui.cpp"
         "font_noto_sc_14.c" "font_noto_sc_16.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash json esp_timer esp_driver_i2c fatfs bsp_extra bootloader_support
             waveshare__esp32_s3_touch_amoled_2_06
             espressif__esp_audio_codec)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
