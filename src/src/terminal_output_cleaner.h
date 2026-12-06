#ifndef TERMINAL_OUTPUT_CLEANER_H
#define TERMINAL_OUTPUT_CLEANER_H

#include <cstddef>
#include <string>

/** Strips ANSI/VT control sequences from a UTF-8 byte stream (presentation only). */
class TerminalOutputCleaner
{
public:
    void Reset();

    std::string ProcessBytes(const std::string& chunk);
    std::string ProcessBytes(const char* data, std::size_t len);

    /** Runs built-in unit checks; returns true on success. */
    static bool RunSelfTests(std::string* failure = nullptr);

private:
    enum class State
    {
        Normal,
        Escape,
        Csi,
        Osc,
        OscEscape
    };

    State m_state = State::Normal;
    unsigned m_csiBytes = 0;
    unsigned m_oscBytes = 0;

    static constexpr unsigned kMaxCsiBytes = 256;
    static constexpr unsigned kMaxOscBytes = 4096;

    void FeedByte(unsigned char byte, std::string& out);
    void AbortSequence();
};

#endif // TERMINAL_OUTPUT_CLEANER_H