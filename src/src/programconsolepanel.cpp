#include "sdk_precomp.h"

#ifndef CB_PRECOMP
    #include <wx/artprov.h>
    #include <wx/bmpbuttn.h>
    #include <wx/sizer.h>
    #include "cbeditor.h"
    #include "configmanager.h"
    #include "editorcolourset.h"
    #include "manager.h"
    #include "logmanager.h"
#endif

#include "programconsolepanel.h"
#include "programconsole.h"
#include "programconsole_internal.h"
#if defined(__WXMSW__)
    #include "terminal_output_cleaner.h"
#endif
#if defined(__WXMAC__)
    #include "program_console_ansi.h"
#endif
#include "cbstyledtextctrl.h"
#include "infopane.h"
#include "sdk_events.h"

#include <wx/settings.h>
#include <wx/app.h>
#include <algorithm>

namespace
{
#if defined(__WXMSW__)
/** ConPTY often paints an empty 25-row buffer as leading newlines before user output. */
wxString StripLeadingBlankLines(wxString text)
{
    while (!text.empty())
    {
        const wxChar ch = text[0];
        if (ch == '\n')
        {
            text = text.Mid(1);
            continue;
        }
        if (ch == '\r')
        {
            if (text.length() > 1 && text[1] == '\n')
                text = text.Mid(2);
            else
                text = text.Mid(1);
            continue;
        }
        if (ch == ' ' || ch == '\t')
        {
            text = text.Mid(1);
            continue;
        }
        break;
    }
    return text;
}
#endif

ProgramConsolePanel* g_panel = nullptr;

enum { idProgramConsole_Clear = wxID_HIGHEST + 1 };

/** Visible scrollback cap (v2.0 plan: ~1–4 MiB). Oldest lines drop; one discard notice. */
constexpr int kProgramConsoleMaxScrollbackChars = 4 * 1024 * 1024;

wxString ProgramConsoleDiscardMarker()
{
    return _("[Earlier console output discarded]\n");
}

void HookClear()
{
    if (g_panel)
        g_panel->ClearScrollback();
}

void HookAppend(std::uint64_t gen, const wxString& text)
{
    ProgramConsolePanel* panel = g_panel;
    if (!panel)
        return;
    const wxString copy = text;
    /* ConPTY (and macOS PTY) reader threads must not touch panel output state. */
    panel->CallAfter([gen, copy]() {
        if (g_panel)
            g_panel->AppendBytes(gen, copy);
    });
}

void HookShow()
{
    if (!g_panel)
        return;
    /* Closing the tab Toggle()s it hidden; ShowNonLogger re-inserts it.
     * Focus policy (on_launch / silence) is applied separately. */
    wxWindow* p = g_panel->GetParent();
    if (InfoPane* pane = dynamic_cast<InfoPane*>(p))
        pane->ShowNonLogger(g_panel);
    CodeBlocksLogEvent evtShow(cbEVT_SHOW_LOG_MANAGER);
    Manager::Get()->ProcessEvent(evtShow);
}

void HookSetGen(std::uint64_t gen)
{
    if (g_panel)
        g_panel->SetActiveGeneration(gen);
}

void HookArmInputFocus()
{
    if (g_panel)
        g_panel->ArmInputFocusTimer();
}

void HookCancelInputFocus()
{
    if (g_panel)
        g_panel->CancelInputFocusTimer();
}

void HookFocusNow()
{
    if (g_panel)
        g_panel->FocusConsoleNow();
}
} // namespace

BEGIN_EVENT_TABLE(ProgramConsolePanel, wxPanel)
    EVT_SIZE(ProgramConsolePanel::OnSize)
    EVT_IDLE(ProgramConsolePanel::OnIdle)
    EVT_TIMER(wxID_ANY, ProgramConsolePanel::OnInputFocusTimer)
    EVT_BUTTON(idProgramConsole_Clear, ProgramConsolePanel::OnClearOutput)
END_EVENT_TABLE()

