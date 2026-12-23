/***************************************************************
 * W2 runtime verification tool plugin (maintainer-only).
 **************************************************************/

#ifndef W2TOOLTEST_H
#define W2TOOLTEST_H

#include <wx/wxprec.h>
#ifndef WX_PRECOMP
    #include <wx/wx.h>
#endif

#include <cbplugin.h>

class W2ToolTest : public cbToolPlugin
{
    public:
        W2ToolTest();
        virtual ~W2ToolTest();
        virtual void OnAttach();
        virtual void OnRelease(bool appShutDown);
        virtual int GetConfigurationGroup() const { return cgUnknown; }
        virtual int Execute();
};

#endif