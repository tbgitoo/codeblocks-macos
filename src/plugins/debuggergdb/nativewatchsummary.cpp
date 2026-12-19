/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * Contained std::string ABI knowledge for watch summaries.
 * Apple libc++ (__rep_ / __data_) and MinGW libstdc++ (_M_dataplus / _M_p).
 * Keep those layout names in this translation unit only.
 */

#include "sdk.h"
#ifndef CB_PRECOMP
    #include <wx/string.h>
#endif

#include "nativewatchsummary.h"

namespace
{

bool IsStdVectorType(const wxString &type);
wxString ExtractVectorElementType(const wxString &type);

wxString ChildValue(const cb::shared_ptr<cbWatch> &child)
{
    wxString value;
    if (child)
        child->GetValue(value);
    return value;
}

cb::shared_ptr<cbWatch> FindDirectChild(const cb::shared_ptr<cbWatch> &parent, const wxString &name)
{
    if (!parent)
        return cb::shared_ptr<cbWatch>();
    return parent->FindChild(name);
}

cb::shared_ptr<cbWatch> FindNamedDescendantDepth(const cb::shared_ptr<cbWatch> &root,
                                                 const wxString &name,
                                                 int depthLeft)
{
    if (!root || depthLeft < 0)
        return cb::shared_ptr<cbWatch>();

    cb::shared_ptr<cbWatch> direct = FindDirectChild(root, name);
    if (direct)
        return direct;

    if (depthLeft == 0)
        return cb::shared_ptr<cbWatch>();

    for (int i = 0; i < root->GetChildCount(); ++i)
    {
        cb::shared_ptr<cbWatch> child = root->GetChild(i);
        cb::shared_ptr<cbWatch> nested = FindNamedDescendantDepth(child, name, depthLeft - 1);
        if (nested)
            return nested;
    }
    return cb::shared_ptr<cbWatch>();
}

/** Search direct children, then a few levels into `[n]` / unnamed nodes. */
cb::shared_ptr<cbWatch> FindNamedDescendant(const cb::shared_ptr<cbWatch> &root, const wxString &name)
{
    return FindNamedDescendantDepth(root, name, 4);
}

bool IsAppleLibcxxStringType(const wxString &type)
{
    wxString t = type;
    t.Trim(true);
    t.Trim(false);
    if (t.empty())
        return false;

    // Strip common reference / const decorations used by GDB.
    while (t.EndsWith(wxT("&")) || t.EndsWith(wxT("*")))
    {
        t.RemoveLast();
        t.Trim(true);
    }
    if (t.StartsWith(wxT("const ")))
        t = t.Mid(6);
    t.Trim(true);
    t.Trim(false);

    if (t == wxT("std::__1::string") || t == wxT("std::string"))
        return true;

    if (t.StartsWith(wxT("std::__1::basic_string<char")))
        return true;
    if (t.StartsWith(wxT("std::basic_string<char")))
        return true;

    return false;
}

bool HasAppleLibcxxStringFingerprint(const cb::shared_ptr<GDBWatch> &watch)
{
    // Unique enough for Apple libc++ basic_string dumps observed with bundled GDB.
    const bool hasEndian =
        FindNamedDescendant(watch, wxT("static __endian_factor"))
        || FindNamedDescendant(watch, wxT("__endian_factor"));
    const bool hasNpos =
        FindNamedDescendant(watch, wxT("static npos"))
        || FindNamedDescendant(watch, wxT("npos"));
    const bool hasRep = static_cast<bool>(FindNamedDescendant(watch, wxT("__rep_")));
    return hasEndian && hasNpos && hasRep;
}

bool TypeAllowsAppleLibcxxString(const cb::shared_ptr<GDBWatch> &watch)
{
    wxString type;
    watch->GetType(type);
    type.Trim(true);
    type.Trim(false);

    if (HasAppleLibcxxStringFingerprint(watch))
    {
        if (type.empty() || IsAppleLibcxxStringType(type))
            return true;
        // Expression watches like listetypen[i] sometimes keep the container type.
        if (IsStdVectorType(type))
            return true;
        return false;
    }

    if (!type.empty())
        return IsAppleLibcxxStringType(type);

    return false;
}

bool ParseLeadingInteger(const wxString &raw, unsigned long long &out)
{
    wxString s = raw;
    s.Trim(true);
    s.Trim(false);
    if (s.empty())
        return false;

    // Forms: "8", "8 '\b'", "0 '\000'", "23 '\027'"
    size_t i = 0;
    while (i < s.length() && (s[i] == wxT(' ') || s[i] == wxT('\t')))
        ++i;
    if (i >= s.length() || !wxIsdigit(s[i]))
        return false;

    unsigned long long value = 0;
    while (i < s.length() && wxIsdigit(s[i]))
    {
        value = value * 10ull + static_cast<unsigned long long>(s[i] - wxT('0'));
        ++i;
    }
    out = value;
    return true;
}

bool ParseIsLongFlag(const wxString &raw, bool &isLong)
{
    wxString s = raw;
    s.Trim(true);
    s.Trim(false);
    if (s.empty())
        return false;

    if (s.CmpNoCase(wxT("true")) == 0 || s == wxT("1") || s.StartsWith(wxT("1 ")))
    {
        isLong = true;
        return true;
    }
    if (s.CmpNoCase(wxT("false")) == 0 || s == wxT("0") || s.StartsWith(wxT("0 ")))
    {
        isLong = false;
        return true;
    }

    unsigned long long n = 0;
    if (!ParseLeadingInteger(s, n))
        return false;
    isLong = (n != 0);
    return true;
}

/** Decode one GDB/C string escape starting at *pos (which points at '\\'). Advances *pos past it. */
bool DecodeEscape(const wxString &src, size_t &pos, wxChar &out)
{
    if (pos >= src.length() || src[pos] != wxT('\\'))
        return false;
    ++pos;
    if (pos >= src.length())
        return false;

    const wxChar c = src[pos++];
    switch (c)
    {
        case wxT('a'): out = wxT('\a'); return true;
        case wxT('b'): out = wxT('\b'); return true;
        case wxT('f'): out = wxT('\f'); return true;
        case wxT('n'): out = wxT('\n'); return true;
        case wxT('r'): out = wxT('\r'); return true;
        case wxT('t'): out = wxT('\t'); return true;
        case wxT('v'): out = wxT('\v'); return true;
        case wxT('\\'): out = wxT('\\'); return true;
        case wxT('\''): out = wxT('\''); return true;
        case wxT('"'): out = wxT('"'); return true;
        case wxT('0'):
        case wxT('1'):
        case wxT('2'):
        case wxT('3'):
        case wxT('4'):
        case wxT('5'):
        case wxT('6'):
        case wxT('7'):
        {
            --pos; // re-read first digit
            unsigned value = 0;
            int digits = 0;
            while (digits < 3 && pos < src.length()
                   && src[pos] >= wxT('0') && src[pos] <= wxT('7'))
            {
                value = (value << 3) + static_cast<unsigned>(src[pos] - wxT('0'));
                ++pos;
                ++digits;
            }
            out = static_cast<wxChar>(value & 0xff);
            return true;
        }
        case wxT('x'):
        {
            if (pos >= src.length())
                return false;
            unsigned value = 0;
            int digits = 0;
            while (digits < 2 && pos < src.length() && wxIsxdigit(src[pos]))
            {
                const wxChar h = src[pos++];
                value <<= 4;
                if (h >= wxT('0') && h <= wxT('9'))
                    value += static_cast<unsigned>(h - wxT('0'));
                else if (h >= wxT('a') && h <= wxT('f'))
                    value += 10u + static_cast<unsigned>(h - wxT('a'));
                else
                    value += 10u + static_cast<unsigned>(h - wxT('A'));
                ++digits;
            }
            if (digits == 0)
                return false;
            out = static_cast<wxChar>(value & 0xff);
            return true;
        }
        default:
            out = c;
            return true;
    }
}

bool ParseOneGdbCharLiteral(const wxString &src, size_t &pos, wxChar &out)
{
    while (pos < src.length() && (src[pos] == wxT(' ') || src[pos] == wxT('\t')))
        ++pos;
    if (pos >= src.length() || src[pos] != wxT('\''))
        return false;
    ++pos;
    if (pos >= src.length())
        return false;

    if (src[pos] == wxT('\\'))
    {
        if (!DecodeEscape(src, pos, out))
            return false;
    }
    else
    {
        out = src[pos++];
    }

    if (pos >= src.length() || src[pos] != wxT('\''))
        return false;
    ++pos;
    return true;
}

/** GDB prints a run of the same character as `'x' <repeats 15 times>`. Count is the total. */
bool ParseGdbRepeatCount(const wxString &src, size_t &pos, unsigned long long &count)
{
    const size_t save = pos;
    while (pos < src.length() && (src[pos] == wxT(' ') || src[pos] == wxT('\t')))
        ++pos;

    const wxString marker = wxT("<repeats ");
    if (src.Mid(pos, marker.length()) != marker)
    {
        pos = save;
        count = 1;
        return true;
    }

    pos += marker.length();
    if (pos >= src.length() || !wxIsdigit(src[pos]))
    {
        pos = save;
        return false;
    }

    unsigned long long n = 0;
    while (pos < src.length() && wxIsdigit(src[pos]))
    {
        n = n * 10ull + static_cast<unsigned long long>(src[pos] - wxT('0'));
        ++pos;
    }

    const wxString tail = wxT(" times>");
    if (n == 0 || src.Mid(pos, tail.length()) != tail)
    {
        pos = save;
        return false;
    }
    pos += tail.length();
    count = n;
    return true;
}

/** `'x' <repeats N times>` sequences. A repeat longer than the string is accepted only as NUL padding. */
bool ExtractPayloadFromGdbRepeats(const wxString &src, size_t pos, size_t expectedLen, wxString &payload)
{
    payload.clear();
    payload.reserve(expectedLen);

    while (payload.length() < expectedLen)
    {
        wxChar c = 0;
        if (!ParseOneGdbCharLiteral(src, pos, c))
            return false;

        unsigned long long count = 1;
        if (!ParseGdbRepeatCount(src, pos, count))
            return false;

        const unsigned long long need = static_cast<unsigned long long>(expectedLen - payload.length());
        const unsigned long long take = count < need ? count : need;
        for (unsigned long long i = 0; i < take; ++i)
            payload.Append(c);

        if (take < count)
        {
            if (c != wxT('\0'))
                return false;
            break;
        }

        while (pos < src.length() && (src[pos] == wxT(' ') || src[pos] == wxT('\t')))
            ++pos;
        if (pos < src.length() && src[pos] == wxT(','))
        {
            ++pos;
            continue;
        }
        break;
    }

    return payload.length() == expectedLen;
}

/** Extract character payload from a GDB data field; require exactly expectedLen decoded chars. */
bool ExtractPayloadFromGdbDataField(const wxString &rawField, size_t expectedLen, wxString &payload)
{
    wxString s = rawField;
    s.Trim(true);
    s.Trim(false);
    if (s.empty())
        return false;

    size_t pos = 0;
    if (s.length() > 2 && s[0] == wxT('0') && (s[1] == wxT('x') || s[1] == wxT('X')))
    {
        pos = 2;
        while (pos < s.length() && wxIsxdigit(s[pos]))
            ++pos;
        while (pos < s.length() && (s[pos] == wxT(' ') || s[pos] == wxT('\t')))
            ++pos;
    }

    if (pos < s.length() && s[pos] == wxT('\''))
        return ExtractPayloadFromGdbRepeats(s, pos, expectedLen, payload);

    if (pos >= s.length() || s[pos] != wxT('"'))
        return false;
    ++pos;

    payload.clear();
    payload.reserve(expectedLen);

    while (pos < s.length() && payload.length() < expectedLen)
    {
        const wxChar c = s[pos];
        if (c == wxT('"'))
            break;
        if (c == wxT('\\'))
        {
            wxChar decoded = 0;
            if (!DecodeEscape(s, pos, decoded))
                return false;
            payload.Append(decoded);
            continue;
        }
        payload.Append(c);
        ++pos;
    }

    if (payload.length() != expectedLen)
        return false;

    return true;
}

wxString FormatWatchStringValue(const wxString &payload)
{
    wxString out;
    out.Alloc(payload.length() + 2);
    out.Append(wxT('"'));
    for (size_t i = 0; i < payload.length(); ++i)
    {
        const wxChar c = payload[i];
        switch (c)
        {
            case wxT('\\'): out += wxT("\\\\"); break;
            case wxT('"'):  out += wxT("\\\""); break;
            case wxT('\0'): out += wxT("\\0"); break;
            case wxT('\n'): out += wxT("\\n"); break;
            case wxT('\r'): out += wxT("\\r"); break;
            case wxT('\t'): out += wxT("\\t"); break;
            default:
                if (c < 32 || c == 127)
                    out += wxString::Format(wxT("\\%03o"), static_cast<unsigned>(c) & 0xffu);
                else
                    out.Append(c);
                break;
        }
    }
    out.Append(wxT('"'));
    return out;
}

bool TryAppleLibcxxStringSummary(const cb::shared_ptr<GDBWatch> &watch, wxString &summary)
{
    if (!TypeAllowsAppleLibcxxString(watch))
        return false;

    cb::shared_ptr<cbWatch> rep = FindNamedDescendant(watch, wxT("__rep_"));
    if (!rep)
        return false;

    cb::shared_ptr<cbWatch> shortRep = FindDirectChild(rep, wxT("__s"));
    cb::shared_ptr<cbWatch> longRep = FindDirectChild(rep, wxT("__l"));
    if (!shortRep || !longRep)
        return false;

    cb::shared_ptr<cbWatch> shortIsLongNode = FindDirectChild(shortRep, wxT("__is_long_"));
    if (!shortIsLongNode)
        return false;

    bool isLong = false;
    if (!ParseIsLongFlag(ChildValue(shortIsLongNode), isLong))
        return false;

    cb::shared_ptr<cbWatch> active = isLong ? longRep : shortRep;
    cb::shared_ptr<cbWatch> sizeNode = FindDirectChild(active, wxT("__size_"));
    cb::shared_ptr<cbWatch> dataNode = FindDirectChild(active, wxT("__data_"));
    if (!sizeNode || !dataNode)
        return false;

    unsigned long long size = 0;
    if (!ParseLeadingInteger(ChildValue(sizeNode), size))
        return false;

    if (size > 64ull * 1024ull * 1024ull)
        return false;

    wxString payload;
    if (!ExtractPayloadFromGdbDataField(ChildValue(dataNode), static_cast<size_t>(size), payload))
        return false;

    summary = FormatWatchStringValue(payload);
    return true;
}

wxString StripTypeDecorations(wxString type)
{
    type.Trim(true);
    type.Trim(false);
    while (type.EndsWith(wxT("&")) || type.EndsWith(wxT("*")))
    {
        type.RemoveLast();
        type.Trim(true);
    }
    if (type.StartsWith(wxT("const ")))
        type = type.Mid(6);
    type.Trim(true);
    type.Trim(false);
    return type;
}

bool IsLibstdcxxCharStringType(const wxString &type)
{
    const wxString t = StripTypeDecorations(type);
    if (t.empty())
        return false;
    if (t == wxT("std::string") || t == wxT("std::__cxx11::string"))
        return true;
    if (t.StartsWith(wxT("std::basic_string<char")))
        return true;
    if (t.StartsWith(wxT("std::__cxx11::basic_string<char")))
        return true;
    return false;
}

cb::shared_ptr<cbWatch> FindLibstdcxxPointer(const cb::shared_ptr<GDBWatch> &watch)
{
    cb::shared_ptr<cbWatch> dataplus = FindDirectChild(watch, wxT("_M_dataplus"));
    if (!dataplus)
        dataplus = FindNamedDescendant(watch, wxT("_M_dataplus"));
    if (!dataplus)
        return cb::shared_ptr<cbWatch>();

    cb::shared_ptr<cbWatch> pointer = FindDirectChild(dataplus, wxT("_M_p"));
    if (!pointer)
        pointer = FindNamedDescendant(dataplus, wxT("_M_p"));
    return pointer;
}

bool HasLibstdcxxStringFingerprint(const cb::shared_ptr<GDBWatch> &watch)
{
    // _M_dataplus._M_p plus the length is the stable cxx11 layout.
    // The local-buffer union is optional: GDB often omits it on a struct field.
    if (!FindLibstdcxxPointer(watch))
        return false;
    return static_cast<bool>(FindNamedDescendant(watch, wxT("_M_string_length")));
}

bool TypeAllowsLibstdcxxString(const cb::shared_ptr<GDBWatch> &watch)
{
    wxString type;
    watch->GetType(type);
    type.Trim(true);
    type.Trim(false);

    if (HasLibstdcxxStringFingerprint(watch))
    {
        if (type.empty() || IsLibstdcxxCharStringType(type))
            return true;
        // Expression watches like listetypen[0] / listetypen[i] may still carry vector type.
        if (IsStdVectorType(type))
            return true;
        return false;
    }

    if (!type.empty())
        return IsLibstdcxxCharStringType(type);

    return false;
}

/** MinGW / libstdc++ cxx11 basic_string<char>. Local buffer holds at most 15 characters. */
bool TryLibstdcxxStringSummary(const cb::shared_ptr<GDBWatch> &watch, wxString &summary)
{
    if (!TypeAllowsLibstdcxxString(watch))
        return false;

    cb::shared_ptr<cbWatch> pointer = FindLibstdcxxPointer(watch);
    cb::shared_ptr<cbWatch> lengthNode = FindNamedDescendant(watch, wxT("_M_string_length"));
    if (!pointer || !lengthNode)
        return false;

    unsigned long long size = 0;
    if (!ParseLeadingInteger(ChildValue(lengthNode), size))
        return false;
    if (size > 64ull * 1024ull * 1024ull)
        return false;

    if (size == 0)
    {
        summary = wxT("\"\"");
        return true;
    }

    // _S_local_capacity for char. Longer strings live on the heap, at _M_p.
    const unsigned long long localCapacity = 15;
    cb::shared_ptr<cbWatch> localBuf = FindNamedDescendant(watch, wxT("_M_local_buf"));

    wxString payload;
    bool got = false;
    if (size <= localCapacity && localBuf)
        got = ExtractPayloadFromGdbDataField(ChildValue(localBuf), static_cast<size_t>(size), payload);
    if (!got)
        got = ExtractPayloadFromGdbDataField(ChildValue(pointer), static_cast<size_t>(size), payload);
    if (!got)
        return false;

    summary = FormatWatchStringValue(payload);
    return true;
}

bool ParseGdbPointer(const wxString &raw, unsigned long long &out)
{
    wxString s = raw;
    s.Trim(true);
    s.Trim(false);
    const size_t sp = s.find_first_of(wxT(" \t<("));
    if (sp != wxString::npos)
        s = s.Left(sp);
    if (!s.StartsWith(wxT("0x")) && !s.StartsWith(wxT("0X")))
        return false;

    unsigned long long value = 0;
    const wxChar* p = s.wc_str() + 2;
    if (!*p)
        return false;
    while (*p)
    {
        wxChar c = *p++;
        int digit = -1;
        if (c >= wxT('0') && c <= wxT('9'))
            digit = c - wxT('0');
        else if (c >= wxT('a') && c <= wxT('f'))
            digit = 10 + c - wxT('a');
        else if (c >= wxT('A') && c <= wxT('F'))
            digit = 10 + c - wxT('A');
        else
            return false;
        value = (value << 4) + static_cast<unsigned long long>(digit);
    }
    out = value;
    return true;
}

bool IsStdVectorType(const wxString &type)
{
    return type.Contains(wxT("vector<")) || type.Contains(wxT("vector <"));
}

wxString ExtractVectorElementType(const wxString &type)
{
    wxString t = StripTypeDecorations(type);
    if (t.empty())
        return wxEmptyString;

    static const wxChar* const needles[] = {
        wxT("std::__1::vector<"),
        wxT("std::__cxx11::vector<"),
        wxT("std::vector<"),
    };

    size_t argStart = wxString::npos;
    for (const wxChar* needle : needles)
    {
        const int pos = t.Find(needle);
        if (pos == wxNOT_FOUND)
            continue;
        const size_t start = static_cast<size_t>(pos) + wxString(needle).length();
        if (argStart == wxString::npos || start < argStart)
            argStart = start;
    }
    if (argStart == wxString::npos)
        return wxEmptyString;

    int depth = 1;
    for (size_t i = argStart; i < t.length(); ++i)
    {
        const wxChar c = t[i];
        if (c == wxT('<'))
            ++depth;
        else if (c == wxT('>'))
        {
            --depth;
            if (depth == 0)
            {
                wxString elem = t.Mid(argStart, i - argStart);
                elem.Trim(true);
                elem.Trim(false);
                return elem;
            }
        }
        else if (c == wxT(',') && depth == 1)
        {
            wxString elem = t.Mid(argStart, i - argStart);
            elem.Trim(true);
            elem.Trim(false);
            return elem;
        }
    }
    return wxEmptyString;
}

size_t VectorElementSizeBytes(const wxString &elemType)
{
    wxString e = StripTypeDecorations(elemType);
    if (e.empty())
        return 0;

    if (e == wxT("bool") || e == wxT("char") || e == wxT("signed char") || e == wxT("unsigned char"))
        return 1;
    if (e == wxT("short") || e == wxT("unsigned short"))
        return 2;
    if (e == wxT("wchar_t"))
        return sizeof(wchar_t);
    if (e == wxT("int") || e == wxT("unsigned int") || e == wxT("float"))
        return 4;
    if (e == wxT("long") || e == wxT("unsigned long") || e == wxT("double")
        || e == wxT("long long") || e == wxT("unsigned long long"))
        return 8;
    if (e.EndsWith(wxT("*")) || e.EndsWith(wxT(" *")))
        return sizeof(void*);

    return 0;
}

wxString FormatVectorSummary(const wxString &elemType, unsigned long long size,
                             unsigned long long capacity, bool showCapacity)
{
    wxString label;
    if (!elemType.empty())
        label.Printf(wxT("std::vector<%s>"), elemType.c_str());
    else
        label = wxT("std::vector");

    if (showCapacity && capacity != size)
        return wxString::Format(wxT("%s [%llu] (capacity %llu)"),
                                label,
                                static_cast<unsigned long long>(size),
                                static_cast<unsigned long long>(capacity));
    return wxString::Format(wxT("%s [%llu]"), label, static_cast<unsigned long long>(size));
}

wxString FormatVectorElementCountSummary(const cb::shared_ptr<GDBWatch> &watch,
                                         unsigned long long size,
                                         const wxString &elemType,
                                         unsigned long long capacity,
                                         bool showCapacity)
{
    wxString symbol;
    if (watch)
    {
        watch->GetSymbol(symbol);
        symbol.Trim(true);
        symbol.Trim(false);
    }

    wxString et = elemType;
    et.Trim(true);
    et.Trim(false);

    if (!symbol.empty() && !et.empty())
    {
        if (showCapacity && capacity != size)
        {
            return wxString::Format(
                wxT("%s [%llu elements of type %s] (capacity %llu)"),
                symbol,
                static_cast<unsigned long long>(size),
                et,
                static_cast<unsigned long long>(capacity));
        }
        return wxString::Format(wxT("%s [%llu elements of type %s]"),
                                symbol,
                                static_cast<unsigned long long>(size),
                                et);
    }

    if (!symbol.empty())
    {
        return wxString::Format(wxT("%s [%llu elements]"),
                                symbol,
                                static_cast<unsigned long long>(size));
    }

    return FormatVectorSummary(et, size, capacity, showCapacity);
}

bool HasAppleLibcxxVectorFingerprint(const cb::shared_ptr<GDBWatch> &watch)
{
    return static_cast<bool>(FindNamedDescendant(watch, wxT("__begin_")))
        && static_cast<bool>(FindNamedDescendant(watch, wxT("__end_")));
}

bool HasLibstdcxxVectorFingerprint(const cb::shared_ptr<GDBWatch> &watch)
{
    return static_cast<bool>(FindNamedDescendant(watch, wxT("_M_start")))
        && static_cast<bool>(FindNamedDescendant(watch, wxT("_M_finish")));
}

bool TypeAllowsStdVectorSummary(const cb::shared_ptr<GDBWatch> &watch)
{
    if (HasLibstdcxxStringFingerprint(watch) || HasAppleLibcxxStringFingerprint(watch))
        return false;

    wxString type;
    watch->GetType(type);
    type.Trim(true);
    type.Trim(false);
    if (!type.empty())
        return IsStdVectorType(type);
    return HasAppleLibcxxVectorFingerprint(watch) || HasLibstdcxxVectorFingerprint(watch);
}

bool TryVectorSummaryFromPointers(const cb::shared_ptr<GDBWatch> &watch,
                                  const cb::shared_ptr<cbWatch> &beginNode,
                                  const cb::shared_ptr<cbWatch> &endNode,
                                  const cb::shared_ptr<cbWatch> &capNode,
                                  wxString &summary)
{
    if (!TypeAllowsStdVectorSummary(watch) || !beginNode || !endNode)
        return false;

    unsigned long long begin = 0;
    unsigned long long end = 0;
    if (!ParseGdbPointer(ChildValue(beginNode), begin) || !ParseGdbPointer(ChildValue(endNode), end))
        return false;
    if (end < begin)
        return false;

    const unsigned long long bytes = end - begin;

    wxString type;
    watch->GetType(type);
    const wxString elemType = ExtractVectorElementType(type);
    const size_t elemSize = VectorElementSizeBytes(elemType);
    if (elemSize == 0)
        return false;

    if (bytes % elemSize != 0)
        return false;

    const unsigned long long size = bytes / elemSize;

    unsigned long long capacity = size;
    bool showCapacity = false;
    if (capNode)
    {
        unsigned long long capPtr = 0;
        if (ParseGdbPointer(ChildValue(capNode), capPtr) && capPtr >= begin)
        {
            const unsigned long long capBytes = capPtr - begin;
            if (capBytes % elemSize == 0)
            {
                capacity = capBytes / elemSize;
                showCapacity = true;
            }
        }
    }

    summary = FormatVectorElementCountSummary(watch, size, elemType, capacity, showCapacity);
    return true;
}

bool TryAppleLibcxxVectorSummary(const cb::shared_ptr<GDBWatch> &watch, wxString &summary)
{
    return TryVectorSummaryFromPointers(
        watch,
        FindNamedDescendant(watch, wxT("__begin_")),
        FindNamedDescendant(watch, wxT("__end_")),
        FindNamedDescendant(watch, wxT("__cap_")),
        summary);
}

bool TryLibstdcxxVectorSummary(const cb::shared_ptr<GDBWatch> &watch, wxString &summary)
{
    return TryVectorSummaryFromPointers(
        watch,
        FindNamedDescendant(watch, wxT("_M_start")),
        FindNamedDescendant(watch, wxT("_M_finish")),
        FindNamedDescendant(watch, wxT("_M_end_of_storage")),
        summary);
}

wxString FormatVectorSummaryFromGdbSize(const cb::shared_ptr<GDBWatch> &watch, unsigned long long size)
{
    wxString type;
    watch->GetType(type);
    const wxString elemType = ExtractVectorElementType(type);
    return FormatVectorElementCountSummary(watch, size, elemType, size, false);
}

wxString RefineWhatisForIndexedExpressionImpl(const wxString &symbol, const wxString &whatisType)
{
    wxString sym = symbol;
    sym.Trim(true);
    sym.Trim(false);
    wxString t = whatisType;
    t.Trim(true);
    t.Trim(false);
    if (sym.empty() || t.empty() || !IsStdVectorType(t))
        return t;

    const int lb = sym.Find(wxT('['));
    const int rb = sym.Find(wxT(']'));
    if (lb == wxNOT_FOUND || rb == wxNOT_FOUND || rb <= lb)
        return t;

    const wxString elem = ExtractVectorElementType(t);
    return elem.empty() ? t : elem;
}

} // namespace

