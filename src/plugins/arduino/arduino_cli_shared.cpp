/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "arduino_cli_shared.h"

#include "compiler.h"
#include "compilerfactory.h"
#include "configmanager.h"
#include "manager.h"
#include "macrosmanager.h"

#include <algorithm>
#include <wx/filefn.h>
#include <wx/process.h>
#include <wx/utils.h>

namespace
{
    static wxString JsonExtractQuotedStringValue(const wxString& jsonObject, const wxString& key)
    {
        const wxString needle = "\"" + key + "\"";
        const int keyAt = jsonObject.Find(needle);
        if (keyAt == -1)
            return wxEmptyString;

        const wxString afterKey = jsonObject.Mid(keyAt + needle.Length());
        const int colonRel = afterKey.Find(':');
        if (colonRel == -1)
            return wxEmptyString;

        const wxString afterColon = afterKey.Mid(colonRel + 1);
        const int firstQuoteRel = afterColon.Find('"');
        if (firstQuoteRel == -1)
            return wxEmptyString;

        const wxString afterFirstQuote = afterColon.Mid(firstQuoteRel + 1);
        const int secondQuoteRel = afterFirstQuote.Find('"');
        if (secondQuoteRel == -1)
            return wxEmptyString;

        return afterFirstQuote.Mid(0, secondQuoteRel);
    }

    static wxString JsonExtractObjectAt(const wxString& text, size_t startBraceIndex)
    {
        if (startBraceIndex >= text.Length())
            return wxEmptyString;
        if (text[startBraceIndex] != '{')
            return wxEmptyString;

        int depth = 0;
        bool inString = false;
        bool escaped = false;

        for (size_t i = startBraceIndex; i < text.Length(); ++i)
        {
            const wxChar ch = text[i];

            if (inString)
            {
                if (escaped)
                {
                    escaped = false;
                    continue;
                }
                if (ch == '\\')
                {
                    escaped = true;
                    continue;
                }
                if (ch == '"')
                    inString = false;
                continue;
            }

            if (ch == '"')
            {
                inString = true;
                continue;
            }

            if (ch == '{')
                ++depth;
            else if (ch == '}')
            {
                --depth;
                if (depth == 0)
                    return text.Mid(startBraceIndex, i - startBraceIndex + 1);
            }
        }

        return wxEmptyString;
    }

    static wxString JsonExtractArrayAt(const wxString& text, size_t startBracketIndex)
    {
        if (startBracketIndex >= text.Length())
            return wxEmptyString;
        if (text[startBracketIndex] != '[')
            return wxEmptyString;

        int depth = 0;
        bool inString = false;
        bool escaped = false;

        for (size_t i = startBracketIndex; i < text.Length(); ++i)
        {
            const wxChar ch = text[i];

            if (inString)
            {
                if (escaped)
                {
                    escaped = false;
                    continue;
                }
                if (ch == '\\')
                {
                    escaped = true;
                    continue;
                }
                if (ch == '"')
                    inString = false;
                continue;
            }

            if (ch == '"')
            {
                inString = true;
                continue;
            }

            if (ch == '[')
                ++depth;
            else if (ch == ']')
            {
                --depth;
                if (depth == 0)
                    return text.Mid(startBracketIndex, i - startBracketIndex + 1);
            }
        }

        return wxEmptyString;
    }

