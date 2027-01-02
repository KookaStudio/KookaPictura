# Design

## Context

The preview submits a coarse frame and then develops an entire pyramid level before cropping for display. This also happens on localized pans and slider edits.

## Goals / Non-Goals

Bound work to visible pixels on supported paths. Preserve independent settings, zoom, current comparisons, histogram and sampling. No application-wide cache or final render changes.

## Decisions

Choose a level using the physical scale of the image rectangle. Map each visible view intersection to a fixed source grid. Request only missing cells, including resampling borders, from workers owning immutable inputs. Preserve integer source origins and level dimensions across tiles. Keep worker concurrency bounded. Reuse completed cells across pan. Compose a contiguous sharp viewport from tile interiors before display to prevent seams. Keep the prior sharp coverage until the next generation is complete. Use provisional pixels outside the prior coverage. The background thumbnail supplies the full-image histogram. For unsupported nonlocal processing, explicitly use the existing complete-level worker and crop the visible part.

## Risks / Trade-offs

Nonlocal kernels and spatial transforms can invalidate cropped results. Require whole-frame comparisons and explicit fallback checks. Limit memory to visible tiles, bounded overscan and replacement frames. No timing gates.
