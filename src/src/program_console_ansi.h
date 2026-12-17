#ifndef PROGRAM_CONSOLE_ANSI_H
#define PROGRAM_CONSOLE_ANSI_H

#include <wx/colour.h>
#include <wx/string.h>

class cbStyledTextCtrl;

/** Current SGR attributes for Program Console rendering (limited ANSI subset). */
struct ProgramConsoleTextAttr
{
    int colorIndex = -1; /**< 0–7 ANSI normal; -1 = widget default foreground. */
    bool bold = false;

    bool operator==(const ProgramConsoleTextAttr& other) const
    {
        return colorIndex == other.colorIndex && bold == other.bold;
    }
    bool operator!=(const ProgramConsoleTextAttr& other) const { return !(*this == other); }
};

/** Stateful parser: strips CSI SGR sequences, tracks attributes (byte ESC and Gdk "ESC["). */
class ProgramConsoleAnsiParser
{
public:
    void Reset();
    const ProgramConsoleTextAttr& Attr() const { return m_attr; }

    /** If true, one escape/SGR sequence was consumed (attributes may have changed). */
    bool TryConsumeAt(const wxString& text, size_t& index);

    static bool RunSelfTests(wxString* failure = nullptr);

private:
    enum class State
    {
        Normal,
        Esc,
        Csi,
        LiteralE,
        LiteralS,
        LiteralC
    };

    void EnterCsi();
    void FinishCsi(wxChar finalByte);
    void ApplySgr(const wxString& params);
    void ApplySgrCode(int code);

    State m_state = State::Normal;
    wxString m_csiParams;
    ProgramConsoleTextAttr m_attr;
};

void InitProgramConsoleAnsiStyles(cbStyledTextCtrl* stc);
int ProgramConsoleStyleIdForAttr(const ProgramConsoleTextAttr& attr);

#endif // PROGRAM_CONSOLE_ANSI_H