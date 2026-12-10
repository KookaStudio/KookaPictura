# Google Fonts

Kooka Pictura can download fonts from [Google Fonts](https://fonts.google.com) and use them right away.
You don't need an account. Every family on Google Fonts is free to use under an open licence.

## Opening the browser

Choose **Type ▸ Browse Google Fonts…**. It works with or without an open document. The window stays
open while you work, so you can install a font and go straight back to your text.

## Finding a family

- Type in the **search** field to find a family by its name or by its designer's name.
- Pick a **category**: Serif, Sans Serif, Display, Handwriting or Monospace.
- Pick a **language** to see only families that cover it, for example Cyrillic, Greek or Arabic.
- Pick a **style**: families with an italic, variable families, or static (non-variable) families.

The filters work together. For example, Serif with Cyrillic lists only serif families that cover
Cyrillic.

Each family's name is drawn in its own font. Kooka Pictura downloads a family's regular font when its
row scrolls into view, and shows the name in the normal interface font until the download finishes.
Previews are not installed, and they don't appear in your font menus.

## Installing a font

1. Click a family in the list.
2. Pick a style, such as **Regular**, **Bold** or **Bold Italic**, from the **Style** list. The line beside
   it shows the designer and the licence.
3. Click **Install**.

The message below the list says when the font is ready. Then choose it like any other font, in the
options bar, the **Character** panel or the character and paragraph style dialogs. See
[Choosing a font and style](text-and-typography.md#choosing-a-font-and-style).

Kooka Pictura downloads only the file that holds the style you chose. Many Google families come as one
**variable font** that holds all their weights. Installing any weight of such a family brings every
weight with it, and each one appears in the style list.

Installed fonts load every time Kooka Pictura starts.

## When a document uses a missing font

If you open a document whose text uses a font you don't have, Kooka Pictura warns you and lists the
missing fonts. If one of them is on Google Fonts, the warning has a **Find in Google Fonts…** button.
Click it to open the browser with that family already found, then install it.

The text keeps its look from the file until you edit it. The document keeps the font's name, so it
uses the installed font the next time you open it.

## Where the fonts are kept

Installed fonts are kept in Kooka Pictura's own folder, not with your system fonts:

```
~/.local/state/kooka-pictura/google-fonts/
```

If `XDG_STATE_HOME` is set, the folder is under that path instead.

- `files/` holds each downloaded font with its licence file next to it, in a folder named after the
  catalogue version it came from.
- `installed.json` lists the installed fonts. For each one it records the licence, where the file came
  from, and a fingerprint (SHA-256) of the file. A font whose file has changed since you installed it
  is not loaded, and installing it again downloads a fresh copy.

Only Kooka Pictura uses these fonts. Other programs on your computer don't see them.

To remove fonts, close Kooka Pictura, then delete the `google-fonts` folder, or remove a font's entry
from `installed.json`. Restart, and those fonts are gone from the font menus. If `installed.json` is
damaged, Kooka Pictura won't install fonts until you fix or delete it, so your other entries aren't lost.

## Good to know

- Each version of Kooka Pictura offers the Google Fonts catalogue as it was when that version was
  built. A family added to Google Fonts later appears after an update.
- The fonts come from Google's public font collection on GitHub. Each keeps its own licence: most use
  the SIL Open Font License, and a few use the Apache License or the Ubuntu Font Licence.
- When Kooka Pictura runs headless, for example in automated tests, it does not download fonts.
- Kooka Pictura has no Adobe Fonts support and uses no Adobe service.
