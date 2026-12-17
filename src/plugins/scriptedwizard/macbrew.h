/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * v3.0 M2–M6: locate Homebrew, revalidate one executable, read its prefix,
 * query one formula, show a two-button dialog, and install one formula after consent.
 * The helper does not know SFML headers, library names, or SFML 2 versus 3.
 */

#ifndef MACBREW_H
#define MACBREW_H

#include <wx/string.h>

#if defined(__WXMAC__)

// A saved path is only a location hint. Every probe runs --version again.
enum MacBrewAccess
{
    MacBrewNotPresent = 0,
    MacBrewPresentUnusable = 1,
    MacBrewWorks = 2
};

struct MacBrewProbe
{
    int access;
    wxString executable;
    wxString versionOutput;
    wxString errorOutput;
    long versionExit;
    wxString prefix;
    long prefixExit;
    bool savedPathMissing;

    MacBrewProbe()
        : access(MacBrewNotPresent),
          versionExit(-1),
          prefixExit(-1),
          savedPathMissing(false)
    {}
};

// wantPrefix runs "brew --prefix" only after --version has succeeded.
MacBrewProbe ProbeMacBrew(bool wantPrefix);

// Revalidate this executable only. Does not read or write the saved path.
MacBrewProbe ProbeMacBrewPath(const wxString& executable, bool wantPrefix);

// One report string for the wizard. This is not a general brew command API.
wxString FormatMacBrewProbe(const MacBrewProbe& probe);

// Two labelled buttons plus Cancel. Returns 1, 2, or 0. Does not run brew.
int MacBrewChoice(const wxString& message, const wxString& firstLabel, const wxString& secondLabel);

// Result of {brew, "--prefix", "--installed", formula}. Not a general argv result.
enum MacBrewFormulaState
{
    MacBrewFormulaRejected = 0,          // token refused; brew was not started
    MacBrewFormulaBrewUnavailable = 1,   // locate or --version failed; formula was not queried
    MacBrewFormulaMissing = 2,           // exit 1 and Homebrew's "not installed" error
    MacBrewFormulaInstalled = 3,         // exit 0 and one directory line
    MacBrewFormulaFailed = 4             // any other exit, including a name Homebrew does not know
};

struct MacBrewFormulaQuery
{
    int brewAccess;
    wxString executable;
    wxString formula;
    long queryExit;
    int state;
    wxString prefix;
    wxString errorOutput;

    MacBrewFormulaQuery()
        : brewAccess(MacBrewNotPresent),
          queryExit(-1),
          state(MacBrewFormulaRejected)
    {}
};

// Revalidates brew, then queries one formula. A failed --version does not become "missing".
MacBrewFormulaQuery QueryMacBrewFormula(const wxString& formula);

wxString FormatMacBrewFormula(const MacBrewFormulaQuery& query);

// One formula, after the caller-supplied button. Not a general brew command.
struct MacBrewInstallResult
{
    bool launched;
    bool cancelled;
    bool passwordPrompt;
    long exitCode;
    bool success;
    wxString output;

    MacBrewInstallResult()
        : launched(false),
          cancelled(false),
          passwordPrompt(false),
          exitCode(-1),
          success(false)
    {}
};

// Consent first. Cancel before launch does not start brew.
// Success is only a finished process whose exit code is 0.
MacBrewInstallResult InstallMacBrewFormula(const wxString& formula,
                                           const wxString& explanation,
                                           const wxString& confirmLabel);

wxString FormatMacBrewInstall(const MacBrewInstallResult& result);

// v4.10 M2: osx-cross/avr tap and formula trust (allowlisted in macbrew.cpp only).
enum MacBrewTapState
{
    MacBrewTapRejected = 0,
    MacBrewTapBrewUnavailable = 1,
    MacBrewTapNotPresent = 2,
    MacBrewTapPresent = 3,
    MacBrewTapFailed = 4
};

struct MacBrewTapQuery
{
    int brewAccess;
    wxString executable;
    wxString tap;
    int state;
    wxString errorOutput;

    MacBrewTapQuery()
        : brewAccess(MacBrewNotPresent),
          state(MacBrewTapRejected)
    {}
};

MacBrewTapQuery QueryMacBrewTap(const wxString& tap);

wxString FormatMacBrewTap(const MacBrewTapQuery& query);

MacBrewInstallResult AddMacBrewTap(const wxString& tap,
                                   const wxString& explanation,
                                   const wxString& confirmLabel);

enum MacBrewTrustState
{
    MacBrewTrustRejected = 0,
    MacBrewTrustBrewUnavailable = 1,
    MacBrewTrustTrusted = 2,
    MacBrewTrustNotTrusted = 3,
    MacBrewTrustFailed = 4
};

struct MacBrewTrustQuery
{
    int brewAccess;
    wxString executable;
    wxString formula;
    int state;
    wxString errorOutput;

    MacBrewTrustQuery()
        : brewAccess(MacBrewNotPresent),
          state(MacBrewTrustRejected)
    {}
};

MacBrewTrustQuery QueryMacBrewFormulaTrusted(const wxString& formula);

wxString FormatMacBrewTrust(const MacBrewTrustQuery& query);

MacBrewInstallResult TrustMacBrewFormula(const wxString& formula,
                                         const wxString& explanation,
                                         const wxString& confirmLabel);

// Resolve osx-cross/avr/avr-gcc to the tap-qualified trust name (e.g. …/avr-gcc@9).
enum MacBrewAvrGccResolveState
{
    MacBrewAvrGccResolveRejected = 0,
    MacBrewAvrGccResolveBrewUnavailable = 1,
    MacBrewAvrGccResolveFailed = 2,
    MacBrewAvrGccResolveOk = 3
};

struct MacBrewAvrGccResolve
{
    int brewAccess;
    wxString executable;
    wxString installFormula;
    wxString resolvedFormula;
    int state;
    wxString errorOutput;

    MacBrewAvrGccResolve()
        : brewAccess(MacBrewNotPresent),
          state(MacBrewAvrGccResolveRejected)
    {}
};

MacBrewAvrGccResolve QueryMacBrewAvrGccResolvedFormula();

wxString FormatMacBrewAvrGccResolve(const MacBrewAvrGccResolve& query);

#endif // __WXMAC__

#endif // MACBREW_H