    static bool TryResolveArduinoCliFromCompiler(Compiler* compiler, ArduinoCliResolveResult& out)
    {
        out.ok = false;
        out.exePath.clear();
        out.error.clear();

        if (!compiler)
            return false;

        const wxString programC = compiler->GetPrograms().C;
        if (programC.IsEmpty())
            return false;

        const wxString masterPath = compiler->GetMasterPath();
        if (masterPath.IsEmpty())
            return false;

        MacrosManager* macros = Manager::Get()->GetMacrosManager();
        if (!macros)
            return false;

        auto tryCandidate = [&](const wxString& path) -> bool
        {
            if (path.IsEmpty() || !wxFileExists(path))
                return false;
            out.ok = true;
            out.exePath = path;
            return true;
        };

        wxString candidate;

        candidate = masterPath + _T("/bin/") + programC;
        macros->ReplaceMacros(candidate);
        if (tryCandidate(candidate))
            return true;

        candidate = masterPath + _T("/") + programC;
        macros->ReplaceMacros(candidate);
        if (tryCandidate(candidate))
            return true;

#if defined(__WXMSW__)
        if (!programC.Lower().EndsWith(wxT(".exe")))
        {
            candidate = masterPath + _T("/bin/") + programC + wxT(".exe");
            macros->ReplaceMacros(candidate);
            if (tryCandidate(candidate))
                return true;

            candidate = masterPath + _T("/") + programC + wxT(".exe");
            macros->ReplaceMacros(candidate);
            if (tryCandidate(candidate))
                return true;
        }
#endif

        const wxArrayString& extraPaths = compiler->GetExtraPaths();
        for (size_t i = 0; i < extraPaths.GetCount(); ++i)
        {
            candidate = extraPaths[i] + _T("/") + programC;
            macros->ReplaceMacros(candidate);
            if (tryCandidate(candidate))
                return true;
#if defined(__WXMSW__)
            if (!programC.Lower().EndsWith(wxT(".exe")))
            {
                candidate = extraPaths[i] + _T("/") + programC + wxT(".exe");
                macros->ReplaceMacros(candidate);
                if (tryCandidate(candidate))
                    return true;
            }
#endif
        }

        return false;
    }

    static wxString FindArduinoCliOnPath()
    {
        wxString pathEnv;
        if (!wxGetEnv(wxT("PATH"), &pathEnv))
            pathEnv.clear();

#if defined(__WXMSW__)
        const wxChar* names[] = { wxT("arduino-cli.exe"), wxT("arduino-cli"), nullptr };
#else
        const wxChar* names[] = { wxT("arduino-cli"), nullptr };
#endif
        for (int n = 0; names[n]; ++n)
        {
            wxString full;
            if (!pathEnv.IsEmpty() && wxFindFileInPath(&full, pathEnv, names[n]) && wxFileExists(full))
                return full;
        }

#if !defined(__WXMSW__)
        static const wxChar* kExtraBins[] = {
            wxT("/opt/homebrew/bin/arduino-cli"),
            wxT("/usr/local/bin/arduino-cli"),
            nullptr
        };
        for (int i = 0; kExtraBins[i]; ++i)
        {
            if (wxFileExists(kExtraBins[i]))
                return kExtraBins[i];
        }
#endif
        return wxEmptyString;
    }
} // namespace

ArduinoCliResolveResult ResolveConfiguredArduinoCliExecutable()
{
    ArduinoCliResolveResult out;

    Compiler* compiler = CompilerFactory::GetCompiler(_T("arduino-cli"));
    if (compiler && TryResolveArduinoCliFromCompiler(compiler, out))
        return out;

    if (compiler)
    {
        const wxString backupMaster = compiler->GetMasterPath();
        const AutoDetectResult detect = compiler->AutoDetectInstallationDir();
        if (detect == adrDetected && TryResolveArduinoCliFromCompiler(compiler, out))
            return out;

        if (!backupMaster.IsEmpty())
            compiler->SetMasterPath(backupMaster);
        else if (detect != adrDetected)
            compiler->SetMasterPath(wxEmptyString);
    }

    const wxString pathExe = FindArduinoCliOnPath();
    if (!pathExe.IsEmpty())
    {
        out.ok = true;
        out.exePath = pathExe;
        return out;
    }

    if (!compiler)
    {
        out.error = _("Arduino CLI was not found. Install arduino-cli (or add it to PATH) and ensure the CompilerGCC plugin is loaded.");
        return out;
    }

    if (compiler->GetMasterPath().IsEmpty())
    {
        out.error = _("Arduino CLI master path is not configured. Open Settings → Compiler → Arduino CLI and run Auto-detect, or install arduino-cli on PATH.");
        return out;
    }

    out.error = _("Configured Arduino CLI executable was not found.");
    return out;
}

#if defined(__WXMSW__)
ArduinoCliResolveResult ResolveArduinoMonitorNoEchoHelperExecutable()
{
    ArduinoCliResolveResult out;
    static const wxString kHelperFile = wxT("arduino_monitor_noecho_helper.exe");
    const wxString pluginsDir = ConfigManager::GetPluginsFolder(true);
    if (pluginsDir.IsEmpty())
    {
        out.error = _("Arduino Serial Monitor helper: plugins folder is unavailable.");
        return out;
    }

    wxArrayString candidates;
    candidates.Add(pluginsDir + wxFILE_SEP_PATH + wxT("arduino") + wxFILE_SEP_PATH + kHelperFile);
    candidates.Add(pluginsDir + wxFILE_SEP_PATH + kHelperFile);

    for (size_t i = 0; i < candidates.GetCount(); ++i)
    {
        const wxString& path = candidates[i];
        if (path.IsEmpty() || !wxFileExists(path))
            continue;
        wxFileName fn(path);
        if (!fn.IsAbsolute())
            continue;
        out.ok = true;
        out.exePath = fn.GetFullPath();
        return out;
    }

    out.error = _("Arduino Serial Monitor helper (arduino_monitor_noecho_helper.exe) was not found in the plugins folder.");
    return out;
}
#endif // __WXMSW__

