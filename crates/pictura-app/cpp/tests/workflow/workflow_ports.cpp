#include "workflow_ports.h"

#include "workflow_annotations.h"
#include "workflow_click_deselect.h"
#include "workflow_crop_group.h"
#include "workflow_crop_tool.h"
#include "workflow_erasers.h"
#include "workflow_healing.h"
#include "workflow_magnetic_lasso.h"
#include "workflow_paint_tools.h"
#include "workflow_recent_files.h"

#include <initializer_list>

int pictura::runPortChecks(pictura::PicturaMainWindow& frame)
{
    for (const auto run : {runCropToolChecks, runRecentFilesChecks, runCropGroupChecks,
                           runClickDeselectChecks, runMagneticLassoChecks,
                           runAnnotationChecks, runHealingChecks, runPatchChecks,
                           runContentAwareMoveChecks, runRedEyeChecks,
                           runColorReplacementChecks, runMixerBrushChecks, runCloneStampChecks,
                           runPatternStampChecks, runHistoryBrushChecks, runBrushPanelChecks,
                           runCloneSourcePanelChecks, runEraserChecks,
                           runArtHistoryBrushChecks, runBrushPresetPickerChecks,
                           runBackgroundEraserChecks, runMagicEraserChecks}) {
        if (const int code = run(frame); code != 0) {
            return code;
        }
    }
    return 0;
}
