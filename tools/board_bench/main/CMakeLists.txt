# Embeds every upstream basic catalog example and generates the table that
# lists them (examples_table.cpp, in the build directory).
set(examples_dir "${CMAKE_CURRENT_LIST_DIR}/../../../third_party/a2ui/catalogs/basic/v1/examples")
file(GLOB example_files "${examples_dir}/*.json")
list(SORT example_files)
if(NOT example_files)
  message(FATAL_ERROR "No examples in ${examples_dir}: run git submodule update --init third_party/a2ui")
endif()
set(table "${CMAKE_CURRENT_BINARY_DIR}/examples_table.cpp")
set(decls "")
set(rows "")
foreach(f ${example_files})
  get_filename_component(file_name "${f}" NAME)
  get_filename_component(stem "${f}" NAME_WE)
  string(MAKE_C_IDENTIFIER "${file_name}" sym)
  string(APPEND decls "extern const char ${sym}[] asm(\"_binary_${sym}_start\");\n")
  string(APPEND rows "    {\"${stem}\", ${sym}},\n")
endforeach()
file(WRITE "${table}.tmp" "#include \"examples.h\"\n${decls}const Example kExamples[] = {\n${rows}};\nconst size_t kExampleCount = sizeof(kExamples) / sizeof(kExamples[0]);\n")
file(COPY_FILE "${table}.tmp" "${table}" ONLY_IF_DIFFERENT)

# One panel driver behind panel.h: the CrowPanel's, or the headless one.
# The requirements are listed for both: ESP-IDF resolves them before Kconfig
# values exist, and they are all ESP-IDF's own components. The EK79007 driver
# is fetched only for the CrowPanel (idf_component.yml).
if(CONFIG_BENCH_DISPLAY_CROWPANEL_P4)
  set(panel_srcs "panel_crowpanel_p4.c")
else()
  set(panel_srcs "panel_headless.c")
endif()

idf_component_register(SRCS "main.cpp" ${panel_srcs} "${table}"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES a2ui_core a2ui_lvgl esp_timer mbedtls esp_lcd esp_driver_ledc esp_hw_support
                       EMBED_TXTFILES ${example_files})
