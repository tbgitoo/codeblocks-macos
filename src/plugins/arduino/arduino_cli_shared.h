/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_CLI_SHARED_H
#define ARDUINO_CLI_SHARED_H

#include <wx/string.h>
#include <vector>

struct ArduinoCliResolveResult
{
    bool ok = false;
    wxString exePath;
    wxString error;
};

/// Resolve arduino-cli for upload and Serial Monitor (compiler profile, auto-detect, then PATH).
/// Independent of the active project or global compiler selection.
ArduinoCliResolveResult ResolveConfiguredArduinoCliExecutable();

#if defined(__WXMSW__)
/// Resolve the private Arduino Serial Monitor no-echo helper beside the arduino plugin.
ArduinoCliResolveResult ResolveArduinoMonitorNoEchoHelperExecutable();
#endif

/// Run `arduino-cli board list --format json` and return combined stdout.
bool ExecuteArduinoBoardList(const wxString& cliExePath, wxString& jsonOut, wxString& errorOut);

/// One serial port entry from `arduino-cli board list --format json`.
struct ArduinoBoardListPortEntry
{
    wxString address;
    wxString label;
    /// First matching board human name when `matching_boards` is present.
    wxString boardName;
    int sortRank = 3;
};

/// Collect serial ports from board list JSON (no FQBN filter).
/// Likely Arduino / board-associated ports are sorted before generic serial ports.
bool CollectSerialPortsFromBoardListJson(const wxString& json,
                                         std::vector<ArduinoBoardListPortEntry>& outPorts,
                                         wxString& errorOut);

/// Board/port match for a fixed FQBN (`arduino-cli board list` JSON).
struct ArduinoBoardUploadCandidate
{
    wxString fqbn;
    wxString boardName;
    wxString portAddress;
};

bool CollectBoardUploadCandidatesForFqbn(const wxString& json,
                                         const wxString& fqbn,
                                         std::vector<ArduinoBoardUploadCandidate>& outCandidates,
                                         wxString& errorOut);

#endif // ARDUINO_CLI_SHARED_H