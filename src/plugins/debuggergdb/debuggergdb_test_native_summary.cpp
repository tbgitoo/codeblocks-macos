#include "debuggergdb_test_common.h"
#include "parsewatchvalue.h"
#include "nativewatchsummary.h"

namespace
{

/** Apple libc++ short-string GDB dump (ALTERNATE_STRING_LAYOUT), synthetic but ABI-faithful. */
wxString MakeShortLibcxxDump(const wxString &gdbDataField, const wxString &sizeField,
                             const wxString &isLongField = wxT("0 '\\000'"))
{
    return wxT("{static __endian_factor = 1, {__rep_ = {__s = {__data_ = ")
         + gdbDataField
         + wxT(", __size_ = ") + sizeField
         + wxT(", __is_long_ = ") + isLongField
         + wxT("}, __l = {__data_ = 0x0, __size_ = 0, __cap_ = 0, __is_long_ = 0}}, __alloc_ = {}}, ")
           wxT("static npos = 18446744073709551615}");
}

wxString MakeLongLibcxxDump(const wxString &gdbDataField, const wxString &sizeField)
{
    return wxT("{static __endian_factor = 1, {__rep_ = {__s = {__data_ = \"\", __size_ = 0 '\\000', ")
           wxT("__is_long_ = 1 '\\001'}, __l = {__data_ = ")
         + gdbDataField
         + wxT(", __size_ = ") + sizeField
         + wxT(", __cap_ = 47, __is_long_ = 1}}, __alloc_ = {}}, ")
           wxT("static npos = 18446744073709551615}");
}

wxString ParentValue(const cb::shared_ptr<GDBWatch> &w)
{
    wxString v;
    w->GetValue(v);
    return v;
}

wxString ChildValue(const cb::shared_ptr<cbWatch> &child)
{
    wxString value;
    if (child)
        child->GetValue(value);
    return value;
}

} // namespace

