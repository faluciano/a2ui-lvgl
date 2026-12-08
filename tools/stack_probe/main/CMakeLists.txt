# The coffee order card is the example's copy of the upstream sample; the
# stress messages come from ../gen_stress.py. Each is embedded as a
# NUL-terminated text blob (_binary_<name>_json_start).
# -DPROBE_STRESS_DIR=<dir> embeds another pair of stress files, for example
# ones generated with a deeper call_depth.
if(NOT DEFINED PROBE_STRESS_DIR)
  set(PROBE_STRESS_DIR "${CMAKE_CURRENT_LIST_DIR}")
endif()
idf_component_register(SRCS "main.cpp"
                       PRIV_REQUIRES a2ui_core a2ui_lvgl esp_timer
                       EMBED_TXTFILES "../../../examples/basic_surface/main/coffee_order.json"
                                      "${PROBE_STRESS_DIR}/stress25.json" "${PROBE_STRESS_DIR}/stress50.json")
