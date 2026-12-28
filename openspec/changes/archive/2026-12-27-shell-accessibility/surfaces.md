# Shell surface inventory for #507

This source inventory is a review checklist. It covers C++ class declarations
and dialog call sites outside tests under `crates/pictura-app/cpp`. A declaration
does not establish keyboard coverage. Platform dialogs use the desktop bridge.
The shared show handler supplements built-in Qt semantics on all pages,
including dialogs and panels created after startup. Names prefer existing
labels and tooltips. Object and class words are fallback labels and may need
translation. Check custom child actions and tab order with Orca.

## Review exceptions

Direct custom widgets declaring a pointer handler without their own key
handler are listed below. Some have equivalent spin boxes, command shortcuts
or parent routing. Verify these interactions separately before claiming
complete keyboard access. A base identity means the widget inherits its Qt
class name, so show-time naming depends on labels or an explicit name.

AcrSlider, CurvePlot.

AcrSlider and CurvePlot have editable numeric equivalents. Verify window
movement, docking and resizing using arrows, Return and Space. Wayland
compositors can prevent direct movement of top-level windows. Check the
desktop window manager's keyboard move command there.
Use Tab and Shift+Tab with keyboard navigation enabled. Check focus across
native item views and delegates, flyouts and docked and floating panels.
Test Up and Down to cycle through the hue band and its four handles,
Left and Right to adjust the selection, Shift for upper range limits and
Space or Ctrl+Space to apply foreground or background swatches. Inspect
each light variant at 100% and 200% for internal legibility, especially
nested paths, translucent strokes and cutouts. Repeat on X11 and Wayland.

## Tool IDs (73)

Toolbox group buttons use the active translated tool label. Flyouts expose
QActions. Check disabled tools in the relevant document modes too.

Move, Marquee, EllipticalMarquee, Lasso, PolygonalLasso, MagneticLasso, MagicWand, QuickSelection, Crop, PerspectiveCrop, Slice, SliceSelect, Eyedropper, ColorSampler, Ruler, Note, Count, SpotHealingBrush, HealingBrush, Patch, ContentAwareMove, RedEye, Brush, Pencil, ColorReplacement, MixerBrush, CloneStamp, PatternStamp, HistoryBrush, ArtHistoryBrush, Eraser, BackgroundEraser, MagicEraser, Gradient, PaintBucket, Blur, Sharpen, Smudge, Dodge, Burn, Sponge, Pen, FreeformPen, AddAnchorPoint, DeleteAnchorPoint, ConvertPoint, HorizontalType, VerticalType, HorizontalTypeMask, VerticalTypeMask, PathSelection, DirectSelection, Rectangle, RoundedRectangle, Ellipse, Polygon, Line, CustomShape, ObjectRotate, ObjectRoll, ObjectPan, ObjectSlide, ObjectScale, CameraRotate, CameraRoll, CameraPan, CameraWalk, CameraZoom, Hand, RotateView, Zoom, SingleRowMarquee, SingleColumnMarquee.

## Panels (42)

