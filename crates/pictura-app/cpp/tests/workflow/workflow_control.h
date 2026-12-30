#pragma once

namespace pictura {
class PicturaMainWindow;

// Runs the mcp_control checks: starts a ControlServer on a temporary socket,
// round-trips status/list_commands/dispatch_command through a QLocalSocket, and
// asserts the bad_request/unknown_method error paths and the user-only socket.
int runControlChecks(PicturaMainWindow& frame);
} // namespace pictura
