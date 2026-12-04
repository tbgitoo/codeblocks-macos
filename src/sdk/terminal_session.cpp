/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 */

#include "sdk_precomp.h"

#include "terminal_session.h"

class UnsupportedTerminalSession final : public TerminalSession
{
public:
    UnsupportedTerminalSession() = default;
    ~UnsupportedTerminalSession() override = default;

    bool CreateAndLaunch(const wxString& /*commandLine*/,
                           const wxString& /*workingDirectory*/,
                           TerminalSessionOutputCallback /*outputCallback*/,
                           void* /*callbackContext*/) override
    {
        return false;
    }

    bool SendInput(const void* /*data*/, size_t /*len*/) override
    {
        return false;
    }

    bool Resize(unsigned /*rows*/, unsigned /*columns*/) override
    {
        return false;
    }

    bool WaitForExit(uint32_t /*timeoutMs*/, uint32_t& /*outExitCode*/) override
    {
        return false;
    }

    void Close() override
    {
        // M4B1 deliberately does not implement a working terminal transport.
        // Close is still safe/idempotent for the unsupported backend.
    }
};

TerminalSession* TerminalSessionFactory::CreateTerminalSession()
{
#if defined(__WXMSW__)
    // Real Windows backend lives in a private SDK implementation unit.
    extern TerminalSession* CreateConPtyTerminalSessionWin();
    return CreateConPtyTerminalSessionWin();
#else
    return new UnsupportedTerminalSession();
#endif
}

void TerminalSessionFactory::DestroyTerminalSession(TerminalSession* session)
{
    delete session;
}

