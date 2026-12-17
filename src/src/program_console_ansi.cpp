#include "program_console_ansi.h"

#include "cbstyledtextctrl.h"

#include <wx/stc/stc.h>

#include <sstream>

namespace
{
constexpr int kStyleColorBase = 32;
constexpr int kStyleCount = 16;

wxColour AnsiColor(int index)
{
    static const wxColour normal[] = {
        wxColour(0, 0, 0),
        wxColour(187, 0, 0),
        wxColour(0, 160, 0),
        wxColour(187, 187, 0),
        wxColour(0, 0, 187),
        wxColour(187, 0, 187),
        wxColour(0, 160, 160),
        wxColour(200, 200, 200),
    };
    static const wxColour bright[] = {
        wxColour(128, 128, 128),
        wxColour(255, 0, 0),
        wxColour(0, 255, 0),
        wxColour(255, 255, 0),
        wxColour(68, 68, 255),
        wxColour(255, 0, 255),
        wxColour(0, 255, 255),
        wxColour(255, 255, 255),
    };
    if (index < 0 || index > 7)
        return *wxBLACK;
    return bright[index];
}

bool IsCsiParamChar(wxChar ch)
{
    return (ch >= '0' && ch <= '9') || ch == ';' || ch == ':';
}

bool IsCsiFinalByte(wxChar ch)
{
    return ch >= 0x40 && ch <= 0x7E;
}

bool Expect(bool ok, const char* label, wxString* failure)
{
    if (ok)
        return true;
    if (failure)
        *failure = wxString::FromUTF8(label);
    return false;
}
} // namespace

void ProgramConsoleAnsiParser::Reset()
{
    m_state = State::Normal;
    m_csiParams.clear();
    m_attr = ProgramConsoleTextAttr();
}

void ProgramConsoleAnsiParser::EnterCsi()
{
    m_state = State::Csi;
    m_csiParams.clear();
}

void ProgramConsoleAnsiParser::ApplySgrCode(int code)
{
    if (code == 0)
    {
        m_attr = ProgramConsoleTextAttr();
        return;
    }
    if (code == 1)
    {
        m_attr.bold = true;
        return;
    }
    if (code == 22)
    {
        m_attr.bold = false;
        return;
    }
    if (code == 39 || code == 49)
        return;
    if (code >= 30 && code <= 37)
    {
        m_attr.colorIndex = code - 30;
        return;
    }
    if (code >= 90 && code <= 97)
    {
        m_attr.colorIndex = code - 90;
        m_attr.bold = true;
    }
}

void ProgramConsoleAnsiParser::ApplySgr(const wxString& params)
{
    wxString segment;
    segment.Alloc(8);
    const auto flushSegment = [this, &segment]() {
        if (segment.empty())
            ApplySgrCode(0);
        else
            ApplySgrCode(wxAtoi(segment));
        segment.clear();
    };

    for (size_t i = 0; i < params.size(); ++i)
    {
        const wxChar ch = params[i];
        if (ch == ';')
        {
            flushSegment();
            continue;
        }
        if (ch >= '0' && ch <= '9')
            segment += ch;
    }
    flushSegment();
}

void ProgramConsoleAnsiParser::FinishCsi(wxChar finalByte)
{
    if (finalByte == 'm')
        ApplySgr(m_csiParams);
    m_state = State::Normal;
    m_csiParams.clear();
}

