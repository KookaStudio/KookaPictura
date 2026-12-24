# Picture Package

Use **File ▸ Automate ▸ Picture Package** to arrange several prints on a page.
Choose a JPEG or PNG and a starting layout. Pictura repeats the photo in every
region. Click a region to choose a replacement, or drop a photo onto it.
Choose **Folder** to create one package per photo in that folder.

Set the resolution and color mode. You can label each photo with its filename
or custom text. Leave **Flatten all layers** off to keep photos and labels
editable. Pictura opens each package as a new document. To print at the
specified physical sizes, choose **File ▸ Print**, select **Actual Size** and
turn off any printer-driver scaling.

## Custom layouts

Choose **Edit Layout** to change the page dimensions or edit, add and remove
regions. **Save** writes a Pictura layout file with the `.kpl` extension.
**Load** opens a saved layout. A layout stores the page and its regions, so you
can use the same file with different photos and print settings.

A version 1 layout is UTF-8 text. Start with `pictura-picture-package 1`,
followed by a `name` line and a `page-mm` line with width and height in
millimeters. Add one `slot-mm` line per region in the order you want them
listed. Each region uses X, Y, width and height. Coordinates start at the
upper-left corner. Use a period for decimals and up to three fractional
digits. Use a single space between fields. LF and CRLF line endings both work.

```text
pictura-picture-package 1
name Two 4 × 6 prints
page-mm 215.900 279.400
slot-mm 15.000 20.000 152.400 101.600
slot-mm 15.000 140.000 152.400 101.600
```

Regions can touch along an edge. Keep each region inside the page and avoid
overlap. Page sides can range from 25 to 650 mm. Each layout can hold up to
64 regions and 16 KiB of text. Layout names can contain up to 80 characters
with no leading or trailing whitespace.

The generator accepts up to 48 pages and 256 photo placements per run and
checks the job's memory needs before preparing the pages.