SUITE(NativeWatchSummaryLibcxxString)
{

TEST(OrdinaryShortString_W1)
{
    const wxString dump = MakeShortLibcxxDump(
        wxT("\"12583934\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""),
        wxT("8 '\\b'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"12583934\""), ParentValue(w));
    CHECK(w->GetChildCount() > 0); // raw children preserved
}

TEST(EmptyString_W2)
{
    const wxString dump = MakeShortLibcxxDump(
        wxT("\"\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""),
        wxT("0 '\\000'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w)); // fingerprint path (no type)
    CHECK_EQUAL(wxT("\"\""), ParentValue(w));
}

TEST(Spaces_W3)
{
    const wxString dump = MakeShortLibcxxDump(wxT("\"hello world\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""),
                                             wxT("11 '\\v'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"hello world\""), ParentValue(w));
}

TEST(VeryShortSSO_W11)
{
    const wxString dump = MakeShortLibcxxDump(wxT("\"a\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""),
                                             wxT("1 '\\001'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"a\""), ParentValue(w));
}

TEST(SSOBoundary22_W12)
{
    wxString data = wxT("\"");
    for (int i = 0; i < 22; ++i)
        data += wxT('x');
    data += wxT("\\000\"");
    const wxString dump = MakeShortLibcxxDump(data, wxT("22 '\\026'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"xxxxxxxxxxxxxxxxxxxxxx\""), ParentValue(w));
}

TEST(LongHeap23_W13)
{
    wxString content;
    for (int i = 0; i < 23; ++i)
        content += wxT('y');
    const wxString dump = MakeLongLibcxxDump(wxT("0x1000 \"") + content + wxT("\""), wxT("23"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"yyyyyyyyyyyyyyyyyyyyyyy\""), ParentValue(w));
}

TEST(EmbeddedNul_W14)
{
    // Seven characters: a b c NUL d e f — must not truncate to "abc"
    const wxString dump = MakeShortLibcxxDump(
        wxT("\"abc\\000def\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""),
        wxT("7 '\\a'"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"abc\\0def\""), ParentValue(w));
}

TEST(DeclineUnrecognisedLayout_W7)
{
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, wxT("{x = 1, y = 2}")));
    CHECK(!TryNativeWatchSummary(w));
    CHECK(ParentValue(w).empty());
    CHECK(w->GetChildCount() > 0);
}

TEST(DeclineWrongType)
{
    const wxString dump = MakeShortLibcxxDump(wxT("\"hello\\000\""), wxT("5"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("int"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(!TryNativeWatchSummary(w));
}

TEST(ScalarsUntouched_W6)
{
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("i")));
    w->SetType(wxT("int"));
    CHECK(ParseGDBWatchValue(w, wxT("42")));
    CHECK(!TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("42"), ParentValue(w));
}

TEST(UnrelatedAggregateUntouched)
{
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("p")));
    CHECK(ParseGDBWatchValue(w, wxT("{a = 5, b = 7}")));
    CHECK(!TryNativeWatchSummary(w));
    CHECK(ParentValue(w).empty());
}

TEST(TruncatedLongDataDeclines)
{
    // size claims 23 but GDB only printed 5 characters
    const wxString dump = MakeLongLibcxxDump(wxT("0x1000 \"yyyyy\""), wxT("23"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(!TryNativeWatchSummary(w));
}

TEST(BasicStringCharTypeAccepted)
{
    const wxString dump = MakeShortLibcxxDump(wxT("\"hi\\000\""), wxT("2"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__1::basic_string<char, std::__1::char_traits<char>, std::__1::allocator<char> >"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"hi\""), ParentValue(w));
}

} // SUITE

/** MinGW libstdc++ cxx11 dumps, captured from GDB 16.2 / GCC 14.2. */
SUITE(NativeWatchSummaryLibstdcxxString)
{

wxString LibstdcxxDump(const wxString &pointerField, const wxString &lengthField,
                       const wxString &localField)
{
    return wxT("{_M_dataplus = {<std::allocator<char>> = {<std::__new_allocator<char>> = {<No data fields>}, <No data fields>}, _M_p = ")
         + pointerField
         + wxT("}, _M_string_length = ") + lengthField
         + wxT(", {_M_local_buf = ") + localField
         + wxT(", _M_allocated_capacity = 16}}");
}

TEST(ShortStringShownOnParent)
{
    const wxString dump = LibstdcxxDump(wxT("0x5ffe40 \"19403\""), wxT("5"),
                                        wxT("\"19403\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"19403\""), ParentValue(w));
    CHECK(w->GetChildCount() > 0);
}

TEST(EmptyString)
{
    const wxString dump = LibstdcxxDump(wxT("0x5ffe20 \"\""), wxT("0"),
                                        wxT("\"\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"\""), ParentValue(w));
}

TEST(LocalRepeats)
{
    const wxString dump = LibstdcxxDump(wxT("0x5ffde0 'x' <repeats 15 times>"), wxT("15"),
                                        wxT("'x' <repeats 15 times>"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"xxxxxxxxxxxxxxx\""), ParentValue(w));
}

TEST(HeapRepeats)
{
    const wxString dump = LibstdcxxDump(wxT("0xd77eb0 'y' <repeats 16 times>"), wxT("16"),
                                        wxT("\"\\020\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    wxString expect = wxT("\"");
    expect.Append(wxT('y'), 16);
    expect += wxT("\"");
    CHECK_EQUAL(expect, ParentValue(w));
}

TEST(EmbeddedNulUsesLocalBuffer)
{
    const wxString dump = LibstdcxxDump(wxT("0x5ffda0 \"abc\""), wxT("7"),
                                        wxT("\"abc\\000def\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"abc\\0def\""), ParentValue(w));
}

TEST(TruncatedHeapDeclines)
{
    const wxString dump = LibstdcxxDump(wxT("0xd77eb0 \"yyyyy\""), wxT("16"),
                                        wxT("\"\\020\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("std::string"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(!TryNativeWatchSummary(w));
    CHECK(ParentValue(w).empty());
}

TEST(WrongTypeDeclines)
{
    const wxString dump = LibstdcxxDump(wxT("0x5ffe40 \"19403\""), wxT("5"),
                                        wxT("\"19403\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("a")));
    w->SetType(wxT("int"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(!TryNativeWatchSummary(w));
}

TEST(IndexedVectorElement_VectorTypeStillSummarizes)
{
    const wxString vectorType =
        wxT("std::vector<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >, std::allocator<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > > >");
    const wxString dump = LibstdcxxDump(wxT("0x5ffe40 \"listety\""), wxT("8"),
                                        wxT("\"listety\\000\\000\\000\\000\\000\\000\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("listetypen[0]")));
    w->SetType(vectorType);
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"listety\""), ParentValue(w));
}

TEST(RefineWhatisForIndexedExpression)
{
    const wxString vectorType =
        wxT("std::vector<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > >");
    const wxString elem =
        wxT("std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >");
    CHECK_EQUAL(elem, RefineWhatisForIndexedExpression(wxT("listetypen[i]"), vectorType));
    CHECK_EQUAL(elem, RefineWhatisForIndexedExpression(wxT("listetypen[0]"), vectorType));
    CHECK_EQUAL(vectorType, RefineWhatisForIndexedExpression(wxT("listetypen"), vectorType));
}

TEST(StringFieldInsideStruct)
{
    const wxString field = LibstdcxxDump(wxT("0xf2927ffb10 \"blublua\""), wxT("7"),
                                         wxT("\"blublua\\000\\000\\000\\000\\000\\000\\000\\000\""));
    const wxString dump = wxT("{name = ") + field + wxT(", age = 5}");
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("spongebob")));
    w->SetType(wxT("Character"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK(ParentValue(w).empty());

    cb::shared_ptr<cbWatch> name = w->FindChild(wxT("name"));
    CHECK(name);
    CHECK_EQUAL(wxT("\"blublua\""), ChildValue(name));
    CHECK(name->GetChildCount() > 0);
}

TEST(EllipsisOnStringFieldIsReplaced)
{
    const wxString field = LibstdcxxDump(wxT("0xf2927ffb10 \"blublua\""), wxT("7"),
                                         wxT("\"blublua\\000\\000\\000\\000\\000\\000\\000\\000\""));
    const wxString dump = wxT("{name = ") + field + wxT("}");
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("spongebob")));
    CHECK(ParseGDBWatchValue(w, dump));

    cb::shared_ptr<cbWatch> name = w->FindChild(wxT("name"));
    CHECK(name);
    name->SetValue(wxT("\"...\""));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"blublua\""), ChildValue(name));
    CHECK(name->GetChildCount() > 0);
}

TEST(ShorterReassignmentUpdatesSummary)
{
    const wxString firstField = LibstdcxxDump(wxT("0xf2927ffb10 \"spongebob\""), wxT("9"),
                                              wxT("\"spongebob\\000\\000\\000\\000\\000\\000\""));
    const wxString secondField = LibstdcxxDump(wxT("0x8ad55ff850 \"blublua\""), wxT("7"),
                                               wxT("\"blublua\\000\\000\\000\\000\\000\\000\\000\\000\""));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("spongebob")));
    CHECK(ParseGDBWatchValue(w, wxT("{name = ") + firstField + wxT("}")));
    CHECK(TryNativeWatchSummary(w));

    cb::shared_ptr<cbWatch> name = w->FindChild(wxT("name"));
    CHECK(name);
    CHECK_EQUAL(wxT("\"spongebob\""), ChildValue(name));

    // Same watch node, next stop. The child keeps its old summary until this pass.
    CHECK(ParseGDBWatchValue(w, wxT("{name = ") + secondField + wxT("}")));
    CHECK(TryNativeWatchSummary(w));
    name = w->FindChild(wxT("name"));
    CHECK(name);
    CHECK_EQUAL(wxT("\"blublua\""), ChildValue(name));
    CHECK(name->GetChildCount() > 0);
}

TEST(EmptyQuotesOnStringFieldAreReplaced)
{
    const wxString field = LibstdcxxDump(wxT("0xc82dfff9c0 \"blublua\""), wxT("7"),
                                         wxT("\"blublua\\000\\000\\000\\000\\000\\000\\000\\000\""));
    const wxString dump = wxT("{name = ") + field + wxT("}");
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("spongebob")));
    CHECK(ParseGDBWatchValue(w, dump));

    cb::shared_ptr<cbWatch> name = w->FindChild(wxT("name"));
    CHECK(name);
    name->SetValue(wxT("\"\""));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"blublua\""), ChildValue(name));
    CHECK(name->GetChildCount() > 0);
}

TEST(StringFieldWithoutLocalBuffer)
{
    const wxString dump =
        wxT("{name = {_M_dataplus = {_M_p = 0xc82dfff9c0 \"blublua\"}, _M_string_length = 7}}");
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("spongebob")));
    CHECK(ParseGDBWatchValue(w, dump));

    cb::shared_ptr<cbWatch> name = w->FindChild(wxT("name"));
    CHECK(name);
    name->SetValue(wxT("\"...\""));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("\"blublua\""), ChildValue(name));
}

TEST(StringFieldInsideNestedStruct)
{
    const wxString field = LibstdcxxDump(wxT("0x1 \"hello\""), wxT("5"),
                                         wxT("\"hello\\000\\000\\000\\000\\000\\000\\000\\000\\000\\000\""));
    const wxString dump = wxT("{person = {name = ") + field + wxT("}}");
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("scene")));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));

    cb::shared_ptr<cbWatch> person = w->FindChild(wxT("person"));
    CHECK(person);
    CHECK(ChildValue(person).empty());
    cb::shared_ptr<cbWatch> name = person->FindChild(wxT("name"));
    CHECK(name);
    CHECK_EQUAL(wxT("\"hello\""), ChildValue(name));
    CHECK(name->GetChildCount() > 0);
}

} // SUITE

