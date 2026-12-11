# The panel drivers are tools/board_bench's (one file behind panel.h each):
# the CrowPanel Advanced 7" or a headless RAM display for any board.
set(bench_dir "${CMAKE_CURRENT_LIST_DIR}/../../../tools/board_bench/main")
if(CONFIG_BENCH_DISPLAY_CROWPANEL_P4)
  set(panel_srcs "${bench_dir}/panel_crowpanel_p4.c")
else()
  set(panel_srcs "${bench_dir}/panel_headless.c")
endif()

idf_component_register(SRCS "main.cpp" "demo_player.cpp" ${panel_srcs}
                       INCLUDE_DIRS "." "${bench_dir}"
                       PRIV_REQUIRES a2ui_core a2ui_lvgl esp_timer mbedtls esp_lcd esp_driver_ledc esp_hw_support
                       EMBED_TXTFILES "media_demo.json")
