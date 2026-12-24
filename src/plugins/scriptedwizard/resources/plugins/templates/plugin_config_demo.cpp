// Appended to generated plugin sources when "Provides configuration dialog" is enabled.
//
// Project-tab state uses ConfigManager only (no TinyXML / GetExtensionsNode in the
// plugin). Wizard-built .dylibs must not call TinyXML methods on cbProject extension
// nodes; that can crash when plugin and host disagree on where TinyXML lives.

#include <crc32.h>

#ifndef CB_PRECOMP
    #include <configmanager.h>
    #include <cbproject.h>
    #include <manager.h>
    #include <wx/checkbox.h>
    #include <wx/sizer.h>
    #include <wx/stattext.h>
#endif

namespace
{
wxString PluginDemoConfigNamespace()
{
    return wxT("[PLUGIN_NAME]");
}

// ConfigManager path segments must start with a lowercase letter (see ConfigManager::AssertPath).
wxString ProjectDemoCheckedConfigPath(const cbProject* project)
{
    if (!project)
        return wxT("/project_demo/anone/demo_checked");

    const wxString fingerprint = project->GetFilename() + wxT("|") + project->GetTitle();
    const unsigned hash = static_cast<unsigned>(wxCrc32::FromString(fingerprint));
    return wxString::Format(_T("/project_demo/p%08x/demo_checked"), hash);
}

class [PLUGIN_NAME]EnvConfigPanel : public cbConfigurationPanel
{
public:
    explicit [PLUGIN_NAME]EnvConfigPanel(wxWindow* parent)
        : m_Check(nullptr)
    {
        Create(parent, wxID_ANY);

        wxBoxSizer* root = new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this, wxID_ANY,
                                   _("Environment demo settings for this plugin.")),
                  0,
                  wxALL,
                  8);

        m_Check = new wxCheckBox(this, wxID_ANY, _("Demo checked"));
        root->Add(m_Check, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
        SetSizer(root);
        root->SetSizeHints(this);

        if (ConfigManager* cfg = Manager::Get()->GetConfigManager(PluginDemoConfigNamespace()))
            m_Check->SetValue(cfg->ReadBool(wxT("/demo_checked"), false));
    }

    wxString GetTitle() const override { return _("[PLUGIN_TITLE]"); }
    wxString GetBitmapBaseName() const override { return wxEmptyString; }

    void OnApply() override
    {
        if (!m_Check)
            return;
        if (ConfigManager* cfg = Manager::Get()->GetConfigManager(PluginDemoConfigNamespace()))
            cfg->Write(wxT("/demo_checked"), m_Check->GetValue());
    }

    void OnCancel() override {}

private:
    wxCheckBox* m_Check;
};

class [PLUGIN_NAME]ProjectConfigPanel : public cbConfigurationPanel
{
public:
    [PLUGIN_NAME]ProjectConfigPanel(wxWindow* parent, cbProject* project)
        : m_Project(project),
          m_Check(nullptr)
    {
        Create(parent, wxID_ANY);

        wxBoxSizer* root = new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this, wxID_ANY,
            _("Project demo settings (per .cbp file, stored in this plugin's config).")),
                  0,
                  wxALL,
                  8);

        m_Check = new wxCheckBox(this, wxID_ANY, _("Demo checked"));
        root->Add(m_Check, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
        SetSizer(root);
        root->SetSizeHints(this);

        if (m_Project)
        {
            if (ConfigManager* cfg = Manager::Get()->GetConfigManager(PluginDemoConfigNamespace()))
                m_Check->SetValue(cfg->ReadBool(ProjectDemoCheckedConfigPath(m_Project), false));
        }
    }

    wxString GetTitle() const override
    {
        return _("[PLUGIN_TITLE]") + wxT(" (") + _("project") + wxT(")");
    }

    wxString GetBitmapBaseName() const override { return wxEmptyString; }

    void OnApply() override
    {
        if (!m_Check || !m_Project)
            return;
        if (ConfigManager* cfg = Manager::Get()->GetConfigManager(PluginDemoConfigNamespace()))
            cfg->Write(ProjectDemoCheckedConfigPath(m_Project), m_Check->GetValue());
    }

    void OnCancel() override {}

private:
    cbProject* m_Project;
    wxCheckBox* m_Check;
};
} // namespace

cbConfigurationPanel* [PLUGIN_NAME]::GetConfigurationPanel(wxWindow* parent)
{
    return new [PLUGIN_NAME]EnvConfigPanel(parent);
}

cbConfigurationPanel* [PLUGIN_NAME]::GetProjectConfigurationPanel(wxWindow* parent,
                                                                    cbProject* project)
{
    return new [PLUGIN_NAME]ProjectConfigPanel(parent, project);
}