#include "terminal_session.h"

int main()
{
    TerminalSession* s = TerminalSessionFactory::CreateTerminalSession();
    TerminalSessionFactory::DestroyTerminalSession(s);
    return 0;
}