bool ExecuteArduinoBoardList(const wxString& cliExePath, wxString& jsonOut, wxString& errorOut)
{
    jsonOut.clear();
    errorOut.clear();

    const wxString cmd = "\"" + cliExePath + "\" board list --format json";

    wxArrayString output;
    wxArrayString errors;
    const int flags = wxEXEC_SYNC | wxEXEC_NOEVENTS;

    (void)wxExecute(cmd, output, errors, flags);

    wxString combined;
    for (size_t i = 0; i < output.GetCount(); ++i)
    {
        combined += output[i];
        combined += "\n";
    }

    if (combined.IsEmpty())
    {
        if (!errors.IsEmpty())
        {
            wxString combinedErr;
            for (size_t i = 0; i < errors.GetCount(); ++i)
            {
                combinedErr += errors[i];
                combinedErr += "\n";
            }
            errorOut = _("arduino-cli board list returned no output. ") + combinedErr;
        }
        else
            errorOut = _("arduino-cli board list returned no output.");
        return false;
    }

    jsonOut = combined;
    return true;
}

namespace
{
    static wxString ExtractFirstMatchingBoardName(const wxString& detectedPortObject)
    {
        const wxString mbKey = "\"matching_boards\"";
        const int mbAt = detectedPortObject.Find(mbKey);
        if (mbAt == -1)
            return wxEmptyString;

        wxString mbRest = detectedPortObject.Mid(mbAt + mbKey.Length());
        const int mbColonAt = mbRest.Find(":");
        if (mbColonAt == -1)
            return wxEmptyString;

        mbRest = mbRest.Mid(mbColonAt + 1);
        const int mbBracketRel = mbRest.Find("[");
        if (mbBracketRel == -1)
            return wxEmptyString;

        const size_t mbArrayStart = static_cast<size_t>(mbAt + mbKey.Length() + mbColonAt + 1 + mbBracketRel);
        const wxString mbArrayText = JsonExtractArrayAt(detectedPortObject, mbArrayStart);
        if (mbArrayText.IsEmpty() || mbArrayText.Length() < 3)
            return wxEmptyString;

        const int firstBrace = mbArrayText.Find("{");
        if (firstBrace == -1)
            return wxEmptyString;

        const wxString mbObjText = JsonExtractObjectAt(mbArrayText, static_cast<size_t>(firstBrace));
        if (mbObjText.IsEmpty())
            return wxEmptyString;

        return JsonExtractQuotedStringValue(mbObjText, "name");
    }

    static bool HasMatchingBoards(const wxString& detectedPortObject)
    {
        return !ExtractFirstMatchingBoardName(detectedPortObject).IsEmpty();
    }

    static int PortSortRank(const wxString& address,
                            const wxString& label,
                            const wxString& portObject,
                            bool hasMatchingBoard)
    {
        const wxString addrLower = address.Lower();
        const wxString labelLower = label.Lower();
        const wxString blobLower = portObject.Lower();

        if (hasMatchingBoard)
            return 0;

        if (blobLower.Contains("\"vid\"") || blobLower.Contains("\"manufacturer\""))
            return 1;

        if (addrLower.StartsWith("com")
            || addrLower.Contains("usbmodem")
            || addrLower.Contains("usbserial")
            || addrLower.Contains("wchusbserial")
            || addrLower.Contains("slab_usart"))
            return 2;

        if (addrLower.Contains("bluetooth")
            || labelLower.Contains("bluetooth")
            || addrLower.Contains("debug-console"))
            return 4;

        return 3;
    }
} // namespace