bool ProgramConsoleAnsiParser::TryConsumeAt(const wxString& text, size_t& index)
{
    if (index >= text.size())
        return false;

    const wxChar ch = text[index];

    switch (m_state)
    {
        case State::Normal:
            if (ch == '\x1b')
            {
                ++index;
                m_state = State::Esc;
                return true;
            }
            if (ch == 'E')
            {
                ++index;
                m_state = State::LiteralE;
                return true;
            }
            return false;

        case State::Esc:
            if (ch == '[')
            {
                ++index;
                EnterCsi();
                return true;
            }
            m_state = State::Normal;
            return true;

        case State::LiteralE:
            if (ch == 'S')
            {
                ++index;
                m_state = State::LiteralS;
                return true;
            }
            m_state = State::Normal;
            return true;

        case State::LiteralS:
            if (ch == 'C')
            {
                ++index;
                m_state = State::LiteralC;
                return true;
            }
            m_state = State::Normal;
            return true;

        case State::LiteralC:
            if (ch == '[')
            {
                ++index;
                EnterCsi();
                return true;
            }
            m_state = State::Normal;
            return true;

        case State::Csi:
            if (ch == '\x1b')
            {
                ++index;
                m_state = State::Esc;
                m_csiParams.clear();
                return true;
            }
            if (IsCsiFinalByte(ch))
            {
                ++index;
                FinishCsi(ch);
                return true;
            }
            if (IsCsiParamChar(ch) && m_csiParams.size() < 256)
                m_csiParams += ch;
            ++index;
            return true;
    }
    return false;
}

void InitProgramConsoleAnsiStyles(cbStyledTextCtrl* stc)
{
    if (!stc)
        return;
    for (int i = 0; i < 8; ++i)
    {
        const int normalStyle = kStyleColorBase + i;
        const int boldStyle = kStyleColorBase + 8 + i;
        stc->StyleSetForeground(normalStyle, AnsiColor(i));
        stc->StyleSetBold(normalStyle, false);
        stc->StyleSetForeground(boldStyle, AnsiColor(i));
        stc->StyleSetBold(boldStyle, true);
        stc->StyleSetFont(normalStyle, stc->StyleGetFont(wxSCI_STYLE_DEFAULT));
        stc->StyleSetFont(boldStyle, stc->StyleGetFont(wxSCI_STYLE_DEFAULT));
    }
}

int ProgramConsoleStyleIdForAttr(const ProgramConsoleTextAttr& attr)
{
    if (attr.colorIndex < 0)
        return attr.bold ? kStyleColorBase + 8 + 7 : wxSCI_STYLE_DEFAULT;
    const int clamped = attr.colorIndex & 7;
    return kStyleColorBase + clamped + (attr.bold ? 8 : 0);
}

bool ProgramConsoleAnsiParser::RunSelfTests(wxString* failure)
{
    ProgramConsoleAnsiParser p;
    auto consumeAll = [&](const wxString& input) {
        p.Reset();
        size_t i = 0;
        while (i < input.size())
        {
            if (!p.TryConsumeAt(input, i))
                ++i;
        }
    };
    auto visibleText = [&](const wxString& input) {
        p.Reset();
        wxString out;
        size_t i = 0;
        while (i < input.size())
        {
            if (p.TryConsumeAt(input, i))
                continue;
            out += input[i++];
        }
        return out;
    };

    consumeAll(wxString::FromUTF8("\x1b[1;33mWARN\x1b[0m"));
    if (!Expect(p.Attr().colorIndex == -1 && !p.Attr().bold, "sgr reset", failure))
        return false;

    p.Reset();
    consumeAll(wxString::FromUTF8("\x1b[34m"));
    if (!Expect(p.Attr().colorIndex == 4 && !p.Attr().bold, "blue fg", failure))
        return false;

    const wxString gdk = "ESC[1;33mWARNINGESC[0m tail";
    if (visibleText(gdk) != "WARNING tail")
    {
        if (failure)
        {
            std::ostringstream os;
            os << "gdk literal: got [" << visibleText(gdk).utf8_str() << "]";
            *failure = wxString::FromUTF8(os.str().c_str());
        }
        return false;
    }

    p.Reset();
  {
        const wxString split[] = { "ESC[1;3", "3mX" };
        size_t i = 0;
        for (const wxString& part : split)
        {
            while (i < part.size())
            {
                if (!p.TryConsumeAt(part, i))
                    ++i;
            }
        }
        if (!Expect(p.Attr().colorIndex == 3 && p.Attr().bold, "split csi", failure))
            return false;
    }

    (void)kStyleCount;
    return true;
}