bool VectorWatchNeedsWhatisForSummary(cb::shared_ptr<GDBWatch> watch)
{
    if (!watch)
        return true;
    wxString type;
    watch->GetType(type);
    type.Trim(true);
    type.Trim(false);
    return ExtractVectorElementType(type).empty();
}

bool ParseGdbLeadingInteger(const wxString &raw, unsigned long long &out)
{
    wxString s = raw;
    s.Trim(true);
    s.Trim(false);
    if (s.StartsWith(wxT("$")))
    {
        const size_t eq = s.find(wxT('='));
        if (eq != wxString::npos)
        {
            s = s.Mid(eq + 1);
            s.Trim(true);
            s.Trim(false);
        }
    }
    return ParseLeadingInteger(s, out);
}

bool IsWatchValueStillRawGdbAggregate(cb::shared_ptr<GDBWatch> watch)
{
    if (!watch)
        return false;
    wxString v;
    watch->GetValue(v);
    v.Trim(true);
    v.Trim(false);
    return v.empty() || (!v.empty() && v[0] == wxT('{'));
}

bool WantGdbVectorElementCount(cb::shared_ptr<GDBWatch> watch)
{
    if (!watch)
        return false;
    if (!HasAppleLibcxxVectorFingerprint(watch) && !HasLibstdcxxVectorFingerprint(watch))
        return false;

    wxString type;
    watch->GetType(type);
    type.Trim(true);
    type.Trim(false);
    if (!type.empty() && !IsStdVectorType(type))
        return false;

    const wxString elem = ExtractVectorElementType(type);
    if (!elem.empty() && VectorElementSizeBytes(elem) != 0)
        return false;
    return true;
}

