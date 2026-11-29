# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| bif_overlap | Place black and white hit centers at equal distances, including coincident hit centers and equal actual anchor distances; press above and at or below y=24 with and without Alt | Closer actual anchor wins; equal anchor distances choose black above y=24 and white otherwise; same-pointer ties retain existing behavior | `tst_blend_if::overlappingSplitHits` |
| bif_refine_split | Drag both halves of black and white pointers at standard and minimum widths; exercise rendered anchor gaps of exactly 3 and 4 logical pixels, including rounded endpoint positions, reverse, release close, then drag normally and with Alt | Opposite endpoint stays fixed during independent drags, close pairs translate together, gestures keep ordering and Alt separates the pair again | `tst_blend_if::refineSplit` |
