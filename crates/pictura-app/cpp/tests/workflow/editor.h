#pragma once

#include "outcomes.h"
#include "api/layers_api.h"
#include "api/document_bridge.h"
#include "api/history_api.h"
#include "api/layers_bridge.h"
#include "api/selection_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPalette>
#include <QtGui/QPixmap>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>

#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "gpu_probe.h"
#include "icons.h"
#include "image_view.h"
#include "panels/layers_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "preferences_dialog.h"
#include "session.h"
#include "preferences.h"
#include "theme.h"
#include "toolbox.h"

#include "interop.h"
#include "api/view_bridge.h"

namespace workflow {

struct Editor {
    pictura::PicturaMainWindow& frame;
    QString psdPath;
    int anatomyDocIndex = -1;
    pictura::PanelColumn* panelColumnColumn = nullptr;
    pictura::Toolbox* panelMenusToolbox = nullptr;
    pictura::Toolbox* toolsPanelToolbox = nullptr;

    int run();
    int documentEdits();
    int assetsPaintAndFilters();
    int canvasAndLayers();
    int toolsAndLayerPanel();
    int panelColumn();
    int panelDrag();
    int floatingPanels();
    int dropIndicator();
    int workspaceAndControls();
};

// Full pixel-by-pixel equality, shared by the canvas checks.
inline bool samePixels(const QImage& a, const QImage& b) {
    if (a.isNull() || b.isNull() || a.size() != b.size()) {
        return false;
    }
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            if (a.pixel(x, y) != b.pixel(x, y)) {
                return false;
            }
        }
    }
    return true;
}

inline void multicolumnPump(int n) {
    for (int i = 0; i < n; ++i) {
        QCoreApplication::processEvents();
    }
}

} // namespace workflow
