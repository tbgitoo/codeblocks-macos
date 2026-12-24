#include <sdk.h> // Code::Blocks SDK
#include <configurationpanel.h>
#include <filefilters.h>
#include "[HEADER_FILENAME]"

#include <wx/artprov.h>
#include <wx/textdlg.h>

namespace
{
const int WizardIndex = 0;

const wxChar* const HelloMainSource =
    wxT("#include <iostream>\n"
        "\n"
        "int main()\n"
        "{\n"
        "    std::cout << \"Hello world!\" << std::endl;\n"
        "    return 0;\n"
        "}\n");

bool WriteTextFile(const wxString& path, const wxString& contents)
{
    wxFile file(path, wxFile::write);
    if (!file.IsOpened())
        return false;
    return file.Write(contents);
}

cbProject* CreateHelloWorldProject(wxWindow* parent, wxString* createdFilename)
{
    const wxString defaultName = wxT("[PLUGIN_NAME]_hello");
    wxString folder = ChooseDirectory(parent,
                                      _("Select the folder for the new project"),
                                      wxEmptyString,
                                      wxEmptyString,
                                      false,
                                      true);
    if (folder.empty())
        return nullptr;

    wxTextEntryDialog nameDlg(parent,
                              _("Project name (a .cbp file and sources will be created in the folder above):"),
                              _("New project"),
                              defaultName);
    if (nameDlg.ShowModal() != wxID_OK)
        return nullptr;

    wxString projectName = nameDlg.GetValue();
    projectName.Trim(true).Trim(false);
    if (projectName.empty())
    {
        cbMessageBox(_("The project name cannot be empty."), _("Error"), wxICON_ERROR, parent);
        return nullptr;
    }

    const wxString projectDir = UnixFilename(folder + wxFILE_SEP_PATH + projectName);
    if (!CreateDirRecursively(projectDir))
    {
        cbMessageBox(_("Could not create the project directory:\n") + projectDir,
                     _("Error"),
                     wxICON_ERROR,
                     parent);
        return nullptr;
    }

    const wxString projectFile = UnixFilename(projectDir + wxFILE_SEP_PATH + projectName
                                            + FileFilters::CODEBLOCKS_DOT_EXT);
    cbProject* project = Manager::Get()->GetProjectManager()->NewProject(projectFile);
    if (!project)
        return nullptr;

    project->SetTitle(projectName);

    ProjectBuildTarget* target = nullptr;
    if (project->GetBuildTargetsCount() > 0)
        target = project->GetBuildTarget(0);
    else
        target = project->AddBuildTarget(wxT("Debug"));

    if (!target)
        return nullptr;

    target->SetTitle(wxT("Debug"));
    target->SetTargetType(ttConsoleOnly);
    target->SetObjectOutput(UnixFilename(wxT("obj") + wxString(wxFILE_SEP_PATH) + wxT("Debug")
                                         + wxString(wxFILE_SEP_PATH)));
    const wxString exePath = UnixFilename(wxT("bin") + wxString(wxFILE_SEP_PATH) + wxT("Debug")
                                          + wxString(wxFILE_SEP_PATH) + projectName
                                          + FileFilters::EXECUTABLE_DOT_EXT);
    CreateDirRecursively(wxFileName(exePath).GetPath());
    CreateDirRecursively(target->GetObjectOutput());
    target->SetOutputFilename(exePath);

    const wxString mainPath = UnixFilename(projectDir + wxFILE_SEP_PATH + wxT("main.cpp"));
    if (!WriteTextFile(mainPath, HelloMainSource))
    {
        cbMessageBox(_("Could not write main.cpp:\n") + mainPath, _("Error"), wxICON_ERROR, parent);
        return nullptr;
    }

    wxArrayInt targets;
    targets.Add(0);
    if (Manager::Get()->GetProjectManager()->AddFileToProject(mainPath, project, targets) != 1)
    {
        cbMessageBox(_("Could not add main.cpp to the project."), _("Error"), wxICON_ERROR, parent);
        return nullptr;
    }

    Manager::Get()->GetProjectManager()->SaveProject(project);

    if (createdFilename)
        *createdFilename = projectFile;

    return project;
}
} // namespace

// Register the plugin with Code::Blocks.
// We are using an anonymous namespace so we don't litter the global one.
namespace
{
    PluginRegistrant<[PLUGIN_NAME]> reg(_T("[PLUGIN_NAME]"));
}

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
    if (!m_Bitmap.IsOk())
    {
        m_Bitmap = wxArtProvider::GetBitmap(wxART_NORMAL_FILE, wxART_OTHER, wxSize(32, 32));
    }
}

void [PLUGIN_NAME]::OnRelease(bool appShutDown)
{
    (void)appShutDown;
}

int [PLUGIN_NAME]::GetCount() const
{
    return 1;
}

TemplateOutputType [PLUGIN_NAME]::GetOutputType(int index) const
{
    if (index != WizardIndex)
        return totProject;
    return totProject;
}

wxString [PLUGIN_NAME]::GetTitle(int index) const
{
    if (index != WizardIndex)
        return wxEmptyString;
    return _("[PLUGIN_TITLE]");
}

wxString [PLUGIN_NAME]::GetDescription(int index) const
{
    if (index != WizardIndex)
        return wxEmptyString;
    return _("[PLUGIN_DESCRIPTION]");
}

wxString [PLUGIN_NAME]::GetCategory(int index) const
{
    if (index != WizardIndex)
        return wxEmptyString;
    return _("Console");
}

const wxBitmap& [PLUGIN_NAME]::GetBitmap(int index) const
{
    (void)index;
    return m_Bitmap;
}

wxString [PLUGIN_NAME]::GetScriptFilename(int index) const
{
    (void)index;
    return wxEmptyString;
}

CompileTargetBase* [PLUGIN_NAME]::Launch(int index, wxString* createdFilename)
{
    if (!IsAttached())
        return nullptr;

    if (index != WizardIndex)
        return nullptr;

    wxWindow* parent = Manager::Get()->GetAppWindow();
    return CreateHelloWorldProject(parent, createdFilename);
}