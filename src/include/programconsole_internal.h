/* Internal hooks between ProgramConsolePanel (app) and SDK transport. macOS only. */
#ifndef PROGRAMCONSOLE_INTERNAL_H
#define PROGRAMCONSOLE_INTERNAL_H

#include "settings.h" // DLLIMPORT
#include <wx/string.h>
#include <cstdint>
#include <cstddef>

#if defined(__WXMAC__) || defined(__WXMSW__)
namespace ProgramConsole
{
DLLIMPORT void BindPanelHooks(void (*clear)(),
                    void (*append)(std::uint64_t, const wxString&),
                    void (*show)(),
                    void (*setGen)(std::uint64_t),
                    void (*armInputFocus)() = nullptr,
                    void (*cancelInputFocus)() = nullptr,
                    void (*focusNow)() = nullptr);
DLLIMPORT bool SendPanelInput(const void* data, size_t len);
DLLIMPORT bool ResizeSession(unsigned rows, unsigned cols);
#if defined(__WXMAC__)
unsigned char GetVIntrByte();
unsigned char GetVEofByte();
#endif
#if defined(__WXMSW__)
/** Windows coordinator snapshot (M1+ lifecycle proofs and tests). */
struct SessionCoordinatorState
{
    bool sessionReserved = false;
    bool active = false;
    bool isDebug = false;
    std::uint64_t currentGeneration = 0;
};
DLLIMPORT void QuerySessionCoordinatorState(SessionCoordinatorState& out);
/** Bounded M1 lifecycle check; returns 0 on PASS, non-zero on failure. */
DLLIMPORT int RunCoordinatorLifecycleSelfTest();
#endif
}
#endif

#endif
