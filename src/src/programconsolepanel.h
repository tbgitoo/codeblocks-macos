#ifndef PROGRAMCONSOLEPANEL_H
#define PROGRAMCONSOLEPANEL_H

#include <wx/panel.h>
#include <wx/string.h>
#include <wx/timer.h>
#include <cstdint>

class TerminalOutputCleaner;
class ProgramConsoleAnsiParser;

class cbStyledTextCtrl;

/** InfoPane Program Console page (macOS). Display + key → PTY bytes. */
class ProgramConsolePanel : public wxPanel
{
public:
    explicit ProgramConsolePanel(wxWindow* parent);
    ~ProgramConsolePanel() override;

    void ClearScrollback();
    void AppendBytes(std::uint64_t generation, const wxString& text);
    void SetActiveGeneration(std::uint64_t generation);
    void ArmInputFocusTimer();
    void CancelInputFocusTimer();
    /** Show the tab and focus the STC (on_launch policy). */
    void FocusConsoleNow();

private:
    void OnKeyDown(wxKeyEvent& event);
    void OnChar(wxKeyEvent& event);
    void OnSize(wxSizeEvent& event);
    void OnIdle(wxIdleEvent& event);
    void OnInputFocusTimer(wxTimerEvent& event);
    void OnClearOutput(wxCommandEvent& event);
    void FlushPending();
    void TrimScrollbackIfNeeded();
    void AppendStyledText(const wxString& text, int styleId);
    void ApplyResize();
    bool SendKeyToPty(const wxKeyEvent& event);

    cbStyledTextCtrl* m_stc = nullptr;
    std::uint64_t m_activeGeneration = 0;
    wxString m_pending;
    bool m_resizePending = false;
    bool m_discardNoticeShown = false;
    int m_discardNoticeLength = 0;
    wxTimer m_inputFocusTimer;

#if defined(__WXMSW__)
    TerminalOutputCleaner* m_terminalOutputCleaner = nullptr;
    wxString CleanTerminalOutputForDisplay(const wxString& text);
#endif
#if defined(__WXMAC__)
    ProgramConsoleAnsiParser* m_ansiParser = nullptr;
#endif

    DECLARE_EVENT_TABLE()
};

#endif // PROGRAMCONSOLEPANEL_H
