# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `hdc_16_store` | Read a 16-bit PSD with an extra channel, or set native samples on a 16-bit document. | The document exposes `Samples::U16` for the channel and the working `Channel` holds its high bytes. | `pictura-core::high_depth_channel_store_round_trips`, `pictura-codec::depth16_extra_channel_retains_native_samples` |
| `hdc_32_store` | Read a 32-bit PSD with an extra channel, or set native samples on a 32-bit document. | The document exposes `Samples::F32` for the channel and the working plane holds the shared narrowed bytes. | `pictura-core::high_depth_channel_store_round_trips`, `pictura-codec::depth32_extra_channel_retains_native_samples` |
| `hdc_8_store` | Inspect an 8-bit document with an extra channel. | `extra_channel_samples` returns `None` and the 8-bit working plane is authoritative. | `pictura-core::eight_bit_channel_has_no_native_store` |
| `hdc_to_16` | Convert an 8-bit selection with coverage 64 to 16-bit samples. | Each sample is 16448. | `pictura-select::selection_widens_to_native_samples` |
| `hdc_from_32` | Convert 32-bit samples holding 0.5 to a selection. | Coverage is 128. | `pictura-select::native_samples_narrow_to_selection` |
| `hdc_len_error` | Call `from_channel_samples` with a short sample slice. | A size-mismatch error is returned. | `pictura-select::from_channel_samples_rejects_wrong_length` |
| `hdc_sel_round_trip` | Widen an 8-bit selection to 16-bit and 32-bit samples and narrow back. | Every coverage byte equals the original. | `pictura-select::selection_round_trips_through_native_samples` |
| `hdc_combine_replace` | Save selection 64 with Replace into a 16-bit channel. | Native samples become 16448. | `pictura-app::save_selection_into_high_depth_channel_replaces_at_native_depth` |
| `hdc_combine_add` | Save selection 64 with Add into a 16-bit channel holding `0x8001`. | Native channel stays `0x8001`. | `pictura-select::native_combine_preserves_fractional_coverage`, `pictura-app::save_selection_into_high_depth_channel_combines_at_native_precision` |
| `hdc_combine_intersect` | Save selection 128 with Intersect into a 16-bit channel holding `0x8001`. | Result is the rounded product and not a multiple of 257. | `pictura-select::native_combine_intersect_is_rounded_product` |
| `hdc_combine_f32` | Save selection 128 with Add into a 32-bit channel holding 0.25, then Subtract 64. | Add stores `128/255` and Subtract leaves `64/255`, keeping float precision. | `pictura-select::native_combine_f32_preserves_fraction`, `pictura-app::save_selection_into_f32_channel_keeps_fraction` |
| `hdc_undo_native` | Save Selection into a high-depth channel, apply history, then undo. | Native samples and working plane return to previous values. | `pictura-app::high_depth_channel_save_undo_restores_native_samples` |
| `hdc_selected_native` | Save selection with Add into a 16-bit Selected Areas channel. | Native complement is combined and stored complemented. | `pictura-app::high_depth_selected_channel_combines_in_native_space` |
| `hdc_load_narrow` | Load selection from a 16-bit channel holding `0x8040`. | Selection coverage is 128. | `pictura-app::load_selection_narrows_high_depth_channel` |
| `hdc_load_selected` | Load a 32-bit Selected Areas channel holding 0.9. | Complements to 0.1, then narrows to 25. | `pictura-app::load_selection_complements_high_depth_selected_channel_first` |
| `hdc_new_channel` | Invoke New Channel on a 16-bit document. | New channel has a `u16` zero plane and zero working bytes. | `pictura-app::new_channel_adds_native_zero_plane` |
| `hdc_move_channel` | Translate a 16-bit channel with fractional samples. | Native samples shift and keep low bits. | `pictura-app::moving_high_depth_channel_keeps_native_samples` |
| `hdc_toggle_native` | Toggle a 16-bit channel holding `0x8001` to Selected Areas. | Native plane becomes `0x7ffe`; working plane is complemented. | `pictura-app::sense_toggle_complements_native_channel` |
| `hdc_delete_native` | Delete the first of two high-depth channels. | The second channel's native samples remain attached in order. | `pictura-app::deleting_high_depth_channel_keeps_later_native_plane` |
| `hdc_psd16_roundtrip` | Read and write a 16-bit PSD with fractional extra-channel samples. | Output depth is 16 and native extra bytes are exact. | `pictura-codec::high_depth_extra_channel_round_trips_psd` |
| `hdc_psd32_roundtrip` | Read and write a 32-bit PSD with fractional float extra-channel samples. | Output depth is 32 and native extra bytes are exact. | `pictura-codec::high_depth_extra_channel_round_trips_psd` |
| `hdc_psd16_edit` | Edit a 16-bit extra channel via `set_extra_channel_samples` and write. | Output extra plane holds edited native samples. | `pictura-codec::edited_native_extra_channel_reemits_fraction` |
| `hdc_psb_roundtrip` | Write and read a 16-bit PSB with an extra channel. | Native extra bytes and depth round-trip. | `pictura-codec::high_depth_extra_channel_round_trips_psb` |
| `hdc_psd_tools` | Write 16/32-bit PSDs and decode with `psd-tools`. | psd-tools header depth/channels and extra plane bytes match. | `pictura-codec::psd_tools_reads_high_depth_extra_channels` |
| `hdc_oracle_skip` | Run the oracle tests without `psd-tools` installed. | Oracle reports skip and suite passes. | `pictura-codec::psd_tools_reads_high_depth_extra_channels` |
| Layer-mask high-depth destination | Save a selection into a high-depth layer mask. | Remains 8-bit working behavior; follow-up issue owns native layer masks. | manual: out of scope for #1331 by clarification; no automated parity expected |
