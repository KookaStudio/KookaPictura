# Tasks

## 1. Default and migration

- [x] 1.1 Default `showSlices` off in `SessionState`, `PicturaMainWindow` and `ImageView`
- [x] 1.2 Bump the session schema to 13 and load Slices off for older sessions
- [x] 1.3 Update the `ui/view-menu` and `tools/slice-tool` requirements

## 2. Tests

- [x] 2.1 `tst_view_menu`: fresh defaults show no slice overlay; the toggle turns it on
- [x] 2.2 `tst_session_store`: schema 12 resets once; schema 13 keeps the stored value
- [x] 2.3 Existing tests that relied on the old default turn Slices on explicitly
