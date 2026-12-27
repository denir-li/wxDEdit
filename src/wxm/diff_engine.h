///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/diff_engine.h
// Description: line/char differences (Myers, linear space), unified diff,
//              patch parsing and applying
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file diff_engine.h
 * @brief Line and character differences, unified diff output, and patch
 *        parsing / applying, for the file compare window.
 *        行與字元差異比對、unified diff 輸出，以及 patch 的解析與套用，
 *        供檔案比較視窗使用。
 *
 * The differences are computed with Myers' O(ND) algorithm in linear space.
 * Lines are compared through integer ids (equal lines get the same id), so
 * the same code compares lines and characters.
 * 差異以 Myers 的 O(ND) 演算法（線性空間版本）計算。各行先轉成整數編號
 * （相同的行得到相同編號）再比較，因此比較行與比較字元使用同一套程式碼。
 */
#ifndef _WXM_DIFF_ENGINE_H_
#define _WXM_DIFF_ENGINE_H_

#include <wx/string.h>
#include <vector>

namespace wxm
{
namespace diff
{

/**
 * @brief A range of lines that differ: lines a0 .. a0+an-1 of A are
 *        replaced by lines b0 .. b0+bn-1 of B (0-based; an or bn may be 0).
 *        一段不同的行：A 的第 a0 .. a0+an-1 行被 B 的第 b0 .. b0+bn-1 行取代
 *        （從 0 起算；an 或 bn 可以為 0）。
 */
struct Hunk
{
	int a0, an, b0, bn;
	Hunk(int a, int na, int b, int nb): a0(a), an(na), b0(b), bn(nb) {}
};

/// Comparison options. 比較選項。
struct Options
{
	/// Ignore spaces, tabs, CR, NBSP and ideographic spaces. 忽略空白、Tab、CR、不換行空白與全形空白。
	bool ignoreWhitespace;
	/// Compare case-insensitively. 不分大小寫比較。
	bool ignoreCase;
	Options(): ignoreWhitespace(false), ignoreCase(false) {}
};

/**
 * @brief Compare two integer sequences.
 *        比較兩個整數序列。
 * @param changedA [out] changedA[i] is true if a[i] is not in the longest
 *                 common subsequence 若 a[i] 不在最長共同子序列中則為 true
 * @param changedB [out] the same for b 對 b 的相同結果
 * @return false if the work limit was reached and the rest was marked as
 *         changed without comparing (very large, very different inputs)
 *         若達到運算量上限，其餘部分未比較就標示為不同時傳回 false
 *         （輸入非常大且差異非常多時）
 */
bool DiffSequences(const std::vector<int>& a, const std::vector<int>& b,
                   std::vector<bool>& changedA, std::vector<bool>& changedB);

/**
 * @brief Compare two lists of lines. 比較兩個行清單。
 * @param complete [out, optional] see DiffSequences() 參見 DiffSequences()
 * @return the changed ranges in order 依序排列的差異範圍
 */
std::vector<Hunk> DiffLines(const std::vector<wxString>& a, const std::vector<wxString>& b,
                            const Options& opt, bool* complete = nullptr);

/**
 * @brief Characters that differ between two lines (for highlighting
 *        inside changed lines). Lines longer than 4000 chars are marked
 *        as changed entirely.
 *        找出兩行之間不同的字元（用於在差異行內醒目標示）。
 *        超過 4000 字元的行整行視為不同。
 */
void DiffChars(const wxString& a, const wxString& b, std::vector<bool>& changedA, std::vector<bool>& changedB);

/**
 * @brief Split text into lines (CRLF, LF or CR).
 *        將文字切成多行（CRLF、LF 或 CR）。
 * @param newline  [out] the first newline found, "\n" if there is none
 *                 找到的第一個換行字元，若沒有則為 "\n"
 * @param eolAtEnd [out] the text ends with a newline 文字是否以換行字元結尾
 */
void SplitLines(const wxString& text, std::vector<wxString>& lines, wxString& newline, bool& eolAtEnd);
/// Join lines with @p newline (also after the last line if @p eolAtEnd).
/// 以 @p newline 連接各行（若 @p eolAtEnd 為 true，最後一行之後也加上）。
wxString JoinLines(const std::vector<wxString>& lines, const wxString& newline, bool eolAtEnd);

/**
 * @brief Make a unified diff (the "diff -u" / "git diff" format).
 *        產生 unified diff（"diff -u"／"git diff" 格式）。
 * @param eolA, eolB the texts end with a newline; otherwise a
 *        "\ No newline at end of file" line is written
 *        文字是否以換行字元結尾；否則會寫出 "\ No newline at end of file"
 * @param labelA, labelB names for the "---" and "+++" lines "---" 與 "+++" 行的名稱
 * @param context number of unchanged lines around each change 每處變更前後保留的未變更行數
 * @return an empty string if the texts are equal 兩段文字相同時傳回空字串
 */
wxString UnifiedDiff(const std::vector<wxString>& a, bool eolA, const wxString& labelA,
                     const std::vector<wxString>& b, bool eolB, const wxString& labelB,
                     const Options& opt, int context = 3);

/**
 * @brief One "@@ -oldStart,oldCount +newStart,newCount @@" section of a patch.
 *        patch 中的一個 "@@ -oldStart,oldCount +newStart,newCount @@" 區段。
 *
 * Every line starts with ' ' (context), '-' (removed) or '+' (added).
 * noEolOld / noEolNew: a "\ No newline at end of file" line followed the
 * last old / new line.
 * 每一行以 ' '（前後文）、'-'（刪除）或 '+'（新增）開頭。
 * noEolOld／noEolNew：表示最後一個舊／新行之後有 "\ No newline at end of file"。
 */
struct PatchHunk
{
	int oldStart, oldCount, newStart, newCount;
	std::vector<wxString> lines; // ' ', '-' or '+' followed by the text
	bool noEolOld, noEolNew;
	PatchHunk(): oldStart(0), oldCount(0), newStart(0), newCount(0), noEolOld(false), noEolNew(false) {}
};

/// The changes to one file. 對單一檔案的變更。
struct PatchFile
{
	/// Paths as written in the patch (with the a/ and b/ prefixes). patch 中寫的路徑（保留 a/ 與 b/ 前綴）。
	wxString oldPath, newPath; // as written in the patch (a/ b/ prefixes kept)
	std::vector<PatchHunk> hunks;
	bool IsNewFile() const { return oldPath == wxT("/dev/null"); }
	bool IsDeletedFile() const { return newPath == wxT("/dev/null"); }
};

/**
 * @brief Parse unified diffs (also "diff --git" output); other lines are ignored.
 *        解析 unified diff（也接受 "diff --git" 的輸出）；其他行會被忽略。
 * @return the files that have at least one hunk 至少含有一個區段的檔案
 */
std::vector<PatchFile> ParsePatch(const wxString& text);

/// Result of ApplyPatch(). ApplyPatch() 的結果。
struct ApplyResult
{
	/// Number of hunks applied. 成功套用的區段數。
	int applied;
	/// Indexes of the hunks that could not be applied. 無法套用的區段索引。
	std::vector<int> failed;   // hunk indexes
	/// For each applied hunk: lines between where the patch said and where it was applied.
	/// 每個已套用區段：patch 指定的位置與實際套用位置之間相差的行數。
	std::vector<int> offsets;  // line offset of each applied hunk (0 = where the patch said)
	ApplyResult(): applied(0) {}
};

/**
 * @brief Apply the hunks of @p pf to @p lines.
 *        將 @p pf 的各區段套用到 @p lines。
 *
 * A hunk is searched first where the patch says (adjusted by the line
 * count changes of the hunks before), then nearby with the nearest place
 * first, then again ignoring white space at the line ends. Hunks that are
 * not found are skipped and listed in ApplyResult::failed.
 * 每個區段先在 patch 指定的位置尋找（依前面區段造成的行數變化調整），
 * 再往附近由近而遠尋找，最後忽略行首尾空白再找一次。找不到的區段會被略過，
 * 並列於 ApplyResult::failed。
 * @param eolAtEnd [in, out] the text ends with a newline 文字是否以換行字元結尾
 */
ApplyResult ApplyPatch(const PatchFile& pf, std::vector<wxString>& lines, bool& eolAtEnd);

/**
 * @brief The old and new texts of the hunks only, for viewing a patch when
 *        the original file is missing. Every hunk starts with its
 *        "@@ ... @@" line on both sides (@p separator is true there).
 *        只取出各區段的舊文字與新文字，用於原始檔案不存在時檢視 patch。
 *        每個區段在兩側都以其 "@@ ... @@" 行開頭（該處 @p separator 為 true）。
 */
void PatchFragments(const PatchFile& pf, std::vector<wxString>& oldLines, std::vector<wxString>& newLines,
                    std::vector<bool>& separator);

} // namespace diff
} // namespace wxm

#endif // _WXM_DIFF_ENGINE_H_
