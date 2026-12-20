# ui/files-panel Specification

## Purpose

The native Files panel replaces Adobe Bridge/Mini Bridge with a local
filesystem browser: favorites, folder tree, lazy thumbnails, preview and
read-only metadata, open/place/drag routing, and persisted browser preferences.

## Requirements

### Requirement: Native Files panel replaces Mini Bridge in the Window menu

The application SHALL provide `Window > Panels > Files` (`window.panels.files`)
as a checkable panel toggle, starting hidden and showing a native Files panel
with favorites, folder tree, path bar, thumbnail grid, preview and metadata
pane. Mini Bridge SHALL NOT be emulated or exposed as a menu action.

#### Scenario: Window Panels Files toggles the native panel [files_panel_menu_entry]

- **WHEN** the user triggers `Window > Panels > Files`
- **THEN** the Files panel becomes visible and the command is checked, triggering it again hides the panel, and no Mini Bridge action exists

### Requirement: Folder navigation reports unreadable folders without becoming unusable

The Files panel SHALL navigate by folder tree, favorites, typed path and
back/forward/up history, rooted at the persisted start location (or Home when
empty or missing). Navigating to a missing or unreadable folder SHALL leave the
current folder unchanged, show an inline error, and leave the panel usable for
subsequent navigation.

#### Scenario: Folder navigation and history [files_panel_navigation]

- **WHEN** the panel opens at a configured start folder, the user navigates to another folder, types a path and presses Enter, then uses Up, Back and Forward
- **THEN** the current folder, path field and history follow each action

#### Scenario: Unreadable folder reports an inline error [files_panel_unreadable_folder]

- **WHEN** the user navigates to a folder that does not exist
- **THEN** the current folder is unchanged, the status line reports `Cannot read folder`, and navigating to a valid folder afterwards succeeds

### Requirement: Thumbnail grid scans and decodes off the UI thread with bounded caching

The grid SHALL list folders and files asynchronously, generate thumbnails
lazily on a bounded worker pool at the configured thumbnail size, drop results
from abandoned folder generations, and evict cached thumbnails LRU over the
configured byte limit (`0` means unlimited). Sorting and live name filtering
SHALL operate on loaded entries without re-reading image pixels. A large folder
SHALL not block the panel while scanning.

#### Scenario: Thumbnails are generated at the configured size [files_panel_thumbnails]

- **WHEN** a folder with images is shown and the grid requests a thumbnail for an image
- **THEN** a non-null thumbnail no larger than the configured long edge appears in the cache, and unsupported files yield no thumbnail

#### Scenario: Sort and filter do not re-read pixels [files_panel_sort_filter]

- **WHEN** the user changes the name filter and sort key/order after thumbnails are cached
- **THEN** the grid updates its rows and order while the thumbnail cache contents and byte count stay unchanged

#### Scenario: Rapid folder switching drops stale results [files_panel_rapid_switch]

- **WHEN** a thumbnail request for folder A is still in flight and the panel switches to folder B
- **THEN** folder A's entries and thumbnails are not installed in folder B's model and the cache stays free of stale results

#### Scenario: Thumbnail cache enforces its byte limit [files_panel_cache_limit]

- **WHEN** cached thumbnails exceed `thumbnailCacheLimit`
- **THEN** the oldest entries are evicted so the cache stays within the limit, while a limit of zero keeps all generated thumbnails

#### Scenario: Large folder scans asynchronously [files_panel_large_folder]

- **WHEN** the panel opens a folder with hundreds of files
- **THEN** navigation returns before the scan completes and the model eventually lists every entry

### Requirement: Preview pane and metadata are read-only and bounded to supported files

Selecting a file SHALL show its preview in the preview pane and read-only
metadata rows in the metadata pane, including the documented EXIF/IPTC subset
when present. Unsupported files SHALL show no preview and keep the panel usable.

#### Scenario: PSD thumbnail has usable pixels [files_panel_psd_thumbnail]

- **WHEN** a PSD fixture is decoded for a thumbnail
- **THEN** the returned image has the document dimensions and valid pixel data rather than a corrupt empty buffer

#### Scenario: Selected image previews with metadata [files_panel_preview_metadata]

- **WHEN** the user selects a supported image with readable metadata
- **THEN** the preview pane shows its image and the metadata pane lists its file facts plus decoded EXIF/IPTC rows

### Requirement: Open, Place, drag and context actions use existing document commands

The panel SHALL route Open and Open As Smart Object through the existing open
paths, Place through the existing File > Place sequence, Reveal through the
desktop opener, expose a context menu for those actions, and export selected
files as `text/uri-list` drag data consumed by the existing drop router.

#### Scenario: Open and Place actions emit their routes [files_panel_open_place_actions]

- **WHEN** the user invokes Open, Place, Open As Smart Object and Reveal on a selected file
- **THEN** Open opens the document through the normal open path and the other actions emit the expected path requests

#### Scenario: Enter opens the selected file [files_panel_keyboard_enter]

- **WHEN** a file is selected in the grid and the user presses Enter or Return
- **THEN** the file opens through the normal Open path

#### Scenario: Drag payload carries file URLs [files_panel_drag_payload]

- **WHEN** selected files are exported as drag data
- **THEN** the MIME data carries local-file URLs and a drop on a document canvas runs the existing Place sequence

#### Scenario: Context menu exposes the file actions [files_panel_context_menu]

- **WHEN** the grid context menu is built for a selected file
- **THEN** it offers Open, Open As Smart Object, Place, Reveal in File Manager, Add Current Folder to Favorites and Refresh, and triggering them runs the matching action

### Requirement: Favorites and Files preferences persist across launches

The panel SHALL persist `browserStartLocation`, `browserFavorites`,
`thumbnailSize` and `thumbnailCacheLimit` and restore them on the next launch.

#### Scenario: Preferences round-trip across launches [files_panel_preferences]

- **WHEN** the user changes the thumbnail size and relaunches with saved preferences
- **THEN** the start folder, favorites, thumbnail size and cache limit are restored and the new thumbnail size is saved

#### Scenario: Favorites add and remove persist [files_panel_favorites]

- **WHEN** the user adds a folder to favorites and removes it later
- **THEN** the favorites list and the persisted preference follow both changes across a relaunch
