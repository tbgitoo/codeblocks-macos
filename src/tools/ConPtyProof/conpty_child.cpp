// ConPTY proof child:
// - prints 3 numbered messages ~1s apart
// - prints a prompt without trailing newline
// - reads one input line
// - echoes the received line
// - exits with known nonzero exit code (7)

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

int main() {
  using namespace std::chrono_literals;

  std::cout << "MESSAGE 1" << std::endl;
  std::cout.flush();
  std::this_thread::sleep_for(1s);

  std::cout << "MESSAGE 2" << std::endl;
  std::cout.flush();
  std::this_thread::sleep_for(1s);

  std::cout << "MESSAGE 3" << std::endl;
  std::cout.flush();

  // Prompt intentionally has no trailing newline.
  std::cout << "PROMPT> " << std::flush;

  std::string line;
  if (!std::getline(std::cin, line)) {
    line = "";
  }

  std::cout << "ECHO: " << line << std::endl;
  return 7;
}