ProgramConsolePanel::ProgramConsolePanel(wxWindow* parent)
    : wxPanel(parent, wxID_ANY),
      m_inputFocusTimer(this)
{
    m_stc = new cbStyledTextCtrl(this, wxID_ANY);
    /*
     * Display-only: all keystrokes are forwarded to the PTY. If the STC is
     * writable, Scintilla consumes Return/typing on KEY_DOWN before CHAR, so
     * input appears locally and never reaches cin.
     */
    m_stc->SetReadOnly(true);
    m_stc->SetCaretLineVisible(false);
    m_stc->SetMarginWidth(0, 0);
    m_stc->SetMarginWidth(1, 0);
    m_stc->SetMarginWidth(2, 0);
    m_stc->SetUndoCollection(false);
    m_stc->SetLexer(wxSCI_LEX_NULL);
    m_stc->SetWrapMode(wxSCI_WRAP_NONE);
    m_stc->SetUseHorizontalScrollBar(true);
    m_stc->SetEOLMode(wxSCI_EOL_LF);
    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    m_stc->StyleSetFont(wxSCI_STYLE_DEFAULT, font);
    m_stc->StyleClearAll();
#if defined(__WXMAC__)
    InitProgramConsoleAnsiStyles(m_stc);
    m_ansiParser = new ProgramConsoleAnsiParser();
#endif

    wxBitmap clearBmp = wxArtProvider::GetBitmap(wxART_DELETE, wxART_BUTTON);
    auto* btnClear = new wxBitmapButton(this, idProgramConsole_Clear, clearBmp);
    btnClear->SetToolTip(_("Clear output"));

    auto* toolRow = new wxBoxSizer(wxHORIZONTAL);
    toolRow->AddStretchSpacer();
    toolRow->Add(btnClear, 0, wxALL | wxALIGN_CENTER_VERTICAL, 2);

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(toolRow, 0, wxEXPAND);
    sizer->Add(m_stc, 1, wxEXPAND);
    SetSizer(sizer);

    m_stc->Bind(wxEVT_KEY_DOWN, &ProgramConsolePanel::OnKeyDown, this);
    m_stc->Bind(wxEVT_CHAR, &ProgramConsolePanel::OnChar, this);

    g_panel = this;
#if defined(__WXMSW__)
    m_terminalOutputCleaner = new TerminalOutputCleaner();
#endif
#if defined(__WXMAC__) || defined(__WXMSW__)
    ProgramConsole::BindPanelHooks(&HookClear, &HookAppend, &HookShow, &HookSetGen,
                                   &HookArmInputFocus, &HookCancelInputFocus, &HookFocusNow);
#endif
}

