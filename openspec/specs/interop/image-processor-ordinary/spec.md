# Image Processor Specification

## Purpose

Convert PSD, JPEG and supported Camera Raw documents to selected formats in one Image Processor run.

## Requirements

### Requirement: Image Processor controls

The File > Scripts > Image Processor command SHALL present sources Open Files and Folder, a save location, JPEG, PSD and TIFF output selections, JPEG quality 0–12, independent resize-to-fit enablement and width and height for each output format, JPEG conversion to sRGB, PSD Maximize Compatibility, TIFF LZW Compression, optional action set and action, Copyright Info, Include ICC Profile, and settings Save and Load. Open First Image To Apply Settings SHALL be available for supported Camera Raw folder inputs.

#### Scenario: Controls include Raw settings reuse [ip_controls]
- **WHEN** Image Processor opens
- **THEN** the processing controls and Open First Image To Apply Settings are available

#### Scenario: Settings round trip [ip_settings]
- **WHEN** settings with changed source, outputs and options are saved and loaded
- **THEN** the supported settings are restored

### Requirement: Ordinary sources and outputs

The processor SHALL accept PSD and JPEG files from a selected folder or documents already open, and SHALL NOT require an action. For each input it SHALL write every selected output to the corresponding JPEG, PSD or TIFF subfolder under the chosen save location, using the selected options. Folder discovery SHALL include recognized Camera Raw inputs alongside PSD and JPEG, and SHALL report unsupported or undecodable Raw files and settings by path rather than silently skipping or approximating them. Output names SHALL use the input stem and the format suffix (.jpg, .psd, .tif). For collisions with existing or planned output names, the processor SHALL choose a deterministic unique numeric suffix and SHALL publish atomically without replacing an existing destination. If another writer creates a chosen name before publication, it SHALL retry with the next suffix and preserve the intervening file.

Folder discovery SHALL be nonrecursive and SHALL refuse more than 10,000 directory entries or 256 eligible inputs. The bounded disk path SHALL refuse input files above 32 MiB before decoding. Open Files SHALL snapshot at most 32 tabs and SHALL accept plain RGB or grayscale documents at 8 or 16 bits per channel, up to 8192 pixels per side, 16 million canvas pixels, and 128 plain pixel layers. It SHALL report unsupported layer or document features and keep unsupported sources unchanged.

#### Scenario: JPEG folder writes selected formats without an action [ip_jpeg_folder]
- **WHEN** a folder contains a supported JPEG and JPEG, PSD and TIFF are selected without an action
- **THEN** all three outputs are published in separate format subfolders and the open-document list remains unchanged

#### Scenario: Folder converts to three formats [ip_folder_formats]
- **WHEN** a folder contains a PSD and a JPEG and all three output formats are selected without an action
- **THEN** each input produces a JPEG, PSD and TIFF in the respective format subfolder

#### Scenario: Open documents are sources [ip_open_files]
- **WHEN** two open PSD or JPEG documents are selected as the source
- **THEN** both are processed using their open document content

#### Scenario: Output collisions receive unique names [ip_collision]
- **WHEN** two inputs have the same stem or an output name already exists
- **THEN** each output receives a distinct numeric suffix as needed and no existing file is overwritten

The format subfolders SHALL reject symlinks and nondirectory entries. Publication SHALL use the opened output directory so replacing the selected path with a symlink during processing cannot redirect writes.

#### Scenario: Symlinked format directory is refused [ip_directory_symlink]
- **WHEN** a selected format subfolder is a symlink or a nondirectory entry
- **THEN** the processor reports the unsafe output folder without publishing an output through it

#### Scenario: Replacing the opened format directory cannot redirect output [ip_directory_replaced]
- **WHEN** another process tries to replace the opened format directory with a symlink during the run
- **THEN** the replacement attempt is refused or the run reports that the output folder changed
- **AND** staged files are cleaned up and no file is written through the replacement

The staging area SHALL prevent other filesystem users from modifying the staged content where permissions are supported. The processor SHALL detect a replaced staged entry when checking its identity before publication. Concurrent processes with the same account privileges may modify that account’s files; arbitrary mutation under that account during the identity check and publication is outside the concurrency contract.

