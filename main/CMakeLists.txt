# Edit following two lines to set component requirements (see docs)
set(COMPONENT_REQUIRES)
set(COMPONENT_PRIV_REQUIRES )

set(COMPONENT_SRCS "filter.c" "wifi_nvs.c" "Para_PA.c" "max30102_api.c" "algorithm.c")
set(COMPONENT_ADD_INCLUDEDIRS "")

register_component()