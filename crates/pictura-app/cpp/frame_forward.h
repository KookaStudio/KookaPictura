#pragma once

#include <QtCore/QString>

#include <cstdint>

class QDialog;
class QDockWidget;
class QFrame;
class QLabel;
class QProgressBar;
class QListWidget;
class QMenu;
class QMimeData;
class QResizeEvent;
class QShortcut;
class QShowEvent;
class QSplitter;
class QStackedWidget;
class QStatusBar;
class QSlider;
class QActionGroup;
class QTabWidget;
class QTemporaryDir;
class QTimer;
class QToolButton;
class QUrl;
class QWidget;
namespace pictura {
// The clipboard bridge's shared enum (clipboard.rs), declared opaquely here.
enum class DropPlacement : std::uint8_t;
class ActionsEngineBridge;
class ActionsPanel;
class BatchHost;
class CommandRegistry;
class ColorPanel;
class ChannelsPanel;
class ColorState;
class CanvasScrollBars;
class DebugToolsetPanel;
class DesignSystemDialog;
class DocumentFloatWindow;
class DocumentTileHost;
class DocumentTilePane;
class FileDropRouter;
class FilesPanel;
class LoadingCard;
class HistogramPanel;
class HistoryPanel;
class BrushPanel;
class CloneSourcePanel;
class CharacterPanel;
class ParagraphPanel;
class GlyphsPanel;
class ParagraphStylesPanel;
class CharacterStylesPanel;
class BrushTipPreview;
class ImageView;
class ImportSaveCoordinator;
class InfoPanel;
class LayersPanel;
class MenuRegistrar;
class MenuSetController;
class ShortcutSetController;
class NavigatorPanel;
class NotesPanel;
class NumericField;
class ColorRangeDialog;
class ReplaceColorDialog;
class PathsPanel;
class OptionsBar;
class PanelHost;
class IndexedColorDialog;
class PlaceholderPanel;
class AdjustmentsPanel;
class PreferencesDialog;
class PluginHost;
class PropertiesPanel;
class ScriptHost;
class SearchBar;
struct SearchEntry;
class SystemInfoDialog;
class SwatchesPanel;
class Toolbox;
class QuickCompareUi;
class ToolHintBar;
struct FilterCommandSpec;
struct SessionState;

struct ColorSettingsProfileState {
    int grayPolicy = 0;
    QString workingCmyk = QStringLiteral("builtin:coated-cmyk");
    QString workingGray = QStringLiteral("builtin:gray-gamma-2.2");
    QString workingSpot = QStringLiteral("builtin:dot-gain-20");
};
}
