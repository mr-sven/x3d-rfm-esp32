set(SOURCES
  sx1231.c
)
idf_component_register(
  SRCS ${SOURCES}
  INCLUDE_DIRS "."
  REQUIRES
    esp_driver_spi
    esp_timer
  )
