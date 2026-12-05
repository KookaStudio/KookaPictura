## Behavior

Photoshop CS6 joins selected shape layers with **Merge Shapes** or Ctrl+E. The upper shape supplies the appearance, while the component outlines remain separate. The user selects an operand with Path Selection before applying one of the area operations. [Contemporaneous Photoshop CS6 walkthrough](https://www.deke.com/content/shaping-up-five-useful-observations-for-understanding-photoshop-shape-layer) [Adobe Photoshop CS6 path selection reference](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=445)

## Implementation

Use the existing selected-layer merge command and structural splice. Resolve the selection and construct the replacement before changing the layer tree. Keep the top mask's supported metadata and appearance and clear its single-shape origination because the result is a regular editable vector path. The result uses the topmost selected slot and ordinary merge history and selection handling.

Use PSD path records for the result. Convert each source's unannotated contours to native Combine and continuation records, so winding is shared only within that source. Process sibling layers bottom to front. The bottom source can retain its ordered operations intact. An upper source must contribute only additive groups. A flat path expression cannot compose an independent upper subtraction over lower geometry without potentially subtracting from that lower geometry as well. If the upper expression, fill rules, or mask features cannot be carried forward faithfully, disable the command before mutation. The existing raster merge remains available for eligible mixed or raster selections.