ProgramConsolePanel::~ProgramConsolePanel()
{
    CancelInputFocusTimer();
#if defined(__WXMAC__)
    delete m_ansiParser;
    m_ansiParser = nullptr;
#endif
#if defined(__WXMSW__)
    delete m_terminalOutputCleaner;
    m_terminalOutputCleaner = nullptr;
#endif
    if (g_panel == this)
        g_panel = nullptr;
#if defined(__WXMAC__) || defined(__WXMSW__)
    ProgramConsole::BindPanelHooks(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
#endif
}

void ProgramConsolePanel::OnClearOutput(wxCommandEvent& /*event*/)
{
    ClearScrollback();
#if defined(__WXMAC__) || defined(__WXMSW__)
    if (m_stc)
        m_stc->SetFocus();
#endif
}

void ProgramConsolePanel::ClearScrollback()
{
    CancelInputFocusTimer();
#if defined(__WXMSW__)
    if (m_terminalOutputCleaner)
        m_terminalOutputCleaner->Reset();
#endif
#if defined(__WXMAC__)
    if (m_ansiParser)
        m_ansiParser->Reset();
#endif
    m_pending.clear();
    m_discardNoticeShown = false;
    m_discardNoticeLength = 0;
    m_stc->SetReadOnly(false);
    m_stc->ClearAll();
    m_stc->SetReadOnly(true);
}

void ProgramConsolePanel::SetActiveGeneration(std::uint64_t generation)
{
    if (m_activeGeneration != generation)
    {
#if defined(__WXMSW__)
        if (m_terminalOutputCleaner)
            m_terminalOutputCleaner->Reset();
#endif
#if defined(__WXMAC__)
        if (m_ansiParser)
            m_ansiParser->Reset();
#endif
        m_pending.clear();
    }
    m_activeGeneration = generation;
}

#if defined(__WXMAC__)
void ProgramConsolePanel::AppendStyledText(const wxString& text, int styleId)
{
    if (text.empty())
        return;
    const int pos = m_stc->GetLength();
    m_stc->AppendText(text);
    m_stc->StartStyling(pos);
    m_stc->SetStyling(text.size(), styleId);
}
#endif

#if defined(__WXMSW__)
wxString ProgramConsolePanel::CleanTerminalOutputForDisplay(const wxString& text)
{
    if (!m_terminalOutputCleaner || text.empty())
        return text;

    const wxCharBuffer utf8 = text.ToUTF8();
    if (!utf8.length())
        return text;

    const std::string cleaned = m_terminalOutputCleaner->ProcessBytes(utf8.data(), utf8.length());
    if (cleaned.empty())
        return wxEmptyString;

    wxString out = wxString::FromUTF8(cleaned.c_str(), cleaned.length());
    if (out.empty())
        out = wxString(cleaned.c_str(), wxConvISO8859_1, cleaned.length());
    return out;
}
#endif

void ProgramConsolePanel::AppendBytes(std::uint64_t generation, const wxString& text)
{
    if (m_activeGeneration != 0 && generation != m_activeGeneration)
        return;
#if defined(__WXMSW__)
    m_pending += CleanTerminalOutputForDisplay(text);
    if (m_stc && m_stc->GetLength() == 0)
        m_pending = StripLeadingBlankLines(m_pending);
#else
    m_pending += text;
#endif
    wxWakeUpIdle();
}

void ProgramConsolePanel::TrimScrollbackIfNeeded()
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    if (!m_stc)
        return;

    const int maxLen = kProgramConsoleMaxScrollbackChars;
    int len = m_stc->GetLength();
    if (len <= maxLen)
        return;

    const wxString marker = ProgramConsoleDiscardMarker();
    const int markerLen = marker.length();

    if (!m_discardNoticeShown)
    {
        const int contentBudget = maxLen - markerLen;
        if (contentBudget <= 0)
            return;
        if (len <= contentBudget)
            return;
        const int remove = len - contentBudget;
        m_stc->DeleteRange(0, remove);
        m_stc->InsertText(0, marker);
        m_discardNoticeShown = true;
        m_discardNoticeLength = markerLen;
        return;
    }

    len = m_stc->GetLength();
    if (len <= maxLen)
        return;

    const int remove = len - maxLen;
    if (remove > 0)
        m_stc->DeleteRange(m_discardNoticeLength, remove);
#endif
}

