set(SOURCES
  mqtt.c
)
idf_component_register(
  SRCS ${SOURCES}
  INCLUDE_DIRS "."
  REQUIRES
    sx1231
    mqtt
    esp_driver_gpio
    esp_driver_spi
  )
