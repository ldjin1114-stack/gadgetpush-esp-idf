idf_component_register(SRCS "gadgetpush.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES app_update esp_app_format esp_http_client esp_https_ota esp_netif esp_partition
                                     esp_timer esp_wifi mbedtls)