- AcrBasicPanel (`acr/acr_panels.h`)
- AcrCalibrationPanel (`acr/acr_panels.h`)
- AcrDetailPanel (`acr/acr_panels.h`)
- AcrEffectsPanel (`acr/acr_panels.h`)
- AcrHslPanel (`acr/acr_panels.h`)
- AcrLensPanel (`acr/acr_panels.h`)
- AcrPanel (`acr/acr_controls.h`)
- AcrPresetsPanel (`acr/acr_library_panels.h`)
- AcrSnapshotsPanel (`acr/acr_library_panels.h`)
- AcrSplitToningPanel (`acr/acr_panels.h`)
- AcrToneCurvePanel (`acr/acr_panels.h`)
- AcrTransformPanel (`acr/acr_panels.h`)
- ActionsPanel (`panels/actions_panel.h`)
- AdjustmentsPanel (`panels/adjustments_panel.h`)
- BrushPanel (`panels/brush_panel.h`)
- ChannelsPanel (`panels/channels_panel.h`)
- CharacterPanel (`panels/character_panel.h`)
- CharacterStylesPanel (`panels/character_styles_panel.h`)
- CloneSourcePanel (`panels/clone_source_panel.h`)
- ColorPanel (`panels/color_panel.h`)
- DebugToolsetPanel (`debug_toolset_panel.h`)
- FilesPanel (`panels/files_panel.h`)
- GlyphsPanel (`panels/glyphs_panel.h`)
- HistogramPanel (`panels/histogram_panel.h`)
- HistoryPanel (`panels/history_panel.h`)
- InfoPanel (`panels/info_panel.h`)
- LayerCompsPanel (`panels/layer_comps_panel.h`)
- LayersPanel (`panels/layers_panel.h`)
- LensAutoPanel (`lens_correction_panels.h`)
- LensCustomPanel (`lens_correction_panels.h`)
- MeasurementLogPanel (`panels/measurement_log_panel.h`)
- NavigatorPanel (`panels/navigator_panel.h`)
- NotesPanel (`panels/notes_panel.h`)
- ParagraphPanel (`panels/paragraph_panel.h`)
- ParagraphStylesPanel (`panels/paragraph_styles_panel.h`)
- PathsPanel (`panels/paths_panel.h`)
- PlaceholderPanel (`panels/placeholder_panel.h`)
- PropertiesPanel (`panels/properties_panel.h`)
- ShapePickerPanel (`options_bar_shape_picker.cpp`)
- StylesPanel (`panels/styles_panel.h`)
- SwatchesPanel (`panels/swatches_panel.h`)
- ToolPresetsPanel (`panels/tool_presets_panel.h`)

## Dialog subclasses (136)