void SetGdbVectorElementCountSummary(cb::shared_ptr<GDBWatch> watch, unsigned long long size)
{
    if (!watch)
        return;
    watch->SetValue(FormatVectorSummaryFromGdbSize(watch, size));
}

bool TryNativeWatchSummary(cb::shared_ptr<GDBWatch> watch)
{
    if (!watch)
        return false;

    bool applied = false;

    // The watch node is reused across stops, so its value may still be the
    // previous summary. A successful extract already matches _M_string_length,
    // including when the new text is shorter. A truncated GDB dump fails the
    // extract and leaves the current value alone.
    wxString summary;
    if (TryAppleLibcxxStringSummary(watch, summary)
        || TryLibstdcxxStringSummary(watch, summary)
        || TryAppleLibcxxVectorSummary(watch, summary)
        || TryLibstdcxxVectorSummary(watch, summary))
    {
        wxString existing;
        watch->GetValue(existing);
        if (existing != summary)
        {
            watch->SetValue(summary);
            applied = true;
        }
    }

    for (int i = 0; i < watch->GetChildCount(); ++i)
    {
        cb::shared_ptr<GDBWatch> child =
            cb::static_pointer_cast<GDBWatch>(watch->GetChild(i));
        if (TryNativeWatchSummary(child))
            applied = true;
    }

    return applied;
}

wxString RefineWhatisForIndexedExpression(const wxString &symbol, const wxString &whatisType)
{
    return RefineWhatisForIndexedExpressionImpl(symbol, whatisType);
}
