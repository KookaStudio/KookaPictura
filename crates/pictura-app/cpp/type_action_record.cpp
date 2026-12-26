#include "type_action_record.h"

#include "commands.h"
#include "tool_services.h"

#include <QtCore/QDataStream>
#include <QtCore/QIODevice>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonValue>

namespace pictura::type_action {

namespace {

QJsonObject settingToJson(const TypeSetting& s)
{
    QJsonObject o;
    o.insert(QStringLiteral("vertical"), s.vertical);
    o.insert(QStringLiteral("x"), s.x);
    o.insert(QStringLiteral("y"), s.y);
    o.insert(QStringLiteral("xx"), s.xx);
    o.insert(QStringLiteral("xy"), s.xy);
    o.insert(QStringLiteral("yx"), s.yx);
    o.insert(QStringLiteral("yy"), s.yy);
    o.insert(QStringLiteral("boxed"), s.boxed);
    o.insert(QStringLiteral("boxLeft"), s.box_left);
    o.insert(QStringLiteral("boxTop"), s.box_top);
    o.insert(QStringLiteral("boxRight"), s.box_right);
    o.insert(QStringLiteral("boxBottom"), s.box_bottom);
    o.insert(QStringLiteral("pathKind"), s.path_kind);
    o.insert(QStringLiteral("pathClosed"), s.path_closed);
    o.insert(QStringLiteral("pathStart"), s.path_start);
    o.insert(QStringLiteral("pathHasEnd"), s.path_has_end);
    o.insert(QStringLiteral("pathEnd"), s.path_end);
    o.insert(QStringLiteral("pathFlip"), s.path_flip);
    o.insert(QStringLiteral("pathPoints"), s.path_points);
    o.insert(QStringLiteral("warpStyle"), s.warp_style);
    o.insert(QStringLiteral("warpBend"), s.warp_bend);
    o.insert(QStringLiteral("warpH"), s.warp_h);
    o.insert(QStringLiteral("warpV"), s.warp_v);
    o.insert(QStringLiteral("warpVertical"), s.warp_vertical);
    o.insert(QStringLiteral("dynamicShape"), s.dynamic_shape);
    o.insert(QStringLiteral("dynamicPosition"), s.dynamic_position);
    o.insert(QStringLiteral("dynamicReverse"), s.dynamic_reverse);
    o.insert(QStringLiteral("blockWordGap"), s.block_word_gap);
    o.insert(QStringLiteral("blockLineGap"), s.block_line_gap);
    return o;
}

TypeSetting settingFromJson(const QJsonObject& o)
{
    TypeSetting s{};
    s.vertical = o.value(QStringLiteral("vertical")).toBool(false);
    s.x = o.value(QStringLiteral("x")).toDouble(0.0);
    s.y = o.value(QStringLiteral("y")).toDouble(0.0);
    s.xx = o.value(QStringLiteral("xx")).toDouble(1.0);
    s.xy = o.value(QStringLiteral("xy")).toDouble(0.0);
    s.yx = o.value(QStringLiteral("yx")).toDouble(0.0);
    s.yy = o.value(QStringLiteral("yy")).toDouble(1.0);
    s.boxed = o.value(QStringLiteral("boxed")).toBool(false);
    s.box_left = o.value(QStringLiteral("boxLeft")).toDouble(0.0);
    s.box_top = o.value(QStringLiteral("boxTop")).toDouble(0.0);
    s.box_right = o.value(QStringLiteral("boxRight")).toDouble(0.0);
    s.box_bottom = o.value(QStringLiteral("boxBottom")).toDouble(0.0);
    s.path_kind = o.value(QStringLiteral("pathKind")).toInt(0);
    s.path_closed = o.value(QStringLiteral("pathClosed")).toBool(false);
    s.path_start = o.value(QStringLiteral("pathStart")).toDouble(0.0);
    s.path_has_end = o.value(QStringLiteral("pathHasEnd")).toBool(false);
    s.path_end = o.value(QStringLiteral("pathEnd")).toDouble(0.0);
    s.path_flip = o.value(QStringLiteral("pathFlip")).toBool(false);
    s.path_points = o.value(QStringLiteral("pathPoints")).toString();
    s.warp_style = o.value(QStringLiteral("warpStyle")).toString();
    s.warp_bend = o.value(QStringLiteral("warpBend")).toDouble(0.0);
    s.warp_h = o.value(QStringLiteral("warpH")).toDouble(0.0);
    s.warp_v = o.value(QStringLiteral("warpV")).toDouble(0.0);
    s.warp_vertical = o.value(QStringLiteral("warpVertical")).toBool(false);
    s.dynamic_shape = o.value(QStringLiteral("dynamicShape")).toInt(0);
    s.dynamic_position = o.value(QStringLiteral("dynamicPosition")).toInt(0);
    s.dynamic_reverse = o.value(QStringLiteral("dynamicReverse")).toBool(false);
    s.block_word_gap = o.value(QStringLiteral("blockWordGap")).toDouble(0.0);
    s.block_line_gap = o.value(QStringLiteral("blockLineGap")).toDouble(0.0);
    return s;
}

QJsonObject characterToJson(const CharacterSetting& c)
{
    QJsonObject o;
    o.insert(QStringLiteral("fontStyle"), c.font_style);
    o.insert(QStringLiteral("size"), c.size);
    o.insert(QStringLiteral("leadingMode"), c.leading_mode);
    o.insert(QStringLiteral("leadingValue"), c.leading_value);
    o.insert(QStringLiteral("kerningMode"), c.kerning_mode);
    o.insert(QStringLiteral("kerningValue"), c.kerning_value);
    o.insert(QStringLiteral("tracking"), c.tracking);
    o.insert(QStringLiteral("horizontalScale"), c.horizontal_scale);
    o.insert(QStringLiteral("verticalScale"), c.vertical_scale);
    o.insert(QStringLiteral("baselineShift"), c.baseline_shift);
    o.insert(QStringLiteral("tsume"), c.tsume);
    o.insert(QStringLiteral("antiAlias"), c.anti_alias);
    o.insert(QStringLiteral("color"), double(c.color));
    o.insert(QStringLiteral("allCaps"), c.all_caps);
    o.insert(QStringLiteral("smallCaps"), c.small_caps);
    o.insert(QStringLiteral("superscript"), c.superscript);
    o.insert(QStringLiteral("subscript"), c.subscript);
    o.insert(QStringLiteral("underline"), c.underline);
    o.insert(QStringLiteral("strikethrough"), c.strikethrough);
    o.insert(QStringLiteral("fractionalWidths"), c.fractional_widths);
    o.insert(QStringLiteral("fauxBold"), c.faux_bold);
    o.insert(QStringLiteral("fauxItalic"), c.faux_italic);
    o.insert(QStringLiteral("standardLigatures"), c.standard_ligatures);
    o.insert(QStringLiteral("contextualAlternates"), c.contextual_alternates);
    o.insert(QStringLiteral("discretionaryLigatures"), c.discretionary_ligatures);
    o.insert(QStringLiteral("swash"), c.swash);
    o.insert(QStringLiteral("oldstyle"), c.oldstyle);
    o.insert(QStringLiteral("stylisticAlternates"), c.stylistic_alternates);
    o.insert(QStringLiteral("titlingAlternates"), c.titling_alternates);
    o.insert(QStringLiteral("ornaments"), c.ornaments);
    o.insert(QStringLiteral("ordinals"), c.ordinals);
    o.insert(QStringLiteral("fractions"), c.fractions);
    o.insert(QStringLiteral("language"), c.language);
    o.insert(QStringLiteral("verticalRomanAlignment"), c.vertical_roman_alignment);
    return o;
}

CharacterSetting characterFromJson(const QJsonObject& o)
{
    CharacterSetting c = type_api::defaultCharacterSetting();
    c.font_style = o.value(QStringLiteral("fontStyle")).toString(c.font_style);
    c.size = o.value(QStringLiteral("size")).toDouble(c.size);
    c.leading_mode = o.value(QStringLiteral("leadingMode")).toInt(c.leading_mode);
    c.leading_value = o.value(QStringLiteral("leadingValue")).toDouble(c.leading_value);
    c.kerning_mode = o.value(QStringLiteral("kerningMode")).toInt(c.kerning_mode);
    c.kerning_value = o.value(QStringLiteral("kerningValue")).toInt(c.kerning_value);
    c.tracking = o.value(QStringLiteral("tracking")).toDouble(c.tracking);
    c.horizontal_scale = o.value(QStringLiteral("horizontalScale")).toDouble(c.horizontal_scale);
    c.vertical_scale = o.value(QStringLiteral("verticalScale")).toDouble(c.vertical_scale);
    c.baseline_shift = o.value(QStringLiteral("baselineShift")).toDouble(c.baseline_shift);
    c.tsume = o.value(QStringLiteral("tsume")).toDouble(c.tsume);
    c.anti_alias = o.value(QStringLiteral("antiAlias")).toInt(c.anti_alias);
    c.color = quint32(o.value(QStringLiteral("color")).toDouble(double(c.color)));
    c.all_caps = o.value(QStringLiteral("allCaps")).toBool(c.all_caps);
    c.small_caps = o.value(QStringLiteral("smallCaps")).toBool(c.small_caps);
    c.superscript = o.value(QStringLiteral("superscript")).toBool(c.superscript);
    c.subscript = o.value(QStringLiteral("subscript")).toBool(c.subscript);
    c.underline = o.value(QStringLiteral("underline")).toBool(c.underline);
    c.strikethrough = o.value(QStringLiteral("strikethrough")).toBool(c.strikethrough);
    c.fractional_widths = o.value(QStringLiteral("fractionalWidths")).toBool(c.fractional_widths);
    c.faux_bold = o.value(QStringLiteral("fauxBold")).toBool(c.faux_bold);
    c.faux_italic = o.value(QStringLiteral("fauxItalic")).toBool(c.faux_italic);
    c.standard_ligatures =
        o.value(QStringLiteral("standardLigatures")).toBool(c.standard_ligatures);
    c.contextual_alternates =
        o.value(QStringLiteral("contextualAlternates")).toBool(c.contextual_alternates);
    c.discretionary_ligatures =
        o.value(QStringLiteral("discretionaryLigatures")).toBool(c.discretionary_ligatures);
    c.swash = o.value(QStringLiteral("swash")).toBool(c.swash);
    c.oldstyle = o.value(QStringLiteral("oldstyle")).toBool(c.oldstyle);
    c.stylistic_alternates =
        o.value(QStringLiteral("stylisticAlternates")).toBool(c.stylistic_alternates);
    c.titling_alternates =
        o.value(QStringLiteral("titlingAlternates")).toBool(c.titling_alternates);
    c.ornaments = o.value(QStringLiteral("ornaments")).toBool(c.ornaments);
    c.ordinals = o.value(QStringLiteral("ordinals")).toBool(c.ordinals);
    c.fractions = o.value(QStringLiteral("fractions")).toBool(c.fractions);
    c.language = o.value(QStringLiteral("language")).toString(c.language);
    c.vertical_roman_alignment = o.value(QStringLiteral("verticalRomanAlignment"))
                                     .toBool(c.vertical_roman_alignment);
    return c;
}

QJsonObject paragraphToJson(const ParagraphSetting& p)
{
    QJsonObject o;
    o.insert(QStringLiteral("justify"), p.justify);
    o.insert(QStringLiteral("wordSpacingMin"), p.word_spacing_min);
    o.insert(QStringLiteral("wordSpacingDesired"), p.word_spacing_desired);
    o.insert(QStringLiteral("wordSpacingMax"), p.word_spacing_max);
    o.insert(QStringLiteral("letterSpacingMin"), p.letter_spacing_min);
    o.insert(QStringLiteral("letterSpacingDesired"), p.letter_spacing_desired);
    o.insert(QStringLiteral("letterSpacingMax"), p.letter_spacing_max);
    o.insert(QStringLiteral("glyphSpacingMin"), p.glyph_spacing_min);
    o.insert(QStringLiteral("glyphSpacingDesired"), p.glyph_spacing_desired);
    o.insert(QStringLiteral("glyphSpacingMax"), p.glyph_spacing_max);
    o.insert(QStringLiteral("startIndent"), p.start_indent);
    o.insert(QStringLiteral("endIndent"), p.end_indent);
    o.insert(QStringLiteral("firstLineIndent"), p.first_line_indent);
    o.insert(QStringLiteral("spaceBefore"), p.space_before);
    o.insert(QStringLiteral("spaceAfter"), p.space_after);
    o.insert(QStringLiteral("hanging"), p.hanging);
    o.insert(QStringLiteral("hyphenate"), p.hyphenate);
    o.insert(QStringLiteral("direction"), p.direction);
    o.insert(QStringLiteral("composer"), p.composer);
    o.insert(QStringLiteral("autoLeading"), p.auto_leading);
    o.insert(QStringLiteral("hyphenateWordSize"), p.hyphenate_word_size);
    o.insert(QStringLiteral("hyphenatePre"), p.hyphenate_pre);
    o.insert(QStringLiteral("hyphenatePost"), p.hyphenate_post);
    o.insert(QStringLiteral("hyphenLimit"), p.hyphen_limit);
    o.insert(QStringLiteral("hyphenationZone"), p.hyphenation_zone);
    o.insert(QStringLiteral("hyphenateCaps"), p.hyphenate_caps);
    return o;
}

ParagraphSetting paragraphFromJson(const QJsonObject& o)
{
    ParagraphSetting p = type_api::defaultParagraphSetting();
    p.justify = o.value(QStringLiteral("justify")).toInt(p.justify);
    p.word_spacing_min =
        o.value(QStringLiteral("wordSpacingMin")).toDouble(p.word_spacing_min);
    p.word_spacing_desired =
        o.value(QStringLiteral("wordSpacingDesired")).toDouble(p.word_spacing_desired);
    p.word_spacing_max =
        o.value(QStringLiteral("wordSpacingMax")).toDouble(p.word_spacing_max);
    p.letter_spacing_min =
        o.value(QStringLiteral("letterSpacingMin")).toDouble(p.letter_spacing_min);
    p.letter_spacing_desired =
        o.value(QStringLiteral("letterSpacingDesired")).toDouble(p.letter_spacing_desired);
    p.letter_spacing_max =
        o.value(QStringLiteral("letterSpacingMax")).toDouble(p.letter_spacing_max);
    p.glyph_spacing_min =
        o.value(QStringLiteral("glyphSpacingMin")).toDouble(p.glyph_spacing_min);
    p.glyph_spacing_desired =
        o.value(QStringLiteral("glyphSpacingDesired")).toDouble(p.glyph_spacing_desired);
    p.glyph_spacing_max =
        o.value(QStringLiteral("glyphSpacingMax")).toDouble(p.glyph_spacing_max);
    p.start_indent = o.value(QStringLiteral("startIndent")).toDouble(p.start_indent);
    p.end_indent = o.value(QStringLiteral("endIndent")).toDouble(p.end_indent);
    p.first_line_indent =
        o.value(QStringLiteral("firstLineIndent")).toDouble(p.first_line_indent);
    p.space_before = o.value(QStringLiteral("spaceBefore")).toDouble(p.space_before);
    p.space_after = o.value(QStringLiteral("spaceAfter")).toDouble(p.space_after);
    p.hanging = o.value(QStringLiteral("hanging")).toBool(p.hanging);
    p.hyphenate = o.value(QStringLiteral("hyphenate")).toBool(p.hyphenate);
    p.direction = o.value(QStringLiteral("direction")).toInt(p.direction);
    p.composer = o.value(QStringLiteral("composer")).toInt(p.composer);
    p.auto_leading = o.value(QStringLiteral("autoLeading")).toDouble(p.auto_leading);
    p.hyphenate_word_size =
        o.value(QStringLiteral("hyphenateWordSize")).toInt(p.hyphenate_word_size);
    p.hyphenate_pre = o.value(QStringLiteral("hyphenatePre")).toInt(p.hyphenate_pre);
    p.hyphenate_post = o.value(QStringLiteral("hyphenatePost")).toInt(p.hyphenate_post);
    p.hyphen_limit = o.value(QStringLiteral("hyphenLimit")).toInt(p.hyphen_limit);
    p.hyphenation_zone =
        o.value(QStringLiteral("hyphenationZone")).toDouble(p.hyphenation_zone);
    p.hyphenate_caps = o.value(QStringLiteral("hyphenateCaps")).toBool(p.hyphenate_caps);
    return p;
}

QJsonObject specToJson(const type_api::TypeSpec& spec)
{
    QJsonObject o;
    o.insert(QStringLiteral("text"), spec.text);
    o.insert(QStringLiteral("font"), spec.font);
    o.insert(QStringLiteral("setting"), settingToJson(spec.setting));
    o.insert(QStringLiteral("character"), characterToJson(spec.character));
    o.insert(QStringLiteral("paragraph"), paragraphToJson(spec.paragraph));
    if (!spec.setting.runs.empty()) {
        QJsonArray runs;
        for (const TypeRun& run : spec.setting.runs) {
            runs.append(QJsonObject{{QStringLiteral("length"), run.length},
                                    {QStringLiteral("font"), run.font},
                                    {QStringLiteral("character"), characterToJson(run.character)}});
        }
        o.insert(QStringLiteral("runs"), runs);
    }
    return o;
}

} // namespace

QJsonObject specParams(const type_api::TypeSpec& spec, const QJsonObject& extra)
{
    QJsonObject params = extra;
    if (!spec.text.isEmpty()) {
        params.insert(QStringLiteral("text"), spec.text);
    }
    params.insert(QStringLiteral("spec"),
                  QString::fromUtf8(QJsonDocument(specToJson(spec)).toJson(QJsonDocument::Compact)));
    return params;
}

bool specFromParams(const QJsonObject& params, type_api::TypeSpec& spec)
{
    const QString encoded = params.value(QStringLiteral("spec")).toString();
    if (encoded.isEmpty()) {
        return false;
    }
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(encoded.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return false;
    }
    const QJsonObject o = document.object();
    spec.text = o.value(QStringLiteral("text")).toString();
    spec.font = o.value(QStringLiteral("font")).toString();
    spec.setting = settingFromJson(o.value(QStringLiteral("setting")).toObject());
    spec.character = characterFromJson(o.value(QStringLiteral("character")).toObject());
    spec.paragraph = paragraphFromJson(o.value(QStringLiteral("paragraph")).toObject());
    for (const QJsonValue& value : o.value(QStringLiteral("runs")).toArray()) {
        const QJsonObject run = value.toObject();
        spec.setting.runs.push_back(
            TypeRun{run.value(QStringLiteral("length")).toInt(),
                    run.value(QStringLiteral("font")).toString(),
                    characterFromJson(run.value(QStringLiteral("character")).toObject())});
    }
    return true;
}

QJsonObject warpParams(const type_api::WarpSetting& warp)
{
    QJsonObject o;
    o.insert(QStringLiteral("style"), warp.style);
    o.insert(QStringLiteral("bend"), warp.bend);
    o.insert(QStringLiteral("horizontal"), warp.horizontal);
    o.insert(QStringLiteral("vertical"), warp.vertical);
    o.insert(QStringLiteral("verticalOrientation"), warp.verticalOrientation);
    return o;
}

type_api::WarpSetting warpFromParams(const QJsonObject& params)
{
    type_api::WarpSetting warp;
    warp.style = params.value(QStringLiteral("style")).toString();
    warp.bend = params.value(QStringLiteral("bend")).toDouble(0.0);
    warp.horizontal = params.value(QStringLiteral("horizontal")).toDouble(0.0);
    warp.vertical = params.value(QStringLiteral("vertical")).toDouble(0.0);
    warp.verticalOrientation =
        params.value(QStringLiteral("verticalOrientation")).toBool(false);
    return warp;
}

QJsonObject dynamicParams(const type_api::DynamicSetting& dynamic)
{
    QJsonObject o;
    o.insert(QStringLiteral("shape"), int(dynamic.shape));
    o.insert(QStringLiteral("position"), int(dynamic.position));
    o.insert(QStringLiteral("reverse"), dynamic.reverse);
    o.insert(QStringLiteral("wordGap"), dynamic.wordGap);
    o.insert(QStringLiteral("lineGap"), dynamic.lineGap);
    return o;
}

type_api::DynamicSetting dynamicFromParams(const QJsonObject& params)
{
    type_api::DynamicSetting dynamic;
    dynamic.shape =
        type_api::DynamicShape(params.value(QStringLiteral("shape")).toInt(0));
    dynamic.position =
        type_api::DynamicPosition(params.value(QStringLiteral("position")).toInt(0));
    dynamic.reverse = params.value(QStringLiteral("reverse")).toBool(false);
    dynamic.wordGap = params.value(QStringLiteral("wordGap")).toDouble(25.0);
    dynamic.lineGap = params.value(QStringLiteral("lineGap")).toDouble(0.0);
    return dynamic;
}

QString encodeDefaults(const type_api::TypeSpec& spec)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    const auto& c = spec.character;
    const auto& p = spec.paragraph;
    out << qint32(1) << spec.font << c.font_style << c.size << qint32(c.leading_mode)
        << c.leading_value << qint32(c.kerning_mode) << qint32(c.kerning_value) << c.tracking
        << c.horizontal_scale << c.vertical_scale << c.baseline_shift << c.tsume
        << qint32(c.anti_alias) << quint32(c.color) << c.all_caps << c.small_caps
        << c.superscript << c.subscript << c.underline << c.strikethrough
        << c.fractional_widths << c.faux_bold << c.faux_italic << c.standard_ligatures
        << c.contextual_alternates << c.discretionary_ligatures << c.swash << c.oldstyle
        << c.stylistic_alternates << c.titling_alternates << c.ornaments << c.ordinals
        << c.fractions << c.language << c.vertical_roman_alignment;
    out << qint32(p.justify) << p.word_spacing_min << p.word_spacing_desired
        << p.word_spacing_max << p.letter_spacing_min << p.letter_spacing_desired
        << p.letter_spacing_max << p.glyph_spacing_min << p.glyph_spacing_desired
        << p.glyph_spacing_max << p.start_indent << p.end_indent << p.first_line_indent
        << p.space_before << p.space_after << p.hanging << p.hyphenate << qint32(p.direction)
        << qint32(p.composer) << p.auto_leading << qint32(p.hyphenate_word_size)
        << qint32(p.hyphenate_pre) << qint32(p.hyphenate_post) << qint32(p.hyphen_limit)
        << p.hyphenation_zone << p.hyphenate_caps;
    return QString::fromLatin1(bytes.toBase64());
}

