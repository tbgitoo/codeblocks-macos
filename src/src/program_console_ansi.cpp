#include "program_console_ansi.h"

#include "cbstyledtextctrl.h"

#include <wx/stc/stc.h>

#include <cmath>
#include <sstream>

namespace
{
constexpr int kStyleColorBase = 32;
constexpr int kStyleCount = 16;

/** sRGB relative luminance in [0, 1] (WCAG). */
double RelativeLuminance(const wxColour& c)
{
    auto channel = [](unsigned char v) {
        const double x = static_cast<double>(v) / 255.0;
        return (x <= 0.03928) ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
    };
    const double r = channel(c.Red());
    const double g = channel(c.Green());
    const double b = channel(c.Blue());
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

bool IsLightPaneBackground(const wxColour& bg)
{
    if (!bg.IsOk())
        return true;
    return RelativeLuminance(bg) > 0.5;
}

struct AnsiPalettes
{
    wxColour normal[8];
    wxColour bright[8];
};

AnsiPalettes ClassicAnsiPalettes()
{
    AnsiPalettes p;
    p.normal[0] = wxColour(0, 0, 0);
    p.normal[1] = wxColour(187, 0, 0);
    p.normal[2] = wxColour(0, 160, 0);
    p.normal[3] = wxColour(187, 187, 0);
    p.normal[4] = wxColour(0, 0, 187);
    p.normal[5] = wxColour(187, 0, 187);
    p.normal[6] = wxColour(0, 160, 160);
    p.normal[7] = wxColour(200, 200, 200);
    p.bright[0] = wxColour(128, 128, 128);
    p.bright[1] = wxColour(255, 0, 0);
    p.bright[2] = wxColour(0, 255, 0);
    p.bright[3] = wxColour(255, 255, 0);
    p.bright[4] = wxColour(68, 68, 255);
    p.bright[5] = wxColour(255, 0, 255);
    p.bright[6] = wxColour(0, 255, 255);
    p.bright[7] = wxColour(255, 255, 255);
    return p;
}

/** Readable SGR colours on a light (typically white) Program Console background. */
AnsiPalettes LightBackgroundAnsiPalettes()
{
    AnsiPalettes p = ClassicAnsiPalettes();
    p.normal[1] = wxColour(153, 0, 0);      /* dark red */
    p.normal[2] = wxColour(0, 102, 0);      /* dark green */
    p.normal[3] = wxColour(140, 90, 0);     /* dark ochre */
    p.normal[4] = wxColour(0, 0, 153);      /* darker blue */
    p.bright[1] = wxColour(178, 0, 0);
    p.bright[2] = wxColour(0, 128, 0);
    p.bright[3] = wxColour(156, 102, 0);
    p.bright[4] = wxColour(0, 0, 187);
    return p;
}

AnsiPalettes PalettesForPaneBackground(const wxColour& bg)
{
    if (IsLightPaneBackground(bg))
        return LightBackgroundAnsiPalettes();
    return ClassicAnsiPalettes();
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
    const wxColour paneBg = stc->StyleGetBackground(wxSCI_STYLE_DEFAULT);
    const AnsiPalettes palettes = PalettesForPaneBackground(paneBg);
    const wxFont defaultFont = stc->StyleGetFont(wxSCI_STYLE_DEFAULT);
    for (int i = 0; i < 8; ++i)
    {
        const int normalStyle = kStyleColorBase + i;
        const int boldStyle = kStyleColorBase + 8 + i;
        stc->StyleSetForeground(normalStyle, palettes.normal[i]);
        stc->StyleSetBold(normalStyle, false);
        stc->StyleSetForeground(boldStyle, palettes.bright[i]);
        stc->StyleSetBold(boldStyle, true);
        stc->StyleSetFont(normalStyle, defaultFont);
        stc->StyleSetFont(boldStyle, defaultFont);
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