idf_component_register(SRCS "main.c" PRIV_REQUIRES esp_app_format esp_eth esp_event esp_netif gadgetpush)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ${TEST_KIND})