bool decodeDefaults(const QString& encoded, QString& font, CharacterSetting& character,
                    ParagraphSetting& paragraph)
{
    QByteArray bytes = QByteArray::fromBase64(encoded.toLatin1());
    QDataStream in(&bytes, QIODevice::ReadOnly);
    qint32 version = 0;
    in >> version;
    if (version != 1) {
        return false;
    }
    QString decodedFont;
    CharacterSetting decodedCharacter = type_api::defaultCharacterSetting();
    ParagraphSetting decodedParagraph = type_api::defaultParagraphSetting();
    qint32 leadingMode = 0;
    qint32 kerningMode = 0;
    qint32 kerningValue = 0;
    qint32 antiAlias = 0;
    quint32 color = 0;
    qint32 justify = 0;
    qint32 direction = 0;
    qint32 composer = 0;
    qint32 hyphenWordSize = 0;
    qint32 hyphenPre = 0;
    qint32 hyphenPost = 0;
    qint32 hyphenLimit = 0;
    in >> decodedFont >> decodedCharacter.font_style >> decodedCharacter.size >> leadingMode
        >> decodedCharacter.leading_value >> kerningMode >> kerningValue
        >> decodedCharacter.tracking >> decodedCharacter.horizontal_scale
        >> decodedCharacter.vertical_scale >> decodedCharacter.baseline_shift
        >> decodedCharacter.tsume >> antiAlias >> color >> decodedCharacter.all_caps
        >> decodedCharacter.small_caps >> decodedCharacter.superscript
        >> decodedCharacter.subscript >> decodedCharacter.underline
        >> decodedCharacter.strikethrough >> decodedCharacter.fractional_widths
        >> decodedCharacter.faux_bold >> decodedCharacter.faux_italic
        >> decodedCharacter.standard_ligatures >> decodedCharacter.contextual_alternates
        >> decodedCharacter.discretionary_ligatures >> decodedCharacter.swash
        >> decodedCharacter.oldstyle >> decodedCharacter.stylistic_alternates
        >> decodedCharacter.titling_alternates >> decodedCharacter.ornaments
        >> decodedCharacter.ordinals >> decodedCharacter.fractions >> decodedCharacter.language
        >> decodedCharacter.vertical_roman_alignment;
    in >> justify >> decodedParagraph.word_spacing_min >> decodedParagraph.word_spacing_desired
        >> decodedParagraph.word_spacing_max >> decodedParagraph.letter_spacing_min
        >> decodedParagraph.letter_spacing_desired >> decodedParagraph.letter_spacing_max
        >> decodedParagraph.glyph_spacing_min >> decodedParagraph.glyph_spacing_desired
        >> decodedParagraph.glyph_spacing_max >> decodedParagraph.start_indent
        >> decodedParagraph.end_indent >> decodedParagraph.first_line_indent
        >> decodedParagraph.space_before >> decodedParagraph.space_after
        >> decodedParagraph.hanging >> decodedParagraph.hyphenate >> direction >> composer
        >> decodedParagraph.auto_leading >> hyphenWordSize >> hyphenPre >> hyphenPost
        >> hyphenLimit >> decodedParagraph.hyphenation_zone >> decodedParagraph.hyphenate_caps;
    if (in.status() != QDataStream::Ok) {
        return false;
    }
    decodedCharacter.leading_mode = leadingMode;
    decodedCharacter.kerning_mode = kerningMode;
    decodedCharacter.kerning_value = kerningValue;
    decodedCharacter.anti_alias = antiAlias;
    decodedCharacter.color = color;
    decodedParagraph.justify = justify;
    decodedParagraph.direction = direction;
    decodedParagraph.composer = composer;
    decodedParagraph.hyphenate_word_size = hyphenWordSize;
    decodedParagraph.hyphenate_pre = hyphenPre;
    decodedParagraph.hyphenate_post = hyphenPost;
    decodedParagraph.hyphen_limit = hyphenLimit;
    font = decodedFont;
    character = decodedCharacter;
    paragraph = decodedParagraph;
    return true;
}

void recordSpec(CommandRegistry* registry, const char* id, const type_api::TypeSpec& spec,
                const QJsonObject& extra)
{
    if (registry) {
        registry->recordCommand(QString::fromLatin1(id), CommandParams{specParams(spec, extra)});
    }
}

void recordSpec(ToolServices& services, const char* id, const type_api::TypeSpec& spec,
                const QJsonObject& extra)
{
    services.recordActionCommand(QString::fromLatin1(id), specParams(spec, extra));
}

bool updateLayer(CommandRegistry* registry, PictureView& view, const QString& path,
                 const type_api::TypeSpec& spec)
{
    if (!type_api::updateLayer(view, path, spec)) {
        return false;
    }
    recordSpec(registry, "type.edit.layer", spec);
    return true;
}

bool updateLayer(ToolServices& services, PictureView& view, const QString& path,
                 const type_api::TypeSpec& spec)
{
    if (!type_api::updateLayer(view, path, spec)) {
        return false;
    }
    recordSpec(services, "type.edit.layer", spec);
    return true;
}

} // namespace pictura::type_action