- AboutPluginDialog (`about_plugin_dialog.h`)
- ActionOptionsDialog (`panels/actions_dialogs.h`)
- AdaptiveWideAngleDialog (`awa_dialog.h`)
- AdjustmentDialog (`adjustment_dialog.h`)
- ApplyImageDialog (`apply_image_dialog.h`)
- AutoAlignDialog (`auto_align_dialog.h`)
- AutoBlendDialog (`auto_blend_dialog.h`)
- AutoCorrectionOptionsDialog (`auto_correction_options.h`)
- AvifOptionsDialog (`avif_options_dialog.h`)
- BatchDialog (`batch_dialog.h`)
- BitmapModeDialog (`bitmap_mode_dialog.h`)
- BlackWhiteDialog (`black_white_dialog.h`)
- BlurGalleryDialog (`blur_gallery_dialog.h`)
- BmpAdvancedModesDialog (`bmp_advanced_modes_dialog.h`)
- BmpOptionsDialog (`bmp_options_dialog.h`)
- CalculationsDialog (`calculations_dialog.h`)
- CanvasSizeDialog (`canvas_size_dialog.h`)
- ChannelMixerDialog (`channel_mixer_dialog.h`)
- CineonOptionsDialog (`cineon_options_dialog.h`)
- ColorBalanceDialog (`color_balance_dialog.h`)
- ColorLibraryDialog (`color_library_dialog.h`)
- ColorPickerDialog (`color_picker_dialog.h`)
- ColorRangeDialog (`color_range_dialog.h`)
- ColorSettingsDialog (`color_settings_dialog.h`)
- ColorTableDialog (`color_table_dialog.h`)
- CompsDialog (`layer_comps_export.cpp`)
- ContactSheetDialog (`automate_generators_dialog.h`)
- ContourEditorDialog (`layer_style_contour.h`)
- CurvesDialog (`curves_dialog.h`)
- DcsOptionsDialog (`dcs_options_dialog.h`)
- DefringeDialog (`defringe_dialog.h`)
- DesignSystemDialog (`design_system_dialog.h`)
- DigimarcReadDialog (`digimarc_read_dialog.h`)
- DuotoneOptionsDialog (`duotone_options_dialog.h`)
- DuplicateChannelDialog (`duplicate_channel_dialog.h`)
- DuplicateImageDialog (`duplicate_image_dialog.h`)
- Editor (`variables_dialog.cpp`)
- EpsOptionsDialog (`eps_options_dialog.h`)
- ExportAsDialog (`export_as_dialog.h`)
- ExportLayersDialog (`export_layers_dialog.h`)
- ExportPathsDialog (`export_paths_dialog.h`)
- ExposureDialog (`exposure_dialog.h`)
- FadeDialog (`fade_dialog.h`)
- FileInfoDialog (`file_info_dialog.h`)
- FillDialog (`fill_dialog.h`)
- FilterGalleryDialog (`filter_gallery_dialog.h`)
- FilterPreviewDialog (`filter_preview_dialog.h`)
- FindReplaceDialog (`find_replace_dialog.h`)
- GalleryDialog (`web_photo_gallery.cpp`)
- GifOptionsDialog (`gif_options_dialog.h`)
- GlobalLightDialog (`global_light_dialog.h`)
- GoogleFontsDialog (`google_fonts_dialog.h`)
- GradientEditorDialog (`gradient_editor_dialog.h`)
- GradientFillDialog (`gradient_fill_dialog.h`)
- GradientMapDialog (`gradient_map_dialog.h`)
- HdrConversionDialog (`hdr_conversion_dialog.h`)
- HdrPicker (`hdr_color_picker.cpp`)
- HdrToningDialog (`hdr_toning_dialog.h`)
- HueSaturationDialog (`hue_saturation_dialog.h`)
- ImageProcessorDialog (`image_processor_dialog.h`)
- ImageProcessorProfileDialog (`image_processor_profile_dialog.h`)
- ImageSizeDialog (`image_size_dialog.h`)
- ImportPdfDialog (`import_pdf_dialog.h`)
- IndexedColorDialog (`indexed_color_dialog.h`)
- InsertConditionalDialog (`panels/actions_dialogs.h`)
- InsertMenuItemDialog (`panels/actions_dialogs.h`)
- InsertPathDialog (`panels/actions_dialogs.h`)
- InsertStopDialog (`panels/actions_dialogs.h`)
- Jpeg2000OptionsDialog (`jpeg2000_options_dialog.h`)
- JpegOptionsDialog (`jpeg_options_dialog.h`)
- JustificationDialog (`justification_dialog.h`)
- KeyboardShortcutsDialog (`keyboard_shortcuts_dialog.h`)
- LayerCompOptionsDialog (`layer_comp_options_dialog.h`)
- LayerNewDialog (`layer_new_dialog.h`)
- LayerStyleDialog (`layer_style_dialog.h`)
- LayoutEditor (`picture_package.cpp`)
- LensCorrectionDialog (`lens_correction_dialog.h`)
- LensFlareDialog (`lens_flare_dialog.h`)
- LevelsDialog (`levels_dialog.h`)
- LightingEffectsDialog (`lighting_effects_dialog.h`)
- LiquifyDialog (`liquify_dialog.h`)
- LoadLayersDialog (`load_layers_dialog.h`)
- MaskDisplayOptionsDialog (`mask_display_options_dialog.h`)
- MatchColorDialog (`match_color_dialog.h`)
- MergePreview (`merge_to_hdr_dialog.cpp`)
- NewActionDialog (`panels/actions_dialogs.h`)
- NewBrushDialog (`new_brush_dialog.h`)
- NewDocumentDialog (`new_document_dialog.h`)
- NewGuideDialog (`new_guide_dialog.h`)
- NewStyleDialog (`new_style_dialog.h`)
- NewWorkspaceDialog (`new_workspace_dialog.h`)
- OutputEditor (`web_output_settings.cpp`)
- PackageDialog (`picture_package.cpp`)
- ParagraphStyleDialog (`paragraph_style_dialog.h`)
- PatternFillDialog (`pattern_fill_dialog.h`)
- PdfPresentationDialog (`automate_generators_dialog.h`)
- PdfPresetsDialog (`pdf_presets_dialog.h`)
- PdfSaveDialog (`pdf_save_dialog.h`)
- PhotoFilterDialog (`photo_filter_dialog.h`)
- PhotomergeDialog (`photomerge_dialog.cpp`)
- PictOptionsDialog (`pict_options_dialog.h`)
- PicturaRawDialog (`pictura_raw_dialog.h`)
- PictureFrameDialog (`picture_frame_dialog.h`)
- PlaybackOptionsDialog (`panels/actions_dialogs.h`)
- PluginManagerDialog (`plugin_manager_dialog.h`)
- PngOptionsDialog (`png_options_dialog.h`)
- PreferencesDialog (`preferences_dialog.h`)
- PresetManager (`preset_manager.h`)
- PrintDialog (`print_dialog.h`)
- ProfileDialog (`profile_dialog.h`)
- ProfileWarningDialog (`profile_warning_dialog.h`)
- ProofSetupDialog (`proof_setup_dialog.h`)
- RasterizeEpsDialog (`rasterize_eps_dialog.h`)
- RawOptionsDialog (`raw_options_dialog.h`)
- RawSaveOptionsDialog (`raw_save_options_dialog.h`)
- ReduceNoiseDialog (`reduce_noise_dialog.h`)
- RefineEdgeDialog (`refine_edge_dialog.h`)
- ReplaceColorDialog (`replace_color_dialog.h`)
- SaveForWebDialog (`save_for_web_dialog.h`)
- SaveLoadSelectionDialog (`save_load_selection_dialog.h`)
- SaveOptimizedDialog (`save_optimized_dialog.h`)
- SaveOptionsDialog (`save_options_dialog.h`)
- SetNameDialog (`panels/actions_dialogs.h`)
- ShowExtrasDialog (`show_extras_dialog.h`)
- SliderDialog (`slider_dialog.h`)
- SmartFilterBlendingDialog (`smart_filter_blending_dialog.h`)
- StatisticsDialog (`statistics_dialog.h`)
- StrokeDialog (`stroke_dialog.h`)
- SystemInfoDialog (`system_info_dialog.h`)
- TgaOptionsDialog (`tga_options_dialog.h`)
- TiffOptionsDialog (`tiff_options_dialog.h`)
- UpdateBanner (`update_banner.h`)
- VanishingPointDialog (`vp_dialog.h`)
- VariationsDialog (`variations_dialog.h`)
- WarpTextDialog (`warp_text_dialog.h`)
- ZoomifyDialog (`zoomify_dialog.h`)