void ProgramConsolePanel::FlushPending()
{
    if (m_pending.empty())
        return;
    wxString chunk;
    chunk.swap(m_pending);

    m_stc->SetReadOnly(false);
#if defined(__WXMAC__)
    wxString run;
    ProgramConsoleTextAttr runAttr;
    bool runAttrSet = false;
    auto flushRun = [&]() {
        if (run.empty())
            return;
        const int style = ProgramConsoleStyleIdForAttr(runAttrSet ? runAttr : m_ansiParser->Attr());
        AppendStyledText(run, style);
        run.clear();
        runAttrSet = false;
    };

    size_t i = 0;
    while (i < chunk.size())
    {
        if (m_ansiParser && m_ansiParser->TryConsumeAt(chunk, i))
        {
            flushRun();
            continue;
        }

        const wxChar ch = chunk[i++];
        if (ch == '\r') {
            flushRun();
            if (i < chunk.size() && chunk[i] == '\n')
                continue;
            const int line = m_stc->GetCurrentLine();
            const int start = m_stc->PositionFromLine(line);
            m_stc->GotoPos(start);
            continue;
        }
        if (ch == '\b') {
            flushRun();
            const int pos = m_stc->GetCurrentPos();
            if (pos > 0) {
                m_stc->SetTargetRange(pos - 1, pos);
                m_stc->ReplaceTarget(wxEmptyString);
                m_stc->GotoPos(pos - 1);
            }
            continue;
        }
        if (!runAttrSet)
        {
            runAttr = m_ansiParser ? m_ansiParser->Attr() : ProgramConsoleTextAttr();
            runAttrSet = true;
        }
        run += ch;
    }
    flushRun();
    m_stc->GotoPos(m_stc->GetLength());
#else
    wxString run;
    auto flushRun = [&]() {
        if (run.empty())
            return;
        m_stc->AppendText(run);
        run.clear();
    };

    for (size_t i = 0; i < chunk.size(); ++i) {
        const wxChar ch = chunk[i];
        if (ch == '\r') {
            flushRun();
            if (i + 1 < chunk.size() && chunk[i + 1] == '\n')
                continue;
            const int line = m_stc->GetCurrentLine();
            const int start = m_stc->PositionFromLine(line);
            m_stc->GotoPos(start);
            continue;
        }
        if (ch == '\b') {
            flushRun();
            const int pos = m_stc->GetCurrentPos();
            if (pos > 0) {
                m_stc->SetTargetRange(pos - 1, pos);
                m_stc->ReplaceTarget(wxEmptyString);
                m_stc->GotoPos(pos - 1);
            }
            continue;
        }
        run += ch;
    }
    flushRun();
    m_stc->GotoPos(m_stc->GetLength());
#endif
    TrimScrollbackIfNeeded();
    m_stc->SetReadOnly(true);
    m_stc->EnsureCaretVisible();
    /* After output quiets while the child is still alive, assume cin/input. */
    ArmInputFocusTimer();
}

void ProgramConsolePanel::FocusConsoleNow()
{
#if defined(__WXMAC__)
    wxWindow* p = GetParent();
    if (InfoPane* pane = dynamic_cast<InfoPane*>(p))
        pane->ShowNonLogger(this);
    CodeBlocksLogEvent evtShow(cbEVT_SHOW_LOG_MANAGER);
    Manager::Get()->ProcessEvent(evtShow);
    if (m_stc)
        m_stc->SetFocus();
#endif
}

void ProgramConsolePanel::ArmInputFocusTimer()
{
#if defined(__WXMAC__)
    /* Silence / step-silence policies only (see AllowInputFocusSteal). */
    if (!ProgramConsole::AllowInputFocusSteal())
        return;
    /* One-shot: restart on each flush so continuous cout does not steal focus. */
    m_inputFocusTimer.Start(250, wxTIMER_ONE_SHOT);
#else
    /* no-op off macOS */
#endif
}

void ProgramConsolePanel::CancelInputFocusTimer()
{
    if (m_inputFocusTimer.IsRunning())
        m_inputFocusTimer.Stop();
}

void ProgramConsolePanel::OnInputFocusTimer(wxTimerEvent& /*event*/)
{
#if defined(__WXMAC__)
    if (!ProgramConsole::AllowInputFocusSteal() || !m_stc)
        return;
    wxWindow* focused = wxWindow::FindFocus();
    if (focused == m_stc)
        return;
    if (InfoPane* pane = dynamic_cast<InfoPane*>(GetParent()))
        pane->ShowNonLogger(this);
    m_stc->SetFocus();
#endif
}

void ProgramConsolePanel::OnIdle(wxIdleEvent& event)
{
    FlushPending();
    if (m_resizePending) {
        m_resizePending = false;
        ApplyResize();
    }
    event.Skip();
}