bool CollectSerialPortsFromBoardListJson(const wxString& json,
                                         std::vector<ArduinoBoardListPortEntry>& outPorts,
                                         wxString& errorOut)
{
    outPorts.clear();
    errorOut.clear();

    if (json.IsEmpty())
    {
        errorOut = _("arduino-cli board list returned no output.");
        return false;
    }

    wxString dpArrayText;
    const wxString dpKey = "\"detected_ports\"";
    const int dpAt = json.Find(dpKey);
    if (dpAt != -1)
    {
        wxString dpRest = json.Mid(dpAt + dpKey.Length());
        const int dpColonAt = dpRest.Find(":");
        if (dpColonAt == -1)
        {
            errorOut = _("arduino-cli board list detected_ports has no ':' separator.");
            return false;
        }
        dpRest = dpRest.Mid(dpColonAt + 1);
        const int dpBracketRel = dpRest.Find("[");
        if (dpBracketRel == -1)
        {
            errorOut = _("arduino-cli board list detected_ports has no JSON array.");
            return false;
        }

        const size_t dpArrayStart = static_cast<size_t>(dpAt + dpKey.Length() + dpColonAt + 1 + dpBracketRel);
        dpArrayText = JsonExtractArrayAt(json, dpArrayStart);
    }
    else
    {
        const int bracketAt = json.Find("[");
        if (bracketAt == -1)
        {
            errorOut = _("arduino-cli board list output does not contain detected_ports and no top-level JSON array was found.");
            return false;
        }
        dpArrayText = JsonExtractArrayAt(json, static_cast<size_t>(bracketAt));
    }

    if (dpArrayText.IsEmpty())
    {
        errorOut = _("arduino-cli board list detected_ports JSON is malformed.");
        return false;
    }

    size_t cursor = 0;
    while (cursor < dpArrayText.Length())
    {
        wxString sub = dpArrayText.Mid(cursor);
        const int objRel = sub.Find("{");
        if (objRel == -1)
            break;

        const size_t objStart = cursor + static_cast<size_t>(objRel);
        const wxString objText = JsonExtractObjectAt(dpArrayText, objStart);
        if (objText.IsEmpty())
            break;

        wxString portAddress;
        wxString portLabel;
        const wxString portNeedle = "\"port\"";
        const int portAt = objText.Find(portNeedle);
        if (portAt != -1)
        {
            const wxString portRest = objText.Mid(portAt + portNeedle.Length());
            const int portBraceRel = portRest.Find("{");
            if (portBraceRel != -1)
            {
                const size_t portStart = static_cast<size_t>(portAt + portNeedle.Length() + portBraceRel);
                const wxString portObjText = JsonExtractObjectAt(objText, portStart);
                if (!portObjText.IsEmpty())
                {
                    portAddress = JsonExtractQuotedStringValue(portObjText, "address");
                    portLabel = JsonExtractQuotedStringValue(portObjText, "label");
                }
            }
        }

        if (!portAddress.IsEmpty())
        {
            const wxString boardName = ExtractFirstMatchingBoardName(objText);
            const bool hasBoard = !boardName.IsEmpty() || HasMatchingBoards(objText);

            bool duplicate = false;
            for (const ArduinoBoardListPortEntry& existing : outPorts)
            {
                if (existing.address == portAddress)
                {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
            {
                ArduinoBoardListPortEntry entry;
                entry.address = portAddress;
                entry.label = portLabel;
                entry.boardName = boardName;
                entry.sortRank = PortSortRank(portAddress, portLabel, objText, hasBoard);
                outPorts.push_back(entry);
            }
        }

        cursor = objStart + objText.Length();
    }

    std::sort(outPorts.begin(), outPorts.end(),
              [](const ArduinoBoardListPortEntry& a, const ArduinoBoardListPortEntry& b)
              {
                  if (a.sortRank != b.sortRank)
                      return a.sortRank < b.sortRank;
                  return a.address < b.address;
              });

    return true;
}

bool CollectBoardUploadCandidatesForFqbn(const wxString& json,
                                         const wxString& fqbn,
                                         std::vector<ArduinoBoardUploadCandidate>& outCandidates,
                                         wxString& errorOut)
{
    outCandidates.clear();
    errorOut.clear();

    if (json.IsEmpty())
    {
        errorOut = _("arduino-cli board list returned no output.");
        return false;
    }

    wxString dpArrayText;
    const wxString dpKey = "\"detected_ports\"";
    const int dpAt = json.Find(dpKey);
    if (dpAt != -1)
    {
        wxString dpRest = json.Mid(dpAt + dpKey.Length());
        const int dpColonAt = dpRest.Find(":");
        if (dpColonAt == -1)
        {
            errorOut = _("arduino-cli board list detected_ports has no ':' separator.");
            return false;
        }
        dpRest = dpRest.Mid(dpColonAt + 1);
        const int dpBracketRel = dpRest.Find("[");
        if (dpBracketRel == -1)
        {
            errorOut = _("arduino-cli board list detected_ports has no JSON array.");
            return false;
        }

        const size_t dpArrayStart = static_cast<size_t>(dpAt + dpKey.Length() + dpColonAt + 1 + dpBracketRel);
        dpArrayText = JsonExtractArrayAt(json, dpArrayStart);
    }
    else
    {
        const int bracketAt = json.Find("[");
        if (bracketAt == -1)
        {
            errorOut = _("arduino-cli board list output does not contain detected_ports and no top-level JSON array was found.");
            return false;
        }
        dpArrayText = JsonExtractArrayAt(json, static_cast<size_t>(bracketAt));
    }

    if (dpArrayText.IsEmpty())
    {
        errorOut = _("arduino-cli board list detected_ports JSON is malformed.");
        return false;
    }

    size_t cursor = 0;
    size_t iterations = 0;
    while (cursor < dpArrayText.Length())
    {
        if ((++iterations % 10) == 0)
            Manager::Yield();

        wxString sub = dpArrayText.Mid(cursor);
        const int objRel = sub.Find("{");
        if (objRel == -1)
            break;

        const size_t objStart = cursor + static_cast<size_t>(objRel);
        const wxString objText = JsonExtractObjectAt(dpArrayText, objStart);
        if (objText.IsEmpty())
            break;

        wxString portAddress;
        const wxString portNeedle = "\"port\"";
        const int portAt = objText.Find(portNeedle);
        if (portAt != -1)
        {
            const wxString portRest = objText.Mid(portAt + portNeedle.Length());
            const int portBraceRel = portRest.Find("{");
            if (portBraceRel != -1)
            {
                const size_t portStart = static_cast<size_t>(portAt + portNeedle.Length() + portBraceRel);
                const wxString portObjText = JsonExtractObjectAt(objText, portStart);
                if (!portObjText.IsEmpty())
                    portAddress = JsonExtractQuotedStringValue(portObjText, "address");
            }
        }

        if (!portAddress.IsEmpty())
        {
            const wxString mbKey = "\"matching_boards\"";
            const int mbAt = objText.Find(mbKey);
            if (mbAt != -1)
            {
                wxString mbRest = objText.Mid(mbAt + mbKey.Length());
                const int mbColonAt = mbRest.Find(":");
                if (mbColonAt != -1)
                {
                    mbRest = mbRest.Mid(mbColonAt + 1);
                    const int mbBracketRel = mbRest.Find("[");
                    if (mbBracketRel != -1)
                    {
                        const size_t mbArrayStart = static_cast<size_t>(mbAt + mbKey.Length() + mbColonAt + 1 + mbBracketRel);
                        const wxString mbArrayText = JsonExtractArrayAt(objText, mbArrayStart);

                        size_t mbCursor = 0;
                        size_t mbIters = 0;
                        while (mbCursor < mbArrayText.Length())
                        {
                            if ((++mbIters % 10) == 0)
                                Manager::Yield();

                            wxString mbSub = mbArrayText.Mid(mbCursor);
                            const int mbObjRel = mbSub.Find("{");
                            if (mbObjRel == -1)
                                break;

                            const size_t mbObjStart = mbCursor + static_cast<size_t>(mbObjRel);
                            const wxString mbObjText = JsonExtractObjectAt(mbArrayText, mbObjStart);
                            if (mbObjText.IsEmpty())
                                break;

                            const wxString boardFqbn = JsonExtractQuotedStringValue(mbObjText, "fqbn");
                            if (boardFqbn == fqbn)
                            {
                                ArduinoBoardUploadCandidate c;
                                c.fqbn = boardFqbn;
                                c.boardName = JsonExtractQuotedStringValue(mbObjText, "name");
                                c.portAddress = portAddress;
                                outCandidates.push_back(c);
                            }

                            mbCursor = mbObjStart + mbObjText.Length();
                        }
                    }
                }
            }
        }

        cursor = objStart + objText.Length();
    }

    if (outCandidates.empty())
    {
        errorOut = _("No connected board matches the configured FQBN.");
        return false;
    }

    return true;
}