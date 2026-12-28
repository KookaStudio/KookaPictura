## Context

PAN-024 and TOOL-018 define the interaction. The marker collection already participates in history. Keep its document order and use the existing yellow icon and blank author as initial defaults.

## Goals / Non-Goals

Preserve editable text notes, their anchor, author and icon colour. Audio, PDF replies and new print or save dialogs are outside #522.

## Decisions

- [Adobe Notes help](https://helpx.adobe.com/photoshop/desktop/save-and-export/metadata-content-credentials/work-with-notes-in-photoshop.html) describes Author, the icon colour picker and nonprinting icons. Use tool defaults on insertion and edit selected markers through the existing history path.
- [Adobe file format specification](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/) describes Anno 2.1, txtA records with rectangles, colour, Pascal author and txtC text. Use bounded records, RGB and Unicode text. The Pascal author can carry at most 255 bytes.
- [Adobe community TIFF technical note discussion](https://community.adobe.com/questions-707/get-the-layer-details-of-a-tiff-using-libtiff-1217202) identifies Anno in ImageSourceData tag 37724. Reuse the big-endian PSD block in layered and flattened TIFF.
- [Adobe PDF annotation reference](https://opensource.adobe.com/dc-acrobat-sdk-docs/library/pdfmark/pdfmark_Basic.html) documents Rect, Contents, T and C. Convert document pixels to PDF points and invert Y. Reopen editable PDFs through their PSD payload and read page annotations on raster import.

## Risks / Trade-offs

Preserve unsupported PSD data where possible. Skip unreadable optional notes without failing pixel import. Interoperability with CS6 is unverified.