void ProgramConsolePanel::OnSize(wxSizeEvent& event)
{
    m_resizePending = true;
    event.Skip();
}

void ProgramConsolePanel::ApplyResize()
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    if (!m_stc)
        return;
    const wxSize client = m_stc->GetClientSize();
    int w = m_stc->TextWidth(wxSCI_STYLE_DEFAULT, "M");
    int h = m_stc->TextHeight(0);
    if (w <= 0)
        w = 8;
    if (h <= 0)
        h = 16;
    unsigned cols = static_cast<unsigned>(std::max(1, client.GetWidth() / w));
    unsigned rows = static_cast<unsigned>(std::max(1, client.GetHeight() / h));
    ProgramConsole::ResizeSession(rows, cols);
#endif
}

bool ProgramConsolePanel::SendKeyToPty(const wxKeyEvent& event)
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    const int key = event.GetKeyCode();
    const int mods = event.GetModifiers();

#if defined(__WXMAC__)
    if (mods == wxMOD_CONTROL || mods == wxMOD_RAW_CONTROL) {
        if (key == 'C' || key == 'c') {
            const unsigned char vintr = ProgramConsole::GetVIntrByte();
            return ProgramConsole::SendPanelInput(&vintr, 1);
        }
        if (key == 'D' || key == 'd') {
            const unsigned char veof = ProgramConsole::GetVEofByte();
            return ProgramConsole::SendPanelInput(&veof, 1);
        }
    }
#endif

    /* Terminals send CR for Enter; ICRNL maps it to NL for the reader. */
    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
        const char cr = '\r';
        return ProgramConsole::SendPanelInput(&cr, 1);
    }
    if (key == WXK_BACK || key == WXK_DELETE) {
        const char bs = '\b';
        return ProgramConsole::SendPanelInput(&bs, 1);
    }
    if (key == WXK_TAB) {
        const char tab = '\t';
        return ProgramConsole::SendPanelInput(&tab, 1);
    }

    const wxChar uc = event.GetUnicodeKey();
    if (uc >= 32) {
        const wxCharBuffer utf8 = wxString(uc).ToUTF8();
        if (utf8.length())
            return ProgramConsole::SendPanelInput(utf8.data(), utf8.length());
    }
#else
    wxUnusedVar(event);
#endif
    return false;
}

void ProgramConsolePanel::OnKeyDown(wxKeyEvent& event)
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    const int key = event.GetKeyCode();
    /* Intercept keys Scintilla would otherwise handle before CHAR. */
    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER || key == WXK_BACK
        || key == WXK_DELETE || key == WXK_TAB
#if defined(__WXMAC__)
        || event.GetModifiers() == wxMOD_CONTROL
        || event.GetModifiers() == wxMOD_RAW_CONTROL
#endif
        ) {
        if (SendKeyToPty(event))
            return; /* do not Skip — prevent STC editing */
    }
#endif
    event.Skip();
}

void ProgramConsolePanel::OnChar(wxKeyEvent& event)
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    /* Printable characters: CHAR is the portable place for Unicode text. */
    const int key = event.GetKeyCode();
    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER || key == WXK_BACK
        || key == WXK_DELETE || key == WXK_TAB)
        return; /* already handled in KEY_DOWN */
    if (SendKeyToPty(event))
        return;
#endif
    event.Skip();
}

#if defined(__WXMAC__) || defined(__WXMSW__)
namespace ProgramConsole
{
void RegisterPanel(wxWindow* infoPaneParent)
{
#if defined(__WXMAC__)
    if (!platform::macosx || !infoPaneParent)
        return;
#else
    if (!infoPaneParent)
        return;
#endif
    InfoPane* pane = dynamic_cast<InfoPane*>(infoPaneParent);
    if (!pane || g_panel)
        return;
    auto* panel = new ProgramConsolePanel(pane);
    pane->AddNonLogger(panel, _("Program Console"));
}
} // namespace ProgramConsole
#endif
