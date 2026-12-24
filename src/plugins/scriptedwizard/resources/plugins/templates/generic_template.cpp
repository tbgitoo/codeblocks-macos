#include <sdk.h> // Code::Blocks SDK
#include <configurationpanel.h>
#include <logmanager.h>
#include "[HEADER_FILENAME]"
[IF HAS_TOOLBAR]
#include <wx/artprov.h>
[ENDIF HAS_TOOLBAR]

namespace
{
[IF HAS_MENU]
const int idHelloDemoMenu = wxNewId();
[ENDIF HAS_MENU]
[IF HAS_MODULE_MENU]
const int idHelloDemoModuleMenu = wxNewId();
[ENDIF HAS_MODULE_MENU]
[IF HAS_TOOLBAR]
const int idHelloDemoTool = wxNewId();
[ENDIF HAS_TOOLBAR]

void ShowGenericHello(const wxString& via)
{
    wxString message = _("Hello from ") + wxT("[PLUGIN_NAME]")
                       + _(" (generic plugin demo via ") + via + wxT(").");
    cbMessageBox(message,
                 _("[PLUGIN_TITLE]"),
                 wxOK | wxICON_INFORMATION,
                 Manager::Get()->GetAppWindow());
}
} // namespace

// Register the plugin with Code::Blocks.
// We are using an anonymous namespace so we don't litter the global one.
namespace
{
    PluginRegistrant<[PLUGIN_NAME]> reg(_T("[PLUGIN_NAME]"));
}

[IF NEED_EVENTS]
BEGIN_EVENT_TABLE([PLUGIN_NAME], cbPlugin)
[IF HAS_MENU]
    EVT_MENU(idHelloDemoMenu, [PLUGIN_NAME]::OnHelloDemoMenu)
[ENDIF HAS_MENU]
[IF HAS_MODULE_MENU]
    EVT_MENU(idHelloDemoModuleMenu, [PLUGIN_NAME]::OnHelloDemoModuleMenu)
[ENDIF HAS_MODULE_MENU]
[IF HAS_TOOLBAR]
    EVT_TOOL(idHelloDemoTool, [PLUGIN_NAME]::OnHelloDemoTool)
[ENDIF HAS_TOOLBAR]
END_EVENT_TABLE()
[ENDIF NEED_EVENTS]

// constructor
[PLUGIN_NAME]::[PLUGIN_NAME]()
{
    // Make sure our resources are available.
    // In the generated boilerplate code we have no resources but when
    // we add some, it will be nice that this code is in place already ;)
    if(!Manager::LoadResource(_T("[PLUGIN_NAME].zip")))
    {
        NotifyMissingFile(_T("[PLUGIN_NAME].zip"));
    }
}

// destructor
[PLUGIN_NAME]::~[PLUGIN_NAME]()
{
}

void [PLUGIN_NAME]::OnAttach()
{
    // NOTE: after this function, m_IsAttached will be TRUE.
}

void [PLUGIN_NAME]::OnRelease(bool appShutDown)
{
    (void)appShutDown;
[IF HAS_MENU]
    if (!appShutDown)
        m_MenuItems.Clear();
[ENDIF HAS_MENU]
}
[IF HAS_MENU]
void [PLUGIN_NAME]::OnHelloDemoMenu(wxCommandEvent& event)
{
    (void)event;
    if (!IsAttached())
        return;
    ShowGenericHello(_("main menu"));
}

void [PLUGIN_NAME]::BuildMenu(wxMenuBar* menuBar)
{
    (void)menuBar;
    if (!IsAttached())
        return;

    const wxString path = _("&Plugins") + wxT("/[PLUGIN_NAME]/Hello demo");
    if (m_MenuItems.CreateFromString(path, idHelloDemoMenu) != idHelloDemoMenu)
    {
        if (LogManager* log = Manager::Get()->GetLogManager())
            log->LogError(_("Could not create the generic plugin demo menu item."));
    }
}
[ENDIF HAS_MENU]
[IF HAS_MODULE_MENU]
void [PLUGIN_NAME]::OnHelloDemoModuleMenu(wxCommandEvent& event)
{
    (void)event;
    if (!IsAttached())
        return;
    ShowGenericHello(_("project tree context menu"));
}

void [PLUGIN_NAME]::BuildModuleMenu(const ModuleType type, wxMenu* menu, const FileTreeData* data)
{
    (void)data;
    if (!IsAttached() || !menu || type != mtProjectManager)
        return;

    if (menu->GetMenuItemCount() > 0)
        menu->AppendSeparator();

    menu->Append(idHelloDemoModuleMenu, _("[PLUGIN_TITLE] hello demo"));
}
[ENDIF HAS_MODULE_MENU]
[IF HAS_TOOLBAR]
void [PLUGIN_NAME]::OnHelloDemoTool(wxCommandEvent& event)
{
    (void)event;
    if (!IsAttached())
        return;
    ShowGenericHello(_("toolbar"));
}

bool [PLUGIN_NAME]::BuildToolBar(wxToolBar* toolBar)
{
    if (!IsAttached() || !toolBar)
        return false;

    toolBar->AddTool(idHelloDemoTool,
                     _("Hello demo"),
                     wxArtProvider::GetBitmap(wxART_INFORMATION, wxART_TOOLBAR),
                     _("Show generic plugin hello demo"));
    return true;
}
[ENDIF HAS_TOOLBAR]