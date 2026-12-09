#include "terminal_output_cleaner.h"

#include <cstring>
#include <sstream>

void TerminalOutputCleaner::Reset()
{
    m_state = State::Normal;
    m_csiBytes = 0;
    m_oscBytes = 0;
}

void TerminalOutputCleaner::AbortSequence()
{
    m_state = State::Normal;
    m_csiBytes = 0;
    m_oscBytes = 0;
}

void TerminalOutputCleaner::FeedByte(unsigned char byte, std::string& out)
{
    switch (m_state)
    {
        case State::Normal:
            if (byte == 0x1B)
                m_state = State::Escape;
            else
                out.push_back(static_cast<char>(byte));
            break;

        case State::Escape:
            if (byte == '[')
            {
                m_state = State::Csi;
                m_csiBytes = 0;
            }
            else if (byte == ']')
            {
                m_state = State::Osc;
                m_oscBytes = 0;
            }
            else
            {
                /* ESC + one final byte (or unknown introducer); do not display either byte. */
                m_state = State::Normal;
            }
            break;

        case State::Csi:
            if (byte == 0x1B)
            {
                m_state = State::Escape;
                m_csiBytes = 0;
                break;
            }
            if (byte >= 0x40 && byte <= 0x7E)
            {
                AbortSequence();
                break;
            }
            ++m_csiBytes;
            break;

        case State::Osc:
            if (byte == 0x07)
            {
                AbortSequence();
                break;
            }
            if (byte == 0x1B)
            {
                m_state = State::OscEscape;
                break;
            }
            ++m_oscBytes;
            break;

        case State::OscEscape:
            if (byte == '\\')
                AbortSequence();
            else
            {
                m_state = State::Osc;
                ++m_oscBytes;
            }
            break;
    }
}

std::string TerminalOutputCleaner::ProcessBytes(const std::string& chunk)
{
    return ProcessBytes(chunk.data(), chunk.size());
}

std::string TerminalOutputCleaner::ProcessBytes(const char* data, std::size_t len)
{
    std::string out;
    if (!data || len == 0)
        return out;

    out.reserve(len);
    for (std::size_t i = 0; i < len; ++i)
        FeedByte(static_cast<unsigned char>(data[i]), out);
    return out;
}

namespace
{
bool ExpectEq(const std::string& got, const std::string& want, const char* label, std::string* failure)
{
    if (got == want)
        return true;
    if (failure)
    {
        std::ostringstream os;
        os << label << ": got [" << got << "] want [" << want << "]";
        *failure = os.str();
    }
    return false;
}

std::string RunChunks(TerminalOutputCleaner& cleaner, const char* parts[], std::size_t count)
{
    std::string acc;
    for (std::size_t i = 0; i < count; ++i)
        acc += cleaner.ProcessBytes(parts[i], std::strlen(parts[i]));
    return acc;
}

bool ChunkInvariant(const std::string& input, const char* label, std::string* failure)
{
    TerminalOutputCleaner wholeCleaner;
    const std::string want = wholeCleaner.ProcessBytes(input);

    for (std::size_t split = 1; split < input.size(); ++split)
    {
        TerminalOutputCleaner splitCleaner;
        std::string got = splitCleaner.ProcessBytes(input.data(), split);
        got += splitCleaner.ProcessBytes(input.data() + split, input.size() - split);
        if (got != want)
        {
            if (failure)
            {
                std::ostringstream os;
                os << label << " chunk split @" << split << ": got [" << got << "] want [" << want << "]";
                *failure = os.str();
            }
            return false;
        }
    }
    return true;
}
} // namespace

