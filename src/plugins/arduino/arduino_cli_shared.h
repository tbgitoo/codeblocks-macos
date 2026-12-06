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

/// Resolve the configured arduino-cli executable (arduino-cli compiler profile).
ArduinoCliResolveResult ResolveConfiguredArduinoCliExecutable();

/// Run `arduino-cli board list --format json` and return combined stdout.
bool ExecuteArduinoBoardList(const wxString& cliExePath, wxString& jsonOut, wxString& errorOut);

/// Collect unique serial port addresses from board list JSON (no FQBN filter).
bool CollectSerialPortAddressesFromBoardListJson(const wxString& json,
                                                 std::vector<wxString>& outPorts,
                                                 wxString& errorOut);

#endif // ARDUINO_CLI_SHARED_H