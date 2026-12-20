## Approach

Use independent Slice options with the existing numeric fields and snapping. Apply a guide grid as one document edit so Undo restores the previous slices and metadata.

Use the Qt thread pool and immutable image/settings snapshots for expensive preview work. Allow one request in flight per dialog and discard superseded results. Keep only a few bounded display images and palette entries. Encode indexed panes from one quantization. Leave file export on the current full-size path. Use the existing input-blocking dialog helper and Pictura controls.

Public references are [Adobe Slice help](https://helpx.adobe.com/photoshop/desktop/save-and-export/save-files/create-slices-in-photoshop.html) for geometry and guide replacement and [Adobe CS6 Help](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=670) for web optimization and comparison panes.
