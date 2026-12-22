#pragma once

class QFontComboBox;
class QString;

namespace pictura {

// Whether `family` resolves to a color face: one carrying COLR, CBDT, sbix, or
// SVG glyphs. Emoji faces are color faces, and so are Latin color fonts.
bool isColorFont(const QString& family);

// List `combo`'s families as CS6 does: each name in the UI font, then a short
// sample in the face. A thin or dotted face would make its own name faint.
// Color faces get no sample: previewing one costs ~400 ms per repaint and draws
// garbage, so a list scrolled near one stays blank for seconds.
void useFastFontPreviews(QFontComboBox* combo);

// Type > Font Preview Size: 0 None, 1 Small, 2 Medium, 3 Large, 4 Extra
// Large, 5 Huge. Process-wide; the next popup repaint uses the new size.
int fontPreviewSize();
void setFontPreviewSize(int size);

// Type > Show Font Names In English. When on, font lists paint the English
// family name from the face's `name` table while keeping the original family
// for font resolution.
void setShowFontNamesInEnglish(bool on);
bool showFontNamesInEnglish();
QString englishFamilyName(const QString& family);

} // namespace pictura
