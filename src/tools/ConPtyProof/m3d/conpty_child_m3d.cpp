// ConPTY proof child (M3D):
// - prints a READY marker and flushes
// - stays alive without producing further output
// - terminates only via the parent (TerminateProcess), not voluntarily

#include <chrono>
#include <iostream>
#include <thread>

int main() {
  using namespace std::chrono_literals;

  std::cout << "READY" << std::endl;
  std::cout.flush();

  // Stay alive long enough for the parent to terminate the process while the
  // ConPTY reader may be blocked in ReadFile().
  for (;;) {
    std::this_thread::sleep_for(1s);
  }
}
