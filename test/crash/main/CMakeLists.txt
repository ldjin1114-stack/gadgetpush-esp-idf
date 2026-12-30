idf_component_register(SRCS "main.cpp" PRIV_REQUIRES spi_flash)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=return-type -Wno-return-type)
