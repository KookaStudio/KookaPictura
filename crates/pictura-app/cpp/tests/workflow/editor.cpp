#include "editor.h"

int workflow::Editor::run()
{
    if (documentEdits()) return 1;
    if (assetsPaintAndFilters()) return 1;
    if (canvasAndLayers()) return 1;
    if (toolsAndLayerPanel()) return 1;
    if (panelColumn()) return 1;
    if (panelDrag()) return 1;
    if (floatingPanels()) return 1;
    if (dropIndicator()) return 1;
    return workspaceAndControls();
}