#### Scenario: Replaced staging file is refused [ip_staging_replaced]
- **WHEN** another process attempts or completes replacement of the staged file before the publisher checks its identity
- **THEN** the replacement attempt is refused or the run refuses publication
- **AND** the final name is never bound to the substituted file

#### Scenario: Intervening destination is not overwritten [ip_collision_race]
- **WHEN** another writer creates a planned destination after preflight and before publication
- **THEN** the intervening file retains its exact bytes and the output is atomically published under a different unique suffix

#### Scenario: Unsupported Raw is reported [ip_raw_boundary]
- **WHEN** a folder contains one JPEG and an unsupported Camera Raw file
- **THEN** the JPEG is processed and the Raw path and reason are reported without a Raw output

### Requirement: Reuse existing Camera Raw settings

For each supported Raw input with Open First Image To Apply Settings off, the processor SHALL use that input’s current supported Raw settings, resolved using the existing preferred database or sidecar, the alternate store, embedded XMP, then defaults and as-shot white balance. With the option on, it SHALL open the first supported Raw input in the Raw dialog, seed it from that input’s current settings, and use the accepted settings for that input and subsequent supported Raw inputs in the run. The accepted settings SHALL be transient: the processor SHALL NOT write source sidecars or the settings database. Each Raw source SHALL retain its own camera metadata, crop and orientation. The processor SHALL inspect meaningful Raw develop fields, tolerate unrelated namespaces and ordinary version and HasSettings metadata, and report and refuse malformed known fields or unsupported non-default develop values rather than silently dropping them. Cancelling the first Raw dialog SHALL cancel the run before Raw output is written. These restrictions are Pictura behavior, not a claim of full Adobe Camera Raw compatibility.

When a first-image workflow supplies an output color profile, the processor SHALL apply that supported profile to later PSD and JPEG inputs through the existing color conversion path; when the profile cannot be represented or converted it SHALL report the limitation and refuse the affected input. The first-image workflow SHALL provide a profile chooser with sRGB IEC61966-2.1, Adobe RGB (1998), and ProPhoto RGB, and SHALL use the chosen supported profile for later PSD and JPEG inputs.

#### Scenario: Per-file settings without reuse [ip_raw_individual]
- **WHEN** two supported Raw inputs carry different supported exposure settings and reuse is off
- **THEN** each is developed using its own current settings

#### Scenario: First accepted settings are reused [ip_raw_reuse]
- **WHEN** the first supported Raw input’s exposure is changed and accepted with reuse on
- **THEN** that accepted setting develops both the first and later supported Raw inputs without changing their sidecars or database records

#### Scenario: Unsupported Raw settings are refused [ip_raw_unsupported_setting]
- **WHEN** a Raw input or first-image settings record includes an unsupported develop setting
- **THEN** the processor names the setting and refuses the affected input without silently dropping it

#### Scenario: Ordinary XMP metadata is tolerated [ip_raw_metadata]
- **WHEN** a Raw record contains supported develop fields together with unrelated namespaces, version and HasSettings metadata
- **THEN** it is accepted and its supported develop values are applied

#### Scenario: Malformed known Raw field is refused [ip_raw_malformed]
- **WHEN** a known develop field has an invalid value
- **THEN** the input is refused and the field is named

#### Scenario: Unsupported non-default develop field is refused [ip_raw_unknown]
- **WHEN** an unsupported develop field has a non-default value
- **THEN** the input is refused and the field is named

#### Scenario: Cancel first Raw dialog [ip_raw_cancel]
- **WHEN** the first Raw settings dialog is cancelled
- **THEN** the run stops without writing any Raw output

#### Scenario: First-image profile chooser lists supported profiles [ip_first_profile_choices]
- **WHEN** the first-image profile chooser opens
- **THEN** it offers sRGB IEC61966-2.1, Adobe RGB (1998), and ProPhoto RGB

#### Scenario: First-image profile is applied [ip_first_profile]
- **WHEN** a supported first-image profile is chosen and later inputs include PSD and JPEG
- **THEN** those inputs are converted to the chosen profile before selected outputs are written

#### Scenario: Unsupported first-image profile is refused [ip_first_profile_unsupported]
- **WHEN** the chosen first-image profile cannot be represented or converted
- **THEN** the affected input is refused with a diagnostic rather than silently using a different profile

