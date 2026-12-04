// gdb_attach_inferior:
// - runs inside ConPTY
// - reads line-oriented commands from stdin
// - prints READY, then responds to:
//   PING  -> PONG
//   BREAK -> calls TestBreakpoint(), then prints BREAK_DONE
//   EXIT  -> prints EXITING and exits(0)
//
// Designed so Windows GDB can attach to this inferior PID and stop at TestBreakpoint().

#include <iostream>
#include <string>

// Must be visible to native Windows GDB. Keep stable name and prevent inlining.
extern "C" __attribute__((noinline)) void TestBreakpoint()
{
    volatile int x = 0;
    // Small, deterministic work so GDB has something obvious to stop at.
    for (int i = 0; i < 128; ++i)
        x += i;
    (void)x;
}

static std::string TrimTrailingCR(std::string s)
{
    if (!s.empty() && s.back() == '\r')
        s.pop_back();
    return s;
}

int main()
{
    std::cout << "READY" << std::endl;
    std::cout.flush();

    std::string line;
    while (std::getline(std::cin, line)) {
        line = TrimTrailingCR(line);

        if (line == "PING") {
            std::cout << "PONG" << std::endl;
            std::cout.flush();
        }
        else if (line == "BREAK") {
            TestBreakpoint();
            std::cout << "BREAK_DONE" << std::endl;
            std::cout.flush();
        }
        else if (line == "EXIT") {
            std::cout << "EXITING" << std::endl;
            std::cout.flush();
            return 0;
        }
        else {
            std::cout << "UNKNOWN" << std::endl;
            std::cout.flush();
        }
    }

    // EOF: treat as clean exit.
    return 0;
}

