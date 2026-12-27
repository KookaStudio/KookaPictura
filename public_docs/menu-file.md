# The File menu

The File menu opens, saves and exports documents. The commands at the top work on the
current document; the submenus gather imports, exports, automation and scripts.

## New, open, save and close

These commands create and open documents, save them, and close them. The
shortcut is shown beside each command; **Open Recent** fills in as you open
files.

| Command | Shortcut | What it does | More |
|---|---|---|---|
| New… | `Ctrl+N` | Creates a new document; the New dialog sets its size, mode and background. | [Guide](opening-files.md) |
| Open... | `Ctrl+O` | Opens a document from disk. | [Guide](opening-files.md) |
| Browse… | `Ctrl+Alt+O` | Opens the file browser instead of the plain Open dialog. |  |
| Open As… | `Ctrl+Alt+Shift+O` | Opens a file with a chosen format when the extension is misleading. | [Guide](opening-files.md) |
| Open As Smart Object… | `—` | Opens the file as a smart object in a new document. | [Guide](opening-files.md) |
| Close | `Ctrl+W` | Closes the active document and asks about unsaved changes. |  |
| Close All | `Ctrl+Alt+W` | Closes every open document. |  |
| Save | `Ctrl+S` | Saves the document in its current format. | [Guide](opening-files.md) |
| Save As… | `Shift+Ctrl+S` | Saves the document under a new name or format. | [Guide](opening-files.md) |
| Save a Copy… | `—` | Saves a copy and keeps the current document and its path. | [Guide](opening-files.md) |
| Export As… | `—` | Exports a flattened copy as PNG, JPEG, TIFF, WebP or another format. | [Guide](opening-files.md) |
| Quick Export as PNG | `—` | Exports a PNG with the last-used settings, without a dialog. | [Guide](opening-files.md) |
| Save for Web & Devices… | `Ctrl+Alt+Shift+S` | Opens the Save for Web dialog for a compressed web image. | [Guide](opening-files.md) |
| Revert… | `F12` | Reloads the document from disk and discards unsaved changes. |  |
| Place… | `—` | Places another image as a smart object in the current document. |  |
| File Info… | `Ctrl+Alt+Shift+I` | Edits the document's title, author and other metadata. |  |
| Print… | `Ctrl+P` | Prints the document. |  |
| Print One Copy | `Ctrl+Alt+Shift+P` | Prints one copy with the last-used settings. |  |
| Exit | `Ctrl+Q` | Quits Kooka Pictura and asks about unsaved documents. |  |

## Import

**Import** brings data into the current document. Variable data sets read a
list of values for a template; WIA Support is a Windows scanner import that is
not available yet.

| Command | Shortcut | What it does | More |
|---|---|---|---|
| Variable Data Sets | `—` | Loads a data-set list for a template. | [Guide](opening-files.md) |

## Export

**Export** writes a copy in another form. **Export As** and **Quick Export as
PNG** are also on the top level; the submenu adds data sets, Zoomify and paths.

| Command | Shortcut | What it does | More |
|---|---|---|---|
| Data Sets As Files… | `—` | Writes one file for each data set. | [Guide](opening-files.md) |
| Zoomify… | `—` | Exports a zoomable image for the web. |  |
| Paths to Illustrator… | `—` | Writes the document's paths as an Illustrator file. |  |

## Automate

**Automate** runs actions over images or generates new documents and files.

| Command | Shortcut | What it does | More |
|---|---|---|---|
| Batch… | `—` | Runs an action over a folder of files. |  |
| Conditional Mode Change… | `—` | While recording an action, add a mode conversion that runs only for the chosen source modes. Duotone is unavailable. |  |
| Contact Sheet II | `—` | Places JPEG and PNG photos from a folder onto new sheets. Choose the grid, page size, and captions. |  |
| Create Droplet… | `—` | Saves an action as a file you can run on images and folders. | [Droplets](actions.md#droplets) |
| Crop And Straighten Photos | `—` | Splits a scan with separated photos and contrasting borders into straightened copies. Use a flat scan or a scan on one plain pixel layer. |  |
| PDF Presentation | `—` | Combines ordered JPEG and PNG files or simple open documents into a multipage PDF. |  |
| Photomerge… | `—` | Aligns overlapping JPEG or PNG photos into a layered panorama. Choose a projection and optionally blend overlaps with masks. |  |
| Picture Package | `—` | Arranges repeated or individually assigned photos into print layouts. | [Picture Package](picture-package.md) |
| Web Photo Gallery | `—` | Writes JPEG thumbnails, larger views, and linked HTML pages into a new folder. Choose the Grid or List style. |  |

## Scripts

**Scripts** run built-in tasks over the open documents or their layers.

| Command | Shortcut | What it does | More |
|---|---|---|---|
| Export Layers to Files… | `—` | Writes each layer to its own file. |  |
| Image Processor | `—` | Saves JPEG, PSD, or TIFF copies of supported folder inputs or plain open documents. Actions can use 90° rotations and supported conditional branches. |  |
| Layer Comps to Files | `—` | Writes each layer comp to its own file. |  |
| Layer Comps to PDF | `—` | Writes the layer comps to a PDF. |  |
| Load Files into Stack… | `—` | Opens several files as one layered document. |  |
| Statistics… | `—` | Combines several images with a statistics stack mode. (Extended edition) |  |

## Not yet available

These commands appear in the menu but are greyed out for now. They are listed here so the menu is not a surprise.

- **File ▸ Open Recent ▸ No Recent Files**
- **File ▸ Check In…**
- **File ▸ Import ▸ WIA Support**
- **File ▸ Export ▸ Render Video…**
- **File ▸ Automate ▸ Merge To HDR Pro…**
- **File ▸ Scripts ▸ Script Events Manager**
- **File ▸ Scripts ▸ Browse…**

<!-- pictura-commands
file.new
file.open
file.browse
file.openAs
file.openAsSmartObject
file.open.recent.no.recent.files
file.close
file.closeAll
file.save
file.saveAs
file.saveCopy
file.exportAs
file.quickExportPng
file.check.in
file.saveForWeb
file.revert
file.place
file.import.variable.data.sets
file.import.wia.support
file.export.data.sets.as.files
file.export.render.video
file.export.zoomify
file.export.paths.to.illustrator
file.automate.batch
file.automate.conditional.mode.change
file.automate.contact.sheet.ii
file.automate.create.droplet
file.automate.crop.and.straighten.photos
file.automate.merge.to.hdr.pro
file.automate.pdf.presentation
file.automate.photomerge
file.automate.picture.package
file.automate.web.photo.gallery
file.scripts.export.layers.to.files
file.scripts.image.processor
file.scripts.layer.comps.to.files
file.scripts.layer.comps.to.pdf
file.scripts.load.files.into.stack
file.scripts.script.events.manager
file.scripts.statistics
file.scripts.browse
file.fileInfo
file.print
file.print.one.copy
file.exit
-->
