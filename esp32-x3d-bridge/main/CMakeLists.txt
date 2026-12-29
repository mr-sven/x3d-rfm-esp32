set(SOURCES
  main.c
  config.c
  x3d_handler.c
  mqtt_tools.c
)
idf_component_register(
  SRCS ${SOURCES}
  INCLUDE_DIRS "../../x3d-lib-2/src" "include"
  REQUIRES
    rfm
    wifi
    mqtt-ext
    esp_timer
    spiffs
    nvs_flash
)