## Inline and platform dialog call sites (122 files)

- `automate_generators_dialog.cpp`
- `awa_dialog.cpp`
- `batch_dialog.cpp`
- `batch_runner.cpp`
- `busy_job.cpp`
- `client_registration_box.cpp`
- `color_library_dialog.cpp`
- `color_picker_dialog.cpp`
- `color_range_dialog.cpp`
- `color_settings_dialog.cpp`
- `color_table_dialog.cpp`
- `contact_sheet_run.cpp`
- `dialog_chrome.cpp`
- `dialogs.cpp`
- `duotone_options_dialog.cpp`
- `export_as_dialog.cpp`
- `export_batch.cpp`
- `export_layers_dialog.cpp`
- `export_paths_dialog.cpp`
- `file_info_dialog.cpp`
- `frame.cpp`
- `frame_batch.cpp`
- `frame_commands.cpp`
- `frame_hdr.cpp`
- `frame_pixel_aspect.cpp`
- `frame_place.cpp`
- `frame_preferences.cpp`
- `frame_quick_mask.cpp`
- `frame_selection_dialogs.cpp`
- `frame_system_info.cpp`
- `frame_update.cpp`
- `hdr_color_picker.cpp`
- `image_processor_dialog.cpp`
- `image_processor_run.cpp`
- `image_size_dialog.cpp`
- `import_save_document.cpp`
- `import_save_import.cpp`
- `import_save_open.cpp`
- `import_save_pdf.cpp`
- `import_save_recovery.cpp`
- `import_save_save.cpp`
- `indexed_color_dialog.cpp`
- `jpeg_options_dialog.cpp`
- `keyboard_shortcuts_dialog_sets.cpp`
- `layer_comps_export.cpp`
- `layer_style_dialog.cpp`
- `layer_style_pages.cpp`
- `levels_dialog.cpp`
- `liquify_dialog_options.cpp`
- `load_layers_dialog.cpp`
- `main.cpp`
- `mask_display_options_dialog.cpp`
- `match_color_dialog.cpp`
- `menu_define_custom_shape.cpp`
- `menu_edit.cpp`
- `menu_filter.cpp`
- `menu_image.cpp`
- `menu_image_mode.cpp`
- `menu_layer_style.cpp`
- `menu_measurement_scale.cpp`
- `menu_select.cpp`
- `menu_set_controller.cpp`
- `menu_smart_object.cpp`
- `menu_type.cpp`
- `menu_workspace_commands.cpp`
- `menus_tab.cpp`
- `merge_to_hdr_dialog.cpp`
- `new_document_dialog.cpp`
- `options_bar.cpp`
- `options_bar_crop.cpp`
- `options_bar_heal.cpp`
- `options_bar_pen.cpp`
- `options_bar_shape_picker.cpp`
- `panel_host_build.cpp`
- `panels/actions_panel_menu.cpp`
- `panels/actions_panel_playback.cpp`
- `panels/brush_preset_picker.cpp`
- `panels/curves_controls.cpp`
- `panels/history_panel.cpp`
- `panels/layers_panel.cpp`
- `panels/layers_panel_mask_menu.cpp`
- `panels/layers_panel_menu.cpp`
- `panels/layers_panel_type_menu.cpp`
- `panels/measurement_data_points.cpp`
- `panels/measurement_log_panel.cpp`
- `panels/navigator_panel.cpp`
- `panels/paths_panel_menu.cpp`
- `panels/properties_auto.cpp`
- `panels/properties_panel.cpp`
- `panels/styles_panel.cpp`
- `panels/swatches_panel.cpp`
- `panels/tool_presets_panel.cpp`
- `paragraph_text_size_dialog.cpp`
- `pdf_presentation_run.cpp`
- `pdf_presets_dialog.cpp`
- `pdf_save_dialog.cpp`
- `photomerge_dialog.cpp`
- `picture_package.cpp`
- `preferences.cpp`
- `preferences_agent_page.cpp`
- `preferences_dialog.cpp`
- `preferences_performance.cpp`
- `preferences_plugins_page.cpp`
- `preset_manager.cpp`
- `print_dialog.cpp`
- `raw_save_options_dialog.cpp`
- `save_for_web_color_table.cpp`
- `save_for_web_dialog.cpp`
- `save_for_web_slices.cpp`
- `save_optimized_dialog.cpp`
- `screen_mode_message.cpp`
- `script_host.cpp`
- `settings_backup.cpp`
- `shape_dialogs.cpp`
- `shortcut_set_controller.cpp`
- `statistics_dialog.cpp`
- `tool_selection.cpp`
- `variables_dialog.cpp`
- `vp_options.cpp`
- `web_output_settings.cpp`
- `web_photo_gallery.cpp`
- `zoomify_dialog.cpp`

