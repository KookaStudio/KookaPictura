# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| rtl_import | Import a generated RTL TS, save selection, reload preferences and construct a frame through the production startup installer. | QApplication and frame are RTL, translation is active and untranslated text is English; native restart is covered below. | `tst_rtl_interface_layout::importedRtl` |
| rtl_fallback | Select each LTR language and missing and invalid imported catalogs under an RTL system. | Actual fallback determines LTR direction. | `tst_rtl_interface_layout::fallbackDirection` |
| rtl_selftest | Invoke the production startup helper in self-test mode under RTL and launch self-test with an RTL environment. | Startup selects LTR and self-test succeeds with English output. | `tst_rtl_interface_layout::selfTestDirection` |
| rtl_chrome | Construct equivalent RTL/LTR frames. | Menu, toolbox and dock geometry mirror, identities remain. | `tst_rtl_interface_layout::chromeMirrors` |
| rtl_canvas | Compare document and Blur Gallery canvases at equal geometry, zoom and offset in both directions; move their scrollbars. | Pointer mapping, rulers and pan direction match. | `tst_rtl_interface_layout::canvasInvariant` |
| rtl_bidi | Exercise actual import/save, batch and export filename/path labels and Merge to HDR measurement labels using mixed-direction filenames and signed decimals. | Values remain ordered and data unchanged. | `tst_rtl_interface_layout::mixedDirection`, `tst_loading_tab::rtlNativeOpenFailureKeepsRawAndDisplaySeparate`, `tst_offthread_jobs::rtlNativeSaveFailureDisplaysIsolatedName`, `tst_merge_to_hdr::rtlExposureLabels`, `tst_info_panel::rtlRulerMeasurement`, `tst_batch_run::rtlSaveFailureKeepsLogRaw`, `tst_batch_run::rtlPsdOpenFailureDisplaysIsolatedName` |
| rtl_numeric | Use a comma-decimal numeric locale with RTL UI, edit a numeric field. | Separator follows numeric locale and stored value is unchanged. | `tst_rtl_interface_layout::numericLocale` |
| Native platform smoke | Launch with an imported RTL catalog on Wayland and XCB; inspect menus, toolbox, docks and mixed-direction labels; pan, use rulers and draw at a known coordinate, then restart LTR. | Chrome mirrors; text is legible; canvas coordinates and interaction direction match. | manual: offscreen Qt cannot exercise native platform rendering and input |