### Requirement: Format and processing options

JPEG eligibility SHALL use the document’s actual retained color mode and bit depth, not merely the working buffer mode or depth. JPEG output SHALL accept supported RGB documents and convert 16-bit RGB to 8-bit on the JPEG-only output copy through the existing depth conversion. PSD and TIFF copies SHALL retain the input depth. For unsupported JPEG modes or depths, the processor SHALL report the limitation and write no output for that input. JPEG without sRGB conversion SHALL preserve the source RGB working values and, when ICC is enabled, its RGB profile. This restriction is a Pictura limitation, not verified CS6 behavior. The chosen JPEG quality SHALL be used in the JPEG output; PSD Maximize Compatibility and TIFF LZW Compression SHALL be passed to their respective writers. Resize to Fit SHALL preserve aspect ratio within the specified width and height and SHALL NOT upscale an image already within both bounds; dimensions SHALL be rounded to the nearest pixel with a minimum of one. This no-upscale rule is a Pictura default, not verified CS6 behavior. JPEG quality values 0 through 12 SHALL map respectively to Qt quality values 60, 64, 68, 72, 75, 78, 81, 84, 86, 89, 92, 95 and 98. JPEG Convert Profile To sRGB SHALL convert the JPEG output to sRGB without converting other outputs. Copyright Info SHALL overwrite the IPTC copyright notice; Include ICC Profile SHALL control profile embedding in each output. Each selected format SHALL receive its own resize enablement and bounds independently.

#### Scenario: Format options reach writers [ip_format_options]
- **WHEN** JPEG quality 3, PSD Maximize Compatibility and TIFF LZW are selected
- **THEN** the written JPEG uses quality 3, the PSD contains the compatibility composite, and the TIFF uses LZW

#### Scenario: Unsupported JPEG mode or depth is refused [ip_jpeg_unsupported]
- **WHEN** JPEG and PSD output are selected for a CMYK or Lab input
- **THEN** the input is reported as unsupported for JPEG and neither output is written for that input

#### Scenario: Retained mode and depth govern eligibility [ip_jpeg_retained]
- **WHEN** a real retained CMYK PSD has an RGB8 working representation and JPEG output is selected
- **THEN** the input is refused based on its document mode and no output is written

#### Scenario: Sixteen-bit RGB produces eight-bit JPEG only [ip_jpeg_depth]
- **WHEN** a 16-bit RGB input is exported to JPEG and PSD
- **THEN** JPEG is 8-bit and PSD remains 16-bit

#### Scenario: JPEG without conversion retains RGB values and profile [ip_jpeg_rgb_profile]
- **WHEN** an 8-bit Adobe RGB input is exported to JPEG with sRGB conversion off and ICC enabled
- **THEN** decoded RGB values correspond to the source within JPEG tolerance and the Adobe RGB profile is embedded

#### Scenario: Resize fits bounds [ip_resize]
- **WHEN** an 800 by 400 image is processed with resize bounds 200 by 200
- **THEN** its resized output is 200 by 100

#### Scenario: Per-format resize options are independent [ip_resize_independent]
- **WHEN** an 800 by 400 image is exported to JPEG at 200 by 200 bounds and PSD at 400 by 400 bounds
- **THEN** JPEG is 200 by 100 and PSD is 400 by 200

#### Scenario: Small images are not enlarged [ip_no_upscale]
- **WHEN** a 100 by 50 image is processed with resize bounds 200 by 200
- **THEN** its output remains 100 by 50

#### Scenario: JPEG quality mapping [ip_quality]
- **WHEN** a JPEG is encoded at quality 0, 3 or 12
- **THEN** its JPEG quantization tables match the same encoder invoked at Qt quality 60, 72 or 98 respectively

#### Scenario: sRGB is JPEG-specific [ip_srgb]
- **WHEN** an Adobe RGB input is written to JPEG and PSD with JPEG sRGB conversion enabled
- **THEN** the JPEG pixels are converted to sRGB and the PSD retains the source colour space

#### Scenario: Copyright and ICC [ip_metadata]
- **WHEN** Copyright Info replaces an existing notice and Include ICC Profile is enabled
- **THEN** each selected output carries the replacement IPTC copyright and its applicable profile

