## 1. Tests

- [x] 1.1 Write the `pictura-render` raw Smart Object tests
- [x] 1.2 Write the changed-file test in `pictura-app`
- [x] 1.3 Write `tst_raw_smart_object` and register it

## 2. Engine

- [x] 2.1 Add the raw develop filter marker to `pictura-codec`
- [x] 2.2 Move the raw develop into `pictura-render`
- [x] 2.3 Render embedded raw payloads and skip the raw develop filter in the chain
- [x] 2.4 Open a raw source as a Smart Object document, and re-edit one

## 3. App

- [x] 3.1 Add the open and re-edit jobs and the raw suffix query to the bridge
- [x] 3.2 Shift on OK and the "Open Object" label
- [x] 3.3 Route Edit Contents, Filter > Pictura Raw and Export Contents

## 4. Trackers

- [x] 4.1 Update `PARITY.md` and `ROADMAP.md`
- [x] 4.2 Archive the change

## Review follow-ups

- [x] Refuse to edit or reset an imported raw object with baked pixels
- [x] Show a hidden smart filter group when an edit is accepted
- [x] Remove the raw develop filter in a document job
- [x] Require a sensor image before an embedded NEF or ARW counts as raw
- [x] Offer Reset Transform on raw objects, and no blending options on the raw filter row