## QWidget subclasses and custom handlers (156)

| Widget | Base | Declared handlers | File |
|---|---|---|---|
| AcrBasicPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrCalibrationPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrCheck | QWidget | container | `acr/acr_controls.h` |
| AcrCombo | QWidget | container | `acr/acr_controls.h` |
| AcrDetailPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrEffectsPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrHistogram | QWidget | container | `acr/acr_histogram.h` |
| AcrHslPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrLensPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrPanel | QWidget | container | `acr/acr_controls.h` |
| AcrParamCurveGraph | QWidget | paint, pointer, key, base identity | `acr/acr_tone_curve_panel.cpp` |
| AcrPresetsPanel | AcrPanel | container | `acr/acr_library_panels.h` |
| AcrPreviewPane | QWidget | paint, pointer, key | `acr/acr_preview_pane.h` |
| AcrRangeSlider | QWidget | paint, pointer, key | `acr/acr_controls.h` |
| AcrSlider | QWidget | paint, pointer | `acr/acr_controls.h` |
| AcrSnapshotsPanel | AcrPanel | container | `acr/acr_library_panels.h` |
| AcrSplitToningPanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrToneCurvePanel | AcrPanel | container | `acr/acr_panels.h` |
| AcrToolOptions | QWidget | container | `acr/acr_tool_options.h` |
| AcrToolbar | QWidget | container | `acr/acr_toolbar.h` |
| AcrTransformPanel | AcrPanel | container | `acr/acr_panels.h` |
| ActionsPanel | QWidget | container | `panels/actions_panel.h` |
| ActionsTreeView | QTreeView | pointer, key | `panels/actions_tree_model.h` |
| AdjustmentControls | QWidget | container | `panels/adjustment_controls.h` |
| AdjustmentsPanel | QWidget | container | `panels/adjustments_panel.h` |
| AgentControlPage | QWidget | container | `preferences_agent_page.h` |
| AnchorSelector | QWidget | paint, pointer, key | `canvas_size_dialog.h` |
| AngleDial | QWidget | paint, pointer, key | `panels/angle_dial.h` |
| AwaCanvas | QWidget | paint, pointer, key | `awa_canvas.h` |
| AwaDetail | QWidget | paint | `awa_detail.h` |
| BatchOptionsWidget | QWidget | container | `batch_dialog.h` |
| BlendIfSlider | QWidget | paint, pointer, key | `blend_if_slider.h` |
| BlurCenterWidget | QWidget | paint, pointer, key, base identity | `filter_param_controls.cpp` |
| BlurGalleryCanvas | QWidget | paint, pointer, key | `blur_gallery_canvas.h` |
| BrushPanel | QWidget | container | `panels/brush_panel.h` |
| BrushPresetPicker | QWidget | container | `panels/brush_preset_picker.h` |
| BrushTipPreview | QWidget | paint, pointer, key | `brush_tip_preview.h` |
| CanvasRuler | QWidget | paint, pointer, key | `canvas_ruler.h` |
| CanvasScrollBars | QWidget | container | `canvas_scrollbars.h` |
| ChainToggle | QToolButton | paint | `image_size_dialog.cpp` |
| ChannelRangeSlider | QWidget | paint, pointer, key | `gradient_noise_page.h` |
| ChannelRowWidget | QWidget | paint, base identity | `panels/channels_panel.cpp` |
| ChannelsPanel | QWidget | container | `panels/channels_panel.h` |
| CharacterPanel | QWidget | container | `panels/character_panel.h` |
| CharacterStylesPanel | QWidget | container | `panels/character_styles_panel.h` |
| CloneSourcePanel | QWidget | container | `panels/clone_source_panel.h` |
| ColorCompare | QWidget | paint, pointer, key | `color_picker_dialog.h` |
| ColorPanel | QWidget | container | `panels/color_panel.h` |
| ColorPicker | QWidget | container | `color_picker_dialog.h` |
| ColorPlane | QWidget | paint, pointer, key | `color_picker_dialog.h` |
| ColorRamp | QWidget | paint, pointer, key | `color_picker_dialog.h` |
| ColorRangeBar | QWidget | paint, pointer, key | `panels/color_range_bar.h` |
| ColorSwatchWidget | QPushButton | paint | `panels/color_swatch_widget.h` |
| ContourSwatch | QPushButton | paint | `layer_style_contour.h` |
| CpuHeatmap | QWidget | paint | `debug_toolset_panel.h` |
| CurvePlot | QWidget | paint, pointer, base identity | `duotone_options_dialog.cpp` |
| CurveWidget | QWidget | paint, pointer, key | `panels/curve_widget.h` |
| CurvesControls | QWidget | container | `panels/curves_controls.h` |
| DebugToolsetPanel | QFrame | pointer | `debug_toolset_panel.h` |
| DialogTitleBar | QWidget | pointer, key, base identity | `dialog_chrome.cpp` |
| DocumentFloatGrip | QWidget | paint, pointer, key, base identity | `document_float_window.cpp` |
| DocumentFloatHeader | QWidget | pointer, key, base identity | `document_float_window.cpp` |
| DocumentFloatTabBar | QTabBar | paint | `document_float_window.cpp` |
| DocumentFloatWindow | QWidget | key | `document_float_window.h` |
| DocumentTabBar | QTabBar | paint | `document_tabs.cpp` |
| DocumentTabs | QWidget | container | `document_tabs.h` |
| DocumentTileHeader | QWidget | pointer, key, base identity | `document_tile_host.cpp` |
| DocumentTileHost | QWidget | container | `document_tile_host.h` |
| DocumentTilePane | QWidget | container | `document_tile_host.h` |
| DynamicTextSection | QWidget | container | `panels/properties_dynamic_text.h` |
| FileNamingWidget | QWidget | container | `batch_dialog.h` |
| FilenameLabel | QLabel | paint | `loading_card.cpp` |
| FilesPanel | QWidget | container | `panels/files_panel.h` |
| FlareCenterPad | QWidget | paint, pointer, key, base identity | `lens_flare_dialog.cpp` |
| FocusOutline | QWidget | paint, base identity | `accessibility.cpp` |
| ForegroundBackgroundWidget | QWidget | paint, pointer, key | `toolbox.h` |
| GalleryPreviewCanvas | QWidget | paint, base identity | `filter_gallery_dialog.cpp` |
| GlyphsPanel | QWidget | container | `panels/glyphs_panel.h` |
| GradientNoisePage | QWidget | container | `gradient_noise_page.h` |
| GradientStopBar | QWidget | paint, pointer, key | `gradient_editor_dialog.h` |
| GradientSwatch | QWidget | paint, pointer, key | `gradient_editor_dialog.h` |
| Grip | QWidget | paint, base identity | `quick_compare_bar.cpp` |
| GripIcon | QWidget | paint, base identity | `debug_toolset_panel.cpp` |
| GroupHistoryChart | QWidget | paint, base identity | `debug_toolset_panel.cpp` |
| HdrPreviewCanvas | QLabel | paint | `merge_to_hdr_dialog.cpp` |
| HdrToningControls | QWidget | container | `hdr_toning_controls.h` |
| HdrToningCurvePage | QWidget | container | `hdr_toning_curve_page.h` |
| HistogramPanel | QWidget | container | `panels/histogram_panel.h` |
| HistogramStatsBlock | QWidget | base identity | `panels/histogram_stats_block.h` |
| HistogramView | QWidget | paint, pointer, key | `panels/histogram_view.h` |
| HistoryChart | QWidget | paint, base identity | `debug_toolset_panel.cpp` |
| HistoryPanel | QWidget | container | `panels/history_panel.h` |
| HudColorPicker | QWidget | paint | `hud_color_picker.h` |
| ImageView | QWidget | paint, pointer, key | `image_view.h` |
| InfoPanel | QWidget | container | `panels/info_panel.h` |
| Jpeg2000Preview | QAbstractScrollArea | paint, pointer | `jpeg2000_options_dialog.cpp` |
| JumpSlider | QSlider | pointer | `panels/jump_slider.h` |
| LayerCompsPanel | QWidget | container | `panels/layer_comps_panel.h` |
| LayerFilterBar | QWidget | container | `panels/layers_filter_bar.h` |
| LayersPanel | QWidget | container | `panels/layers_panel.h` |
| LayersTreeView | QTreeView | paint, pointer | `panels/layers_tree_view.h` |
| LensAutoPanel | QWidget | container | `lens_correction_panels.h` |
| LensCorrectionCanvas | QWidget | paint, pointer, key | `lens_correction_canvas.h` |
| LensCustomPanel | QWidget | container | `lens_correction_panels.h` |
| LevelsStrip | QWidget | paint | `levels_dialog.h` |
| LightRangeSlider | QWidget | paint, pointer, key, base identity | `blur_gallery_light_range.h` |
| LightingCanvas | QWidget | paint, pointer, key | `lighting_canvas.h` |
| LiquifyCanvas | QWidget | paint, pointer, key | `liquify_canvas.h` |
| LoadingPage | QWidget | base identity | `document_registry.cpp` |
| MeasurementLogPanel | QWidget | container | `panels/measurement_log_panel.h` |
| MenusTab | QWidget | container | `menus_tab.h` |
| NavigatorPanel | QWidget | container | `panels/navigator_panel.h` |
| NavigatorThumbnail | QWidget | paint, pointer, key, base identity | `panels/navigator_panel.h` |
| NotesPanel | QWidget | container | `panels/notes_panel.h` |
| NotificationStatusBar | QStatusBar | paint, pointer | `notification_status_bar.h` |
| NumericField | QWidget | container | `panels/numeric_field.h` |
| PanelColumn | QWidget | container | `panels/panel_column.h` |
| PanelEdgeGrip | QWidget | pointer, key, base identity | `panels/panel_float.cpp` |
| PanelFloat | QWidget | container | `panels/panel_column.h` |
| PanelFlyout | QWidget | base identity | `panels/panel_column.h` |
| PanelGroup | QWidget | container | `panels/panel_group.h` |
| PanelResizeGrip | QWidget | paint, pointer, key, base identity | `panels/panel_float.cpp` |
| ParagraphPanel | QWidget | container | `panels/paragraph_panel.h` |
| ParagraphStylesPanel | QWidget | container | `panels/paragraph_styles_panel.h` |
| PathsPanel | QWidget | container | `panels/paths_panel.h` |
| PercentField | NumericField | container | `panels/percent_field.h` |
| PickerGrip | QWidget | paint, pointer, key, base identity | `options_bar_shape_picker.cpp` |
| PlaceholderPanel | QWidget | container | `panels/placeholder_panel.h` |
| PlacementPad | QWidget | paint, pointer, key, base identity | `filter_param_controls.cpp` |
| PluginsPreferencesPage | QWidget | container | `preferences_plugins_page.h` |
| Preview | QWidget | paint, pointer, key, base identity | `picture_package.cpp` |
| PropertiesMaskPage | QWidget | container | `panels/properties_mask_page.h` |
| PropertiesPanel | QWidget | container | `panels/properties_panel.h` |
| PropertiesPixelLayer | QWidget | container | `panels/properties_pixel_layer.h` |
| QuickCompareOptionsPage | QWidget | container | `quick_compare_bar.h` |
| RampSlider | JumpSlider | paint | `panels/ramp_slider.h` |
| RenderingIndicator | QWidget | paint | `rendering_indicator.h` |
| ResizeGrip | QSizeGrip | paint | `debug_toolset_panel.cpp` |
| ShapePickerPanel | QWidget | base identity | `options_bar_shape_picker.cpp` |
| ShearCurveWidget | QWidget | paint, pointer, key, base identity | `filter_param_controls.cpp` |
| ShortcutCaptureField | QWidget | paint, key, base identity | `keyboard_shortcuts_dialog.cpp` |
| SpectrumBar | QWidget | paint | `panels/spectrum_bar.h` |
| StartScreen | QWidget | paint | `start_screen.h` |
| StylesPanel | QWidget | container | `panels/styles_panel.h` |
| SwatchGrid | QWidget | paint, pointer, key | `panels/swatches_panel.h` |
| SwatchesPanel | QWidget | container | `panels/swatches_panel.h` |
| TabSpinner | QWidget | paint, pointer, key | `tab_spinner.h` |
| TipShapeView | QWidget | paint, base identity | `panels/brush_panel.cpp` |
| ToolHintBar | QWidget | paint | `tool_hint_bar.h` |
| ToolPresetsPanel | QWidget | container | `panels/tool_presets_panel.h` |
| ToolSlotButton | QToolButton | paint, pointer | `toolbox.cpp` |
| Toolbox | QWidget | container | `toolbox.h` |
| TriangleSlider | QWidget | paint, pointer, key | `levels_dialog.h` |
| UpdatePreferencesPage | QWidget | container | `update_preferences_page.h` |
| VpCanvas | QWidget | paint, pointer, key | `vp_canvas.h` |
| WebPreviewPane | QLabel | paint | `save_for_web_preview.cpp` |
