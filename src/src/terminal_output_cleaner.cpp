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