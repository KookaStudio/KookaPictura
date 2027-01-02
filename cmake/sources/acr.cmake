# acr sources for pictura_shell.
# Included from the root CMakeLists.txt; keep paths explicit (no globbing).
list(APPEND PICTURA_SHELL_SOURCES
    crates/pictura-app/cpp/acr/acr_basic_panel.cpp
    crates/pictura-app/cpp/acr/acr_calibration_panel.cpp
    crates/pictura-app/cpp/acr/acr_controls.cpp
    crates/pictura-app/cpp/acr/acr_controls.h
    crates/pictura-app/cpp/acr/acr_detail_panel.cpp
    crates/pictura-app/cpp/acr/acr_effects_panel.cpp
    crates/pictura-app/cpp/acr/acr_histogram.cpp
    crates/pictura-app/cpp/acr/acr_histogram.h
    crates/pictura-app/cpp/acr/acr_hsl_panel.cpp
    crates/pictura-app/cpp/acr/acr_lens_panel.cpp
    crates/pictura-app/cpp/acr/acr_library_panels.cpp
    crates/pictura-app/cpp/acr/acr_library_panels.h
    crates/pictura-app/cpp/acr/acr_panels.h
    crates/pictura-app/cpp/acr/acr_viewport.cpp
    crates/pictura-app/cpp/acr/acr_viewport.h
    crates/pictura-app/cpp/acr/acr_preview_tools.cpp
    crates/pictura-app/cpp/pictura_raw_dialog_tools.cpp
    crates/pictura-app/cpp/acr/acr_preview_pane.cpp
    crates/pictura-app/cpp/acr/acr_preview_pane.h
    crates/pictura-app/cpp/acr/acr_settings.cpp
    crates/pictura-app/cpp/acr/acr_settings.h
    crates/pictura-app/cpp/acr/acr_split_toning_panel.cpp
    crates/pictura-app/cpp/acr/acr_tone_curve_panel.cpp
    crates/pictura-app/cpp/acr/acr_transform_panel.cpp
    crates/pictura-app/cpp/acr/acr_tool.h
    crates/pictura-app/cpp/acr/acr_toolbar.cpp
    crates/pictura-app/cpp/acr/acr_tool_options.cpp
    crates/pictura-app/cpp/acr/acr_tool_options.h
    crates/pictura-app/cpp/acr/acr_tool_state.cpp
    crates/pictura-app/cpp/acr/acr_tool_state.h
    crates/pictura-app/cpp/acr/acr_toolbar.h
)
