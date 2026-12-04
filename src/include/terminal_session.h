/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 */

#ifndef TERMINAL_SESSION_H
#define TERMINAL_SESSION_H

#include <cstddef>
#include <cstdint>

#include <wx/string.h>

#include "settings.h" // DLLIMPORT

class TerminalSession;

// Byte-oriented output callback for terminal sessions.
// Output may be produced by a background reader thread.
typedef void (*TerminalSessionOutputCallback)(void* callbackContext,
                                                const void* data,
                                                size_t len);

class DLLIMPORT TerminalSession
{
public:
    virtual ~TerminalSession() {}

    // Create and launch a child process attached to the terminal session.
    // The backend may return false when the current platform/session backend
    // is not supported yet (e.g. during M4B1).
    virtual bool CreateAndLaunch(const wxString& commandLine,
                                   const wxString& workingDirectory,
                                   TerminalSessionOutputCallback outputCallback,
                                   void* callbackContext) = 0;

    // Write raw input bytes to the session.
    virtual bool SendInput(const void* data, size_t len) = 0;

    // Request ConPTY/POSIX PTY resizing.
    virtual bool Resize(unsigned rows, unsigned columns) = 0;

    // Wait for child termination.
    virtual bool WaitForExit(uint32_t timeoutMs, uint32_t& outExitCode) = 0;

    // Synchronously end the session and stop further output callbacks.
    virtual void Close() = 0;
};

class DLLIMPORT TerminalSessionFactory
{
public:
    // Creates a new session instance owned by the SDK.
    // Plugins must release it with DestroyTerminalSession().
    static TerminalSession* CreateTerminalSession();

    // Releases an SDK-owned session instance.
    static void DestroyTerminalSession(TerminalSession* session);
};

#endif // TERMINAL_SESSION_H

