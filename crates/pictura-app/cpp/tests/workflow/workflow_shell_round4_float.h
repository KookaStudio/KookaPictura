#pragma once

namespace pictura {

class PicturaMainWindow;

// float_child_overlay (440): the platform-adaptive floating-overlay hosting
// check, kept in its own unit so `workflow_shell_round4.cpp` stays inside the
// file-size cap.
int runShellRound4FloatCheck(PicturaMainWindow& frame);

} // namespace pictura
