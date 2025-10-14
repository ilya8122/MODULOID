set(srcs "main.c")

idf_component_register(SRCS "${srcs}" "w25q128.c" "ws2812b.c" "my_mqtt_client.c" "mods.c"
                    INCLUDE_DIRS "." REQUIRES bt nvs_flash driver mqtt esp_netif)
target_compile_options(${COMPONENT_LIB} PRIVATE "-DICACHE_FLASH_ATTR=")