SUITE(NativeWatchSummaryVector)
{

wxString MakeAppleVectorDump(const wxString &begin, const wxString &end, const wxString &cap)
{
    return wxString::Format(
        wxT("{__begin_ = %s, __end_ = %s, __cap_ = %s, __alloc_ = {}}"),
        begin.c_str(), end.c_str(), cap.c_str());
}

TEST(IntVector_SummaryFromPointers)
{
    const wxString dump = MakeAppleVectorDump(wxT("0x1000"), wxT("0x1010"), wxT("0x1020"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("nums")));
    w->SetType(wxT("std::__1::vector<int, std::__1::allocator<int> >"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(TryNativeWatchSummary(w));
    CHECK_EQUAL(wxT("nums [4 elements of type int] (capacity 8)"), ParentValue(w));
    CHECK(w->GetChildCount() > 0);
}

TEST(CustomVector_WantsGdbSize)
{
    const wxString dump = MakeAppleVectorDump(wxT("0xc04c00000"), wxT("0xc0c083890"), wxT("0xc0e800000"));
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("locations")));
    w->SetType(wxT("std::vector<location>"));
    CHECK(ParseGDBWatchValue(w, dump));
    CHECK(!TryNativeWatchSummary(w));
    CHECK(WantGdbVectorElementCount(w));
    CHECK(IsWatchValueStillRawGdbAggregate(w));

    SetGdbVectorElementCountSummary(w, 450);
    CHECK_EQUAL(wxT("locations [450 elements of type location]"), ParentValue(w));
}

TEST(VectorElementCountFormatting_UsesSymbolWhenNoType)
{
    cb::shared_ptr<GDBWatch> w(new GDBWatch(wxT("locations")));
    SetGdbVectorElementCountSummary(w, 12);
    CHECK_EQUAL(wxT("locations [12 elements]"), ParentValue(w));
}

} // SUITE
