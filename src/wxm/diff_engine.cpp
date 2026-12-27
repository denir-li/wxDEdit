///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/diff_engine.cpp
// Description: line/char differences (Myers, linear space), unified diff,
//              patch parsing and applying
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file diff_engine.cpp
 * @brief Implementation of the diff engine (see diff_engine.h).
 *        差異比對引擎的實作（參見 diff_engine.h）。
 */
#include "diff_engine.h"
#include <wx/tokenzr.h>
#include <unordered_map>
#include <string>
#include <algorithm>
#include <cstdlib>

namespace wxm
{
namespace diff
{

namespace
{

/**
 * @brief Myers' O(ND) difference algorithm with the linear space refinement
 *        ("An O(ND) Difference Algorithm and Its Variations", 1986), in the
 *        style of diff-match-patch's bisect.
 *        Myers 的 O(ND) 差異演算法（線性空間改良版；"An O(ND) Difference
 *        Algorithm and Its Variations"，1986），寫法參考 diff-match-patch 的 bisect。
 *
 * Diff() removes the common prefix and suffix, finds the middle snake with
 * Bisect() and recurses on both halves. The total work is limited
 * (maxwork); when it is exceeded the remaining ranges are marked as changed
 * and @c complete becomes false, so the window never freezes.
 * Diff() 先去掉共同的前綴與後綴，以 Bisect() 找出中間的 snake，再對前後
 * 兩半遞迴處理。總運算量有上限（maxwork），超過時剩餘範圍直接標示為不同，
 * 並將 @c complete 設為 false，因此視窗不會卡住。
 */
struct Differ
{
	const int* A;
	const int* B;
	std::vector<bool>& ca;
	std::vector<bool>& cb;
	long long work;
	long long maxwork;
	bool complete;

	Differ(const int* a, const int* b, std::vector<bool>& changedA, std::vector<bool>& changedB)
		: A(a), B(b), ca(changedA), cb(changedB), work(0), maxwork(150000000LL), complete(true) {}

	/// Mark both ranges as changed. 將兩個範圍都標示為不同。
	void MarkAll(int a0, int a1, int b0, int b1)
	{
		for (int i = a0; i < a1; ++i) ca[i] = true;
		for (int j = b0; j < b1; ++j) cb[j] = true;
	}

	/// Compare A[a0, a1) with B[b0, b1). 比較 A[a0, a1) 與 B[b0, b1)。
	void Diff(int a0, int a1, int b0, int b1)
	{
		// common prefix and suffix
		while (a0 < a1 && b0 < b1 && A[a0] == B[b0]) { ++a0; ++b0; }
		while (a0 < a1 && b0 < b1 && A[a1 - 1] == B[b1 - 1]) { --a1; --b1; }

		if (a0 == a1 || b0 == b1)
		{
			MarkAll(a0, a1, b0, b1);
			return;
		}

		if (work > maxwork)
		{
			complete = false;
			MarkAll(a0, a1, b0, b1);
			return;
		}

		int x, y;
		if (!Bisect(a0, a1, b0, b1, x, y))
		{
			MarkAll(a0, a1, b0, b1);
			return;
		}
		Diff(a0, a0 + x, b0, b0 + y);
		Diff(a0 + x, a1, b0 + y, b1);
	}

