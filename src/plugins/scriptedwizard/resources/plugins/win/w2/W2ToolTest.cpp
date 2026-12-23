#include <sdk.h>
#include <logmanager.h>
#include "W2ToolTest.h"

namespace
{
    PluginRegistrant<W2ToolTest> reg(_T("W2ToolTest"));
}

W2ToolTest::W2ToolTest()
{
    if (!Manager::LoadResource(_T("W2ToolTest.zip")))
        NotifyMissingFile(_T("W2ToolTest.zip"));
}

W2ToolTest::~W2ToolTest()
{
}

void W2ToolTest::OnAttach()
{
    if (Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->Log(_T("W2_E2_PLUGIN_ATTACHED"));
}

void W2ToolTest::OnRelease(bool /*appShutDown*/)
{
}

int W2ToolTest::Execute()
{
    if (Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->Log(_T("W2_E2_EXECUTE_OK"));
    return 0;
}