bool TerminalOutputCleaner::RunSelfTests(std::string* failure)
{
    TerminalOutputCleaner cleaner;
    std::string got;

    got = cleaner.ProcessBytes("plain text\r\n");
    if (!ExpectEq(got, "plain text\r\n", "plain", failure))
        return false;

    got = cleaner.ProcessBytes("\x1b[2J");
    if (!ExpectEq(got, "", "ESC[2J", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[H");
    if (!ExpectEq(got, "", "ESC[H", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[m");
    if (!ExpectEq(got, "", "ESC[m", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[?25l");
    if (!ExpectEq(got, "", "ESC[?25l", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[?9001h");
    if (!ExpectEq(got, "", "ESC[?9001h", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[?1004h");
    if (!ExpectEq(got, "", "ESC[?1004h", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[2J\x1b[H\x1b[?25h");
    if (!ExpectEq(got, "", "multiple", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("Hi\x1b[2Jthere");
    if (!ExpectEq(got, "Hithere", "surrounding", failure))
        return false;

    cleaner.Reset();
    {
        const char* parts[] = { "\x1b[", "?25", "lHello" };
        got = RunChunks(cleaner, parts, 3);
        if (!ExpectEq(got, "Hello", "split CSI", failure))
            return false;
    }

    cleaner.Reset();
    cleaner.ProcessBytes("\x1b[?25");
    cleaner.Reset();
    got = cleaner.ProcessBytes("after");
    if (!ExpectEq(got, "after", "reset after partial", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("line\rmore");
    if (!ExpectEq(got, "line\rmore", "cr preserved", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("a\bb");
    if (!ExpectEq(got, "a\bb", "backspace preserved", failure))
        return false;

    cleaner.Reset();
    const char utf8[] = "caf\xe2\x82\xac";
    got = cleaner.ProcessBytes(utf8, sizeof(utf8) - 1);
    if (!ExpectEq(got, std::string(utf8, sizeof(utf8) - 1), "unicode", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b]0;title\x07visible");
    if (!ExpectEq(got, "visible", "OSC BEL", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b]0;title\x1b\\tail");
    if (!ExpectEq(got, "tail", "OSC ST", failure))
        return false;

    cleaner.Reset();
    got = cleaner.ProcessBytes("\x1b[?\x1b[2Jok");
    if (!ExpectEq(got, "ok", "malformed recovery", failure))
        return false;

    cleaner.Reset();
    {
        std::string huge = "\x1b[";
        huge.append(300, '0');
        huge += 'J';
        got = cleaner.ProcessBytes(huge);
        if (!ExpectEq(got, "", "long CSI", failure))
            return false;
    }

    cleaner.Reset();
    got = cleaner.ProcessBytes("C:\\build\\app.exe\r\n\x1b[2Joutput");
    if (!ExpectEq(got, "C:\\build\\app.exe\r\noutput", "executable path", failure))
        return false;

    /* ConPTY startup batch + application text (chunk invariance). */
    {
        const std::string conptyStartup =
            "\x1b[?9001h\x1b[?1004h\x1b[?25l\x1b[2J\x1b[m\x1b[Hcout line\n";
        if (!ChunkInvariant(conptyStartup, "conpty startup+text", failure))
            return false;
        cleaner.Reset();
        if (!ExpectEq(cleaner.ProcessBytes(conptyStartup), "cout line\n", "conpty batch output", failure))
            return false;
    }

    /* Every split position for each observed ConPTY CSI (single-sequence invariance). */
    {
        const char* sequences[] = {
            "\x1b[?9001h",
            "\x1b[?1004h",
            "\x1b[?25l",
            "\x1b[2J",
            "\x1b[m",
            "\x1b[H",
        };
        for (const char* seq : sequences)
        {
            if (!ChunkInvariant(std::string(seq), seq, failure))
                return false;
        }
    }

    /* CSI split immediately after ESC and after '['. */
    cleaner.Reset();
    {
        const char* parts[] = { "\x1b", "[2Jtail" };
        got = RunChunks(cleaner, parts, 2);
        if (!ExpectEq(got, "tail", "split after ESC", failure))
            return false;
    }
    cleaner.Reset();
    {
        const char* parts[] = { "\x1b[", "2Jtail" };
        got = RunChunks(cleaner, parts, 2);
        if (!ExpectEq(got, "tail", "split after CSI open", failure))
            return false;
    }

    /* OSC split before BEL and on ST backslash boundary. */
    cleaner.Reset();
    {
        got = cleaner.ProcessBytes("\x1b]0;title");
        const char bel = '\x07';
        got += cleaner.ProcessBytes(&bel, 1);
        got += cleaner.ProcessBytes("after", 5);
        if (!ExpectEq(got, "after", "OSC split before BEL", failure))
            return false;
    }
    cleaner.Reset();
    {
        const char* parts[] = { "\x1b]0;title", "\x1b\\", "after" };
        got = RunChunks(cleaner, parts, 3);
        if (!ExpectEq(got, "after", "OSC ST in one chunk", failure))
            return false;
    }
    cleaner.Reset();
    {
        const char* parts[] = { "\x1b]0;title", "\x1b", "\\after" };
        got = RunChunks(cleaner, parts, 3);
        if (!ExpectEq(got, "after", "OSC split ESC before ST backslash", failure))
            return false;
    }

    /* Documented recovery: incomplete CSI then digit-only cout is swallowed until a final byte. */
    cleaner.Reset();
    cleaner.ProcessBytes("\x1b[");
    got = cleaner.ProcessBytes("42\n");
    if (!ExpectEq(got, "", "stuck CSI swallows digit-only (documented)", failure))
        return false;
    got = cleaner.ProcessBytes("H");
    if (!ExpectEq(got, "", "letter terminates CSI without emitting itself", failure))
        return false;
    got = cleaner.ProcessBytes("ello");
    if (!ExpectEq(got, "ello", "text after CSI final byte", failure))
        return false;

    /* Unterminated OSC swallows following text until BEL (expected, not a split bug). */
    cleaner.Reset();
    cleaner.ProcessBytes("\x1b]0;incomplete");
    got = cleaner.ProcessBytes("hidden");
    if (!ExpectEq(got, "", "OSC swallows until terminator", failure))
        return false;
    {
        const char belVis[] = { '\x07', 'v', 'i', 's', 'i', 'b', 'l', 'e', '\0' };
        got = cleaner.ProcessBytes(belVis);
        if (!ExpectEq(got, "visible", "OSC ends on BEL", failure))
            return false;
    }

    /* kMaxCsiBytes / kMaxOscBytes are not enforced — unbounded param run still strips. */
    cleaner.Reset();
    {
        std::string unboundedOsc = "\x1b]";
        unboundedOsc.append(5000, 'x');
        unboundedOsc.push_back('\x07');
        unboundedOsc += "ok";
        if (!ChunkInvariant(unboundedOsc, "long OSC", failure))
            return false;
        cleaner.Reset();
        got = cleaner.ProcessBytes(unboundedOsc);
        if (!ExpectEq(got, "ok", "long OSC trailing text", failure))
            return false;
    }

    /* Plain text chunk invariance at arbitrary splits. */
    if (!ChunkInvariant("Hello, cout!\r\n", "plain chunk invariant", failure))
        return false;

    return true;
}

#if defined(TERMINAL_OUTPUT_CLEANER_TEST_MAIN)
#include <cstdio>
int main()
{
    std::string failure;
    if (!TerminalOutputCleaner::RunSelfTests(&failure))
    {
        std::fprintf(stderr, "TerminalOutputCleaner self-test failed: %s\n", failure.c_str());
        return 1;
    }
    return 0;
}
#endif