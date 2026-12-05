## Approach

Store the operation on the editable contour so reordering, movement, duplication, history, and serialization carry it with the geometry. A multi-contour drawing uses continuation records so its contours act as one operand. Keep the existing shared fill for paths authored without an operation.

Use PSD path operation fields for editable Béziers in shape masks and path resources. When operations are active, evaluate components in back-to-front order and keep the original contours when the result is empty. Paths-panel and canvas consumers can continue to read the editable outline.

Route the shape and Pen options through the path commands. A drawing tool sets the incoming component's operation at its start. Path Selection updates components on the active path. Merge Shape Components explicitly resolves the ordered result to a regular outline and records its own history state. Existing lock and target eligibility rules still apply.

## Evidence

Adobe Photoshop CS6 describes drawing on existing shape layers, changing areas through Path Selection, explicit merge, and Path-mode Shape and Pen drawing. [Adobe CS6 reference, pp. 405, 445–446, and 461](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=405)

A CS6 exercise verifies that moving a subtracting component restores the former cutout and removes coverage at its new position. [Adobe Photoshop CS6 Digital Classroom](https://fliphtml5.com/qprz/vunv/Adobe_Photoshop_Cs6_Digital_Classroom_clone/#p=37)

CS6 documents Shift and Alt for area operations. The tool also uses the documented Shift+Alt intersection when held at the start of a gesture on an eligible path. Empty coverage follows the documented area operations.