#### Scenario: ICC disabled [ip_no_icc]
- **WHEN** Include ICC Profile is disabled
- **THEN** the selected outputs carry no embedded ICC profile

### Requirement: Optional action and failure

When Run Action is selected the named loaded action SHALL run for each input with playback dialogs suppressed before output is written. Playback SHALL use a temporary owned copy of each input, including unsaved edits from an open document; original open documents SHALL retain their pixels, path, modified state and history. Before processing, the system SHALL reject an action that can open, close or save documents, change the active document, invoke an unclassified command, or reach such a step through Play or Conditional; it SHALL name the offending step and perform no action steps or output writes. This restriction is a Pictura default and is not verified CS6 behavior. A missing action or failed playback SHALL be reported and SHALL NOT be treated as a successful output for that input. Cancellation SHALL stop before processing further inputs and SHALL NOT leave a partially written output at its final path.

#### Scenario: Action is optional and applied [ip_action]
- **WHEN** an action rotating the image 90 degrees is selected for a non-square input
- **THEN** the outputs contain the rotated image without a playback dialog

The preflight SHALL refuse actions exceeding 4096 expanded steps. It SHALL read the active selection fact from an Open Files snapshot and clear that fact after a successful whole-image rotation. The rotation SHALL hold its output admission until the scratch document is replaced or finishes serialization.

#### Scenario: Unsafe action is refused before execution [ip_action_unsafe]
- **WHEN** a selected action reaches a Save As or Open step through a nested Play
- **THEN** the run reports the offending step before executing any step and writes no output or recorded file

#### Scenario: Open source remains unchanged [ip_open_ownership]
- **WHEN** a mutating action processes an open modified document
- **THEN** the output reflects the action and the original document pixels, path, modified state and history are unchanged

#### Scenario: Both conditional branches are checked [ip_action_branches]
- **WHEN** an enabled Conditional reaches a safe action in one branch and an unsafe action in the other
- **THEN** preflight rejects the action even if the unsafe branch would not be chosen

#### Scenario: Disabled steps are ignored [ip_action_disabled]
- **WHEN** an otherwise safe action contains a disabled unsafe step
- **THEN** preflight ignores that disabled step

#### Scenario: Cycles and unknown steps are refused [ip_action_cycle_unknown]
- **WHEN** an action has a recursive Play cycle or an unknown enabled step
- **THEN** preflight refuses it and names the problem before execution

#### Scenario: Failed action is reported [ip_action_failure]
- **WHEN** the selected action fails on an input
- **THEN** the failure is reported and the input is not reported as successfully exported

#### Scenario: Cancel stops the run [ip_cancel]
- **WHEN** a run is cancelled during an input
- **THEN** no later input is processed and no interrupted output is left partially written at its final path

### Requirement: Resource admission and shared invocation

The processor SHALL use the application’s existing capped file reads, decode budgets, geometry and save memory admission, with checked estimates for its own additional live buffers; it SHALL report admission or decoding failures, release reservations and temporary documents on all exits, and preserve the original open documents. The dialog and programmatic entry point SHALL use the same processing behavior for equivalent inputs and options.

#### Scenario: Memory refusal cleans up [ip_memory]
- **WHEN** memory admission is refused while preparing an input or output
- **THEN** the failure is reported, reservations and temporary documents are released, and the original document is unchanged

#### Scenario: Predecode admission refusal [ip_memory_decode]
- **WHEN** admission is refused before allocating buffers to decode a source
- **THEN** decoding does not start, the input is reported and any reservation is released

#### Scenario: Metadata admission refusal [ip_memory_metadata]
- **WHEN** admission is refused for metadata injection while encoded output is live
- **THEN** the input fails visibly, no final output is published, and all buffers and reservations are released

#### Scenario: Action document switch is refused [ip_switch]
- **WHEN** an action contains a document-switching command
- **THEN** preflight reports the offending step and performs no action steps or output writes

#### Scenario: Dialog and programmatic output agree [ip_equivalence]
- **WHEN** the same source and options are processed through the dialog and programmatic entry point
- **THEN** their output files have equivalent dimensions, decoded pixels, format options and metadata
