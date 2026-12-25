# Tasks

## 1. Delegate and tree view

- [x] 1.1 Extract the delegate and register its sources in panels.cmake. Confirm all LayerRowDelegate definitions live in the delegate module and retain the painting and rename cases in test-plan.md.
- [x] 1.2 Extract LayersTreeView and register its source. Confirm the model header contains no view definition or view include and retain both drop cases.

## 2. Panel dependencies

- [x] 2.1 Replace external and test includes of layers_panel_internal.h with direct dependencies. Inspect all remaining matches to confirm only Layers panel sources include it.
- [x] 2.2 Move filtering and isolation methods together and register their source. Remove the layers_panel.cpp exception and check the file-size guard and isolationMode case.

## 3. Integration

- [x] 3.1 After all edits, build the shell and affected Qt suites under the repository CPU budget. Run the existing Layers panel suites and other affected tests offscreen and confirm every test-plan case passes.
