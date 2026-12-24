#include <sdk.h> // Code::Blocks SDK
#include <configurationpanel.h>
#include "[HEADER_FILENAME]"

#include <wx/filename.h>

// MIME demo: fictional ".cbplugdemo" extension (see MIME_PLUGIN_DEMO.txt in the project).

namespace
{
const wxChar* const DemoFileExtension = wxT("cbplugdemo");

const size_t MaxDemoDialogChars = 16000;

bool HasDemoExtension(const wxString& filename)
{
    return wxFileName(filename).GetExt().CmpNoCase(DemoFileExtension) == 0;
}

wxString ReadTextFile(const wxString& path)
{
    wxFile file(path);
    if (!file.IsOpened())
        return wxEmptyString;

    const wxFileOffset len = file.Length();
    if (len <= 0)
        return wxEmptyString;

    const size_t nbytes = static_cast<size_t>(len);
    wxCharBuffer buf(nbytes);
    if (file.Read(buf.data(), nbytes) != nbytes)
        return wxEmptyString;

    // Demo files are ASCII; interpret bytes as UTF-8 so we never show Latin-1 mojibake.
    const char* bytes = buf.data();
    wxString data = wxString::FromUTF8(bytes, nbytes);
    if (data.empty() && nbytes > 0)
        data = wxString(bytes, wxConvLocal, nbytes);

    return data;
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
    // NOTE: after this function, m_IsAttached is TRUE.
}

void [PLUGIN_NAME]::OnRelease(bool appShutDown)
{
    (void)appShutDown;
}

bool [PLUGIN_NAME]::CanHandleFile(const wxString& filename) const
{
    if (!IsAttached())
        return false;

    return HasDemoExtension(filename);
}

int [PLUGIN_NAME]::OpenFile(const wxString& filename)
{
    if (!IsAttached())
        return -1;

    if (!HasDemoExtension(filename))
        return -1;

    wxFileName fn(filename);
    if (!fn.FileExists())
    {
        cbMessageBox(_("The file does not exist:\n") + filename,
                     _("[PLUGIN_TITLE]"),
                     wxOK | wxICON_ERROR,
                     Manager::Get()->GetAppWindow());
        return -1;
    }

    wxString fileText = ReadTextFile(filename);
    if (fileText.empty() && fn.GetSize() > 0)
    {
        cbMessageBox(_("Could not read the file:\n") + filename,
                     _("[PLUGIN_TITLE]"),
                     wxOK | wxICON_ERROR,
                     Manager::Get()->GetAppWindow());
        return -1;
    }

    wxString message = _("Hello from ") + fn.GetFullName()
                       + _(" - opened by ") + _("[PLUGIN_TITLE]")
                       + wxT(" (") + wxT("[PLUGIN_NAME]") + wxT(").");

    fileText.Trim(true).Trim(false);
    if (!fileText.empty())
    {
        message << _("\n\n") << fileText;
    }

    if (message.length() > MaxDemoDialogChars)
    {
        message = message.Left(MaxDemoDialogChars)
                  + _("\n\n[... remainder omitted from dialog; file is larger than ")
                  + wxString::Format(_("%lu"), (unsigned long)MaxDemoDialogChars)
                  + _(" characters ...]");
    }

    cbMessageBox(message,
                 _("[PLUGIN_TITLE]") + wxT(" - ") + fn.GetFullName(),
                 wxOK | wxICON_INFORMATION,
                 Manager::Get()->GetAppWindow());

    return 0;
}

bool [PLUGIN_NAME]::HandlesEverything() const
{
    return false;
}