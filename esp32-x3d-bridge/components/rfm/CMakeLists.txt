set(SOURCES
  rfm.c
)
idf_component_register(
  SRCS ${SOURCES}
  INCLUDE_DIRS "."
  REQUIRES
    sx1231
    esp_driver_gpio
    esp_driver_spi
  )
