///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/diff_engine.h
// Description: line/char differences (Myers, linear space), unified diff,
//              patch parsing and applying
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

#ifndef _WXM_DIFF_ENGINE_H_
#define _WXM_DIFF_ENGINE_H_

#include <wx/string.h>
#include <vector>

namespace wxm
{
namespace diff
{

// a range of lines that differ: a0..a0+an in A is replaced by b0..b0+bn in B
struct Hunk
{
	int a0, an, b0, bn;
	Hunk(int a, int na, int b, int nb): a0(a), an(na), b0(b), bn(nb) {}
};

struct Options
{
	bool ignoreWhitespace;
	bool ignoreCase;
	Options(): ignoreWhitespace(false), ignoreCase(false) {}
};

// changedA[i] / changedB[j]: the element is not part of the longest common
// subsequence; returns false if the comparison was cut short (too expensive)
bool DiffSequences(const std::vector<int>& a, const std::vector<int>& b,
                   std::vector<bool>& changedA, std::vector<bool>& changedB);

std::vector<Hunk> DiffLines(const std::vector<wxString>& a, const std::vector<wxString>& b,
                            const Options& opt, bool* complete = nullptr);

// characters of a and b that differ (for highlighting inside changed lines)
void DiffChars(const wxString& a, const wxString& b, std::vector<bool>& changedA, std::vector<bool>& changedB);

// text <-> lines; newline is the first newline found ("\n" if none),
// eolAtEnd tells whether the text ends with a newline
void SplitLines(const wxString& text, std::vector<wxString>& lines, wxString& newline, bool& eolAtEnd);
wxString JoinLines(const std::vector<wxString>& lines, const wxString& newline, bool eolAtEnd);

// unified diff (diff -u / git diff format)
wxString UnifiedDiff(const std::vector<wxString>& a, bool eolA, const wxString& labelA,
                     const std::vector<wxString>& b, bool eolB, const wxString& labelB,
                     const Options& opt, int context = 3);

// --- patches ---------------------------------------------------------------
struct PatchHunk
{
	int oldStart, oldCount, newStart, newCount;
	std::vector<wxString> lines; // ' ', '-' or '+' followed by the text
	bool noEolOld, noEolNew;
	PatchHunk(): oldStart(0), oldCount(0), newStart(0), newCount(0), noEolOld(false), noEolNew(false) {}
};

struct PatchFile
{
	wxString oldPath, newPath; // as written in the patch (a/ b/ prefixes kept)
	std::vector<PatchHunk> hunks;
	bool IsNewFile() const { return oldPath == wxT("/dev/null"); }
	bool IsDeletedFile() const { return newPath == wxT("/dev/null"); }
};

// parses unified diffs (also "diff --git" output); returns the files found
std::vector<PatchFile> ParsePatch(const wxString& text);

struct ApplyResult
{
	int applied;
	std::vector<int> failed;   // hunk indexes
	std::vector<int> offsets;  // line offset of each applied hunk (0 = where the patch said)
	ApplyResult(): applied(0) {}
};

// applies the hunks to lines; a hunk is searched where the patch says, then
// nearby (the nearest place first), then ignoring white space at line ends
ApplyResult ApplyPatch(const PatchFile& pf, std::vector<wxString>& lines, bool& eolAtEnd);

// the old and new texts of the hunks only (when the original file is missing):
// hunks are separated by a "@@ ... @@" line on both sides
void PatchFragments(const PatchFile& pf, std::vector<wxString>& oldLines, std::vector<wxString>& newLines,
                    std::vector<bool>& separator);

} // namespace diff
} // namespace wxm

#endif // _WXM_DIFF_ENGINE_H_