	/**
	 * @brief Find the middle snake by searching forward and backward at the
	 *        same time; (sx, sy) is a split point relative to (a0, b0).
	 *        同時從前往後與從後往前搜尋，找出中間的 snake；(sx, sy) 是相對於
	 *        (a0, b0) 的分割點。
	 *
	 * v1[k] / v2[k] hold the furthest x reached on diagonal k forward /
	 * backward. When the two paths overlap, the split point is found.
	 * v1[k]／v2[k] 記錄正向／反向在對角線 k 上到達的最遠 x。兩條路徑重疊時，
	 * 就找到了分割點。
	 * @return false if the work limit was reached 達到運算量上限時傳回 false
	 */
	bool Bisect(int a0, int a1, int b0, int b1, int& sx, int& sy)
	{
		const int n = a1 - a0, m = b1 - b0;
		const int maxd = (n + m + 1) / 2;
		const int voff = maxd;
		const int vlen = 2 * maxd + 2;
		std::vector<int> v1(vlen, -1), v2(vlen, -1);
		v1[voff + 1] = 0;
		v2[voff + 1] = 0;
		const int delta = n - m;
		const bool front = (delta % 2 != 0);
		int k1start = 0, k1end = 0, k2start = 0, k2end = 0;
		const int* a = A + a0;
		const int* b = B + b0;

		for (int d = 0; d < maxd; ++d)
		{
			if (work > maxwork)
				return false;

			for (int k1 = -d + k1start; k1 <= d - k1end; k1 += 2)
			{
				const int k1o = voff + k1;
				int x1;
				if (k1 == -d || (k1 != d && v1[k1o - 1] < v1[k1o + 1]))
					x1 = v1[k1o + 1];
				else
					x1 = v1[k1o - 1] + 1;
				int y1 = x1 - k1;
				const int x1s = x1;
				while (x1 < n && y1 < m && a[x1] == b[y1]) { ++x1; ++y1; }
				work += 1 + (x1 - x1s);
				v1[k1o] = x1;
				if (x1 > n)
					k1end += 2;
				else if (y1 > m)
					k1start += 2;
				else if (front)
				{
					const int k2o = voff + delta - k1;
					if (k2o >= 0 && k2o < vlen && v2[k2o] != -1)
					{
						const int x2 = n - v2[k2o];
						if (x1 >= x2)
						{
							sx = x1; sy = y1;
							return true;
						}
					}
				}
			}

			for (int k2 = -d + k2start; k2 <= d - k2end; k2 += 2)
			{
				const int k2o = voff + k2;
				int x2;
				if (k2 == -d || (k2 != d && v2[k2o - 1] < v2[k2o + 1]))
					x2 = v2[k2o + 1];
				else
					x2 = v2[k2o - 1] + 1;
				int y2 = x2 - k2;
				int x2s = x2;
				while (x2 < n && y2 < m && a[n - x2 - 1] == b[m - y2 - 1]) { ++x2; ++y2; }
				work += 1 + (x2 - x2s);
				v2[k2o] = x2;
				if (x2 > n)
					k2end += 2;
				else if (y2 > m)
					k2start += 2;
				else if (!front)
				{
					const int k1o = voff + delta - k2;
					if (k1o >= 0 && k1o < vlen && v1[k1o] != -1)
					{
						const int x1 = v1[k1o];
						const int y1 = voff + x1 - k1o;
						if (x1 >= n - x2)
						{
							sx = x1; sy = y1;
							return true;
						}
					}
				}
			}
		}
		return false;
	}
};

/// Apply the comparison options to a line (remove white space, lower case).
/// 依比較選項處理一行（去除空白、轉成小寫）。
wxString Normalize(const wxString& s, const Options& opt)
{
	if (!opt.ignoreWhitespace && !opt.ignoreCase)
		return s;
	wxString r;
	r.reserve(s.length());
	for (wxString::const_iterator it = s.begin(); it != s.end(); ++it)
	{
		wxUniChar c = *it;
		if (opt.ignoreWhitespace && (c == wxT(' ') || c == wxT('\t') || c == wxT('\r') || c == 0x3000 || c == 0xA0))
			continue;
		r += c;
	}
	if (opt.ignoreCase)
		r.MakeLower();
	return r;
}

/// Give every distinct (normalized) line an integer id, shared by A and B.
/// 為每個不同的（正規化後的）行指定一個整數編號，A 與 B 共用編號。
void HashLines(const std::vector<wxString>& a, const std::vector<wxString>& b, const Options& opt,
               std::vector<int>& ha, std::vector<int>& hb)
{
	std::unordered_map<std::wstring, int> ids;
	ha.resize(a.size());
	hb.resize(b.size());
	for (size_t i = 0; i < a.size(); ++i)
		ha[i] = ids.insert(std::make_pair(Normalize(a[i], opt).ToStdWstring(), (int)ids.size())).first->second;
	for (size_t j = 0; j < b.size(); ++j)
		hb[j] = ids.insert(std::make_pair(Normalize(b[j], opt).ToStdWstring(), (int)ids.size())).first->second;
}

/// Group consecutive changed lines into hunks. 將連續的差異行組成區段（hunk）。
std::vector<Hunk> HunksFromFlags(const std::vector<bool>& ca, const std::vector<bool>& cb)
{
	std::vector<Hunk> hunks;
	const int n = (int)ca.size(), m = (int)cb.size();
	int i = 0, j = 0;
	while (i < n || j < m)
	{
		if (i < n && j < m && !ca[i] && !cb[j])
		{
			++i; ++j;
			continue;
		}
		int i0 = i, j0 = j;
		while (i < n && ca[i]) ++i;
		while (j < m && cb[j]) ++j;
		if (i == i0 && j == j0)
		{
			// should not happen; keep going
			if (i < n) ++i;
			if (j < m) ++j;
			continue;
		}
		hunks.push_back(Hunk(i0, i - i0, j0, j - j0));
	}
	return hunks;
}

} // anonymous namespace

bool DiffSequences(const std::vector<int>& a, const std::vector<int>& b,
                   std::vector<bool>& changedA, std::vector<bool>& changedB)
{
	changedA.assign(a.size(), false);
	changedB.assign(b.size(), false);
	if (a.empty() && b.empty())
		return true;
	static const int empty = 0;
	Differ d(a.empty()? &empty: &a[0], b.empty()? &empty: &b[0], changedA, changedB);
	d.Diff(0, (int)a.size(), 0, (int)b.size());
	return d.complete;
}

std::vector<Hunk> DiffLines(const std::vector<wxString>& a, const std::vector<wxString>& b,
                            const Options& opt, bool* complete)
{
	std::vector<int> ha, hb;
	HashLines(a, b, opt, ha, hb);
	std::vector<bool> ca, cb;
	bool ok = DiffSequences(ha, hb, ca, cb);
	if (complete)
		*complete = ok;
	return HunksFromFlags(ca, cb);
}

void DiffChars(const wxString& a, const wxString& b, std::vector<bool>& changedA, std::vector<bool>& changedB)
{
	const size_t maxlen = 4000;
	if (a.length() > maxlen || b.length() > maxlen)
	{
		changedA.assign(a.length(), true);
		changedB.assign(b.length(), true);
		return;
	}
	std::vector<int> ca, cb;
	ca.reserve(a.length());
	cb.reserve(b.length());
	for (wxString::const_iterator it = a.begin(); it != a.end(); ++it) ca.push_back((int)(*it).GetValue());
	for (wxString::const_iterator it = b.begin(); it != b.end(); ++it) cb.push_back((int)(*it).GetValue());
	DiffSequences(ca, cb, changedA, changedB);
}

void SplitLines(const wxString& text, std::vector<wxString>& lines, wxString& newline, bool& eolAtEnd)
{
	lines.clear();
	newline.clear();
	eolAtEnd = false;
	wxString cur;
	const size_t len = text.length();
	size_t i = 0;
	size_t start = 0;
	wxString::const_iterator it = text.begin();
	while (it != text.end())
	{
		wxUniChar c = *it;
		if (c == wxT('\r') || c == wxT('\n'))
		{
			lines.push_back(text.Mid(start, i - start));
			size_t nl = 1;
			wxString::const_iterator next = it;
			++next;
			if (c == wxT('\r') && next != text.end() && *next == wxT('\n'))
				nl = 2;
			if (newline.IsEmpty())
				newline = (nl == 2)? wxString(wxT("\r\n")): wxString(c);
			i += nl;
			start = i;
			++it;
			if (nl == 2) ++it;
			if (i == len)
				eolAtEnd = true;
			continue;
		}
		++i;
		++it;
	}
	if (start < len)
		lines.push_back(text.Mid(start));
	if (newline.IsEmpty())
		newline = wxT("\n");
}

wxString JoinLines(const std::vector<wxString>& lines, const wxString& newline, bool eolAtEnd)
{
	wxString s;
	size_t total = 0;
	for (size_t i = 0; i < lines.size(); ++i) total += lines[i].length() + newline.length();
	s.reserve(total);
	for (size_t i = 0; i < lines.size(); ++i)
	{
		s += lines[i];
		if (i + 1 < lines.size() || eolAtEnd)
			s += newline;
	}
	return s;
}

wxString UnifiedDiff(const std::vector<wxString>& a, bool eolA, const wxString& labelA,
                     const std::vector<wxString>& b, bool eolB, const wxString& labelB,
                     const Options& opt, int context)
{
	// a last line without newline differs from the same text with a newline
	// (as in GNU diff): mark it so it cannot be a context line
	// 沒有換行字元的最後一行，與內容相同但有換行字元的行視為不同（與 GNU diff
	// 相同）：在它後面加上私用區字元 U+E000，使它不會成為前後文行。
	std::vector<Hunk> hunks;
	if ((!eolA && !a.empty()) || (!eolB && !b.empty()))
	{
		std::vector<wxString> a2(a), b2(b);
		if (!eolA && !a2.empty()) a2.back() += wxUniChar(0xE000);
		if (!eolB && !b2.empty()) b2.back() += wxUniChar(0xE000);
		hunks = DiffLines(a2, b2, opt);
	}
	else
		hunks = DiffLines(a, b, opt);
	if (hunks.empty())
		return wxEmptyString;

	wxString out;
	out << wxT("--- ") << labelA << wxT("\n");
	out << wxT("+++ ") << labelB << wxT("\n");

	const int na = (int)a.size(), nb = (int)b.size();
	size_t h = 0;
	while (h < hunks.size())
	{
		// group hunks closer than 2*context lines
		// 相距不到 2*context 行的區段合併成一個 "@@" 區段
		size_t e = h;
		while (e + 1 < hunks.size() && hunks[e + 1].a0 - (hunks[e].a0 + hunks[e].an) <= 2 * context)
			++e;
		int sa = std::max(0, hunks[h].a0 - context);
		int sb = std::max(0, hunks[h].b0 - (hunks[h].a0 - sa));
		int ea = std::min(na, hunks[e].a0 + hunks[e].an + context);
		int eb = std::min(nb, hunks[e].b0 + hunks[e].bn + (ea - (hunks[e].a0 + hunks[e].an)));

		int ca = ea - sa, cb = eb - sb;
		out << wxString::Format(wxT("@@ -%d"), ca == 0? sa: sa + 1);
		if (ca != 1) out << wxString::Format(wxT(",%d"), ca);
		out << wxString::Format(wxT(" +%d"), cb == 0? sb: sb + 1);
		if (cb != 1) out << wxString::Format(wxT(",%d"), cb);
		out << wxT(" @@\n");

		int i = sa, j = sb;
		for (size_t k = h; k <= e; ++k)
		{
			for (; i < hunks[k].a0; ++i, ++j)
			{
				out << wxT(" ") << a[i] << wxT("\n");
				if (i == na - 1 && !eolA) out << wxT("\\ No newline at end of file\n");
			}
			for (int x = 0; x < hunks[k].an; ++x, ++i)
			{
				out << wxT("-") << a[i] << wxT("\n");
				if (i == na - 1 && !eolA) out << wxT("\\ No newline at end of file\n");
			}
			for (int y = 0; y < hunks[k].bn; ++y, ++j)
			{
				out << wxT("+") << b[j] << wxT("\n");
				if (j == nb - 1 && !eolB) out << wxT("\\ No newline at end of file\n");
			}
		}
		for (; i < ea; ++i, ++j)
		{
			out << wxT(" ") << a[i] << wxT("\n");
			if (i == na - 1 && !eolA) out << wxT("\\ No newline at end of file\n");
		}
		h = e + 1;
	}
	return out;
}

// --- patches ---------------------------------------------------------------

namespace
{

/// File path of a "---"/"+++" line (without the date after a tab, without quotes).
/// 取出 "---"／"+++" 行中的檔案路徑（去掉 Tab 之後的日期與引號）。
wxString PatchPath(const wxString& line) // after "--- " / "+++ "
{
	wxString p = line;
	int tab = p.Find(wxT('\t'));
	if (tab != wxNOT_FOUND)
		p = p.Left(tab);
	p.Trim(true);
	if (p.length() >= 2 && p[0] == wxT('"') && p.Last() == wxT('"'))
		p = p.Mid(1, p.length() - 2);
	return p;
}

/// Parse "start,count" or "start" (count 1). 解析 "start,count" 或 "start"（count 為 1）。
bool ParseRange(const wxString& s, int& start, int& count)
{
	// "12,5" or "12"
	long a = 0, b = 1;
	int comma = s.Find(wxT(','));
	if (comma == wxNOT_FOUND)
	{
		if (!s.ToLong(&a)) return false;
	}
	else
	{
		if (!s.Left(comma).ToLong(&a) || !s.Mid(comma + 1).ToLong(&b)) return false;
	}
	start = (int)a;
	count = (int)b;
	return true;
}

} // anonymous namespace

std::vector<PatchFile> ParsePatch(const wxString& text)
{
	std::vector<PatchFile> files;
	std::vector<wxString> lines;
	wxString nl;
	bool eol;
	SplitLines(text, lines, nl, eol);

	size_t i = 0;
	while (i < lines.size())
	{
		const wxString& l = lines[i];
		if (l.StartsWith(wxT("--- ")) && i + 1 < lines.size() && lines[i + 1].StartsWith(wxT("+++ ")))
		{
			PatchFile pf;
			pf.oldPath = PatchPath(l.Mid(4));
			pf.newPath = PatchPath(lines[i + 1].Mid(4));
			i += 2;
			while (i < lines.size() && lines[i].StartsWith(wxT("@@ ")))
			{
				// @@ -a,b +c,d @@ section
				PatchHunk h;
				wxString hdr = lines[i];
				int end = hdr.find(wxT(" @@"), 3);
				wxString ranges = (end == wxNOT_FOUND)? hdr.Mid(3): hdr.Mid(3, end - 3);
				wxStringTokenizer tk(ranges, wxT(" "));
				wxString o = tk.GetNextToken(), n = tk.GetNextToken();
				if (!o.StartsWith(wxT("-")) || !n.StartsWith(wxT("+")) ||
				    !ParseRange(o.Mid(1), h.oldStart, h.oldCount) || !ParseRange(n.Mid(1), h.newStart, h.newCount))
				{
					++i;
					break;
				}
				++i;
				int oc = 0, nc = 0;
				while (i < lines.size() && (oc < h.oldCount || nc < h.newCount || (i < lines.size() && lines[i].StartsWith(wxT("\\")))))
				{
					const wxString& hl = lines[i];
					if (hl.StartsWith(wxT("\\")))
					{
						// "\ No newline at end of file": belongs to the line before
						// 「\ No newline at end of file」：屬於前一行
						if (!h.lines.empty())
						{
							wxUniChar t = h.lines.back()[0];
							if (t == wxT('-')) h.noEolOld = true;
							else if (t == wxT('+')) h.noEolNew = true;
							else { h.noEolOld = true; h.noEolNew = true; }
						}
						++i;
						continue;
					}
					if (oc >= h.oldCount && nc >= h.newCount)
						break;
					wxUniChar t = hl.IsEmpty()? wxUniChar(' '): hl[0];
					wxString body = hl.IsEmpty()? wxString(): hl.Mid(1);
					if (t == wxT(' ')) { ++oc; ++nc; }
					else if (t == wxT('-')) ++oc;
					else if (t == wxT('+')) ++nc;
					else break; // not a hunk line
					h.lines.push_back(wxString(t) + body);
					++i;
				}
				pf.hunks.push_back(h);
			}
			if (!pf.hunks.empty())
				files.push_back(pf);
			continue;
		}
		++i;
	}
	return files;
}

namespace
{

/// Do the old lines of a hunk match @p lines at @p pos? @p loose ignores spaces at both ends.
/// 區段的舊行是否與 @p lines 在 @p pos 處相符？@p loose 會忽略兩端的空白。
bool MatchAt(const std::vector<wxString>& lines, size_t pos, const std::vector<wxString>& old, bool loose)
{
	if (pos + old.size() > lines.size())
		return false;
	for (size_t k = 0; k < old.size(); ++k)
	{
		if (!loose)
		{
			if (lines[pos + k] != old[k])
				return false;
		}
		else
		{
			wxString x = lines[pos + k], y = old[k];
			x.Trim(true); y.Trim(true);
			x.Trim(false); y.Trim(false);
			if (x != y)
				return false;
		}
	}
	return true;
}

} // anonymous namespace

ApplyResult ApplyPatch(const PatchFile& pf, std::vector<wxString>& lines, bool& eolAtEnd)
{
	ApplyResult res;
	// offset: lines added minus removed so far; minpos: hunks never overlap
	// offset：目前為止新增減去刪除的行數；minpos：各區段不會重疊
	int offset = 0;     // lines added - removed by the hunks before
	size_t minpos = 0;  // a hunk is not applied before the end of the previous one

	for (size_t hi = 0; hi < pf.hunks.size(); ++hi)
	{
		const PatchHunk& h = pf.hunks[hi];
		std::vector<wxString> oldl, newl;
		for (size_t k = 0; k < h.lines.size(); ++k)
		{
			wxUniChar t = h.lines[k][0];
			wxString body = h.lines[k].Mid(1);
			if (t != wxT('+')) oldl.push_back(body);
			if (t != wxT('-')) newl.push_back(body);
		}

		long expected = (h.oldCount == 0)? h.oldStart: h.oldStart - 1;
		expected += offset;
		if (expected < (long)minpos) expected = (long)minpos;
		if (expected > (long)lines.size()) expected = (long)lines.size();

		long found = -1;
		if (oldl.empty())
		{
			found = expected; // pure insertion
		}
		else
		{
			// pass 0: exact, pass 1: ignore spaces at the ends; search outward from the expected line
			// 第 0 輪：完全相符；第 1 輪：忽略兩端空白；從預期的行往外搜尋
			for (int pass = 0; pass < 2 && found < 0; ++pass)
			{
				bool loose = (pass == 1);
				const long maxdist = (long)lines.size();
				for (long dist = 0; dist <= maxdist && found < 0; ++dist)
				{
					long p1 = expected - dist, p2 = expected + dist;
					if (p1 >= (long)minpos && MatchAt(lines, (size_t)p1, oldl, loose)) found = p1;
					else if (dist > 0 && p2 >= (long)minpos && p2 < (long)lines.size() && MatchAt(lines, (size_t)p2, oldl, loose)) found = p2;
					if (p1 < (long)minpos && p2 >= (long)lines.size()) break;
				}
			}
		}

		if (found < 0)
		{
			res.failed.push_back((int)hi);
			continue;
		}

		bool lastLine = (found + (long)oldl.size() == (long)lines.size());
		bool wasEmpty = lines.empty();
		lines.erase(lines.begin() + found, lines.begin() + found + oldl.size());
		lines.insert(lines.begin() + found, newl.begin(), newl.end());
		if (wasEmpty && !newl.empty())
			eolAtEnd = !h.noEolNew;
		else if (lastLine)
		{
			if (h.noEolNew) eolAtEnd = false;
			else if (h.noEolOld) eolAtEnd = true;
		}
		res.offsets.push_back((int)(found - ((h.oldCount == 0)? h.oldStart: h.oldStart - 1) - offset));
		offset += (int)newl.size() - (int)oldl.size() + (int)(found - expected);
		minpos = (size_t)(found + newl.size());
		++res.applied;
	}
	return res;
}

void PatchFragments(const PatchFile& pf, std::vector<wxString>& oldLines, std::vector<wxString>& newLines,
                    std::vector<bool>& separator)
{
	oldLines.clear();
	newLines.clear();
	separator.clear();
	for (size_t hi = 0; hi < pf.hunks.size(); ++hi)
	{
		const PatchHunk& h = pf.hunks[hi];
		wxString sep = wxString::Format(wxT("@@ -%d,%d +%d,%d @@"), h.oldStart, h.oldCount, h.newStart, h.newCount);
		// the separator is the same on both sides, so it is not a difference
		// 分隔行在兩側相同，因此不會被視為差異
		oldLines.push_back(sep);
		newLines.push_back(sep);
		separator.push_back(true);
		for (size_t k = 0; k < h.lines.size(); ++k)
		{
			wxUniChar t = h.lines[k][0];
			wxString body = h.lines[k].Mid(1);
			if (t != wxT('+')) oldLines.push_back(body);
			if (t != wxT('-')) newLines.push_back(body);
		}
	}
}

} // namespace diff
} // namespace wxm
