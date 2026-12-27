///////////////////////////////////////////////////////////////////////////////
// Name:        wxmedit/wxm_lines.h
// Description: The Text/Data Buffer of wxMEdit
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_lines.h
 * @brief The text buffer of the editor: a list of lines made of blocks
 *        that point into the original file or into memory.
 *        編輯器的文字緩衝區：由多行組成的串列，每行由指向原始檔案或
 *        記憶體的區塊（block）組成。
 *
 * The buffer works like a "piece table". When a file is opened its bytes
 * are not copied: every MadLine refers to ranges (MadBlock) of the file
 * (MadFileData). Typed or pasted text is appended to MadMemData and the
 * line's blocks are split to refer to it. This allows editing files of
 * several GB and an undo history made of block lists only.
 *
 * 此緩衝區的運作方式類似 "piece table"。開啟檔案時不會複製其內容：
 * 每一行（MadLine）只記錄指向檔案（MadFileData）中某段範圍的區塊（MadBlock）。
 * 輸入或貼上的文字附加到 MadMemData，再將該行的區塊切開並指向新資料。
 * 因此可以編輯數 GB 的檔案，而復原紀錄也只需保存區塊清單。
 *
 * Bytes are kept in the file's encoding; MadLines::NextUChar() decodes
 * them to Unicode code points on the fly.
 * 位元組以檔案原本的編碼保存，MadLines::NextUChar() 在需要時才即時解碼成
 * Unicode 字碼。
 */
#ifndef _WXM_LINES_H_
#define _WXM_LINES_H_

#include "../xm/cxx11.h"
#include "../xm/line_enc_adapter.h"
#include "../xm/encoding/encoding.h"
#include "../wxm/def.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/wxprec.h>

#ifdef __BORLANDC__
# pragma hdrstop
#endif

#ifndef WX_PRECOMP
// Include your minimal set of headers here, or wx.h
# include <wx/wx.h>
#endif

#include <wx/file.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <unicode/unistr.h>
using namespace U_ICU_NAMESPACE;

#include <boost/scoped_ptr.hpp>

#include <vector>
#include <list>
#include <deque>
#include <utility>
#include <exception>

class MadEdit;

namespace wxm
{
	struct WXMEncoding;
	struct InFrameWXMEdit;
	struct WXMSearcher;
	struct BraceXPosAdjustor;
	struct NoWrapData;

	/**
	 * @brief A newline style (DOS CRLF, UNIX LF, classic Mac CR, or none).
	 *        換行字元的類型（DOS 的 CRLF、UNIX 的 LF、舊版 Mac 的 CR，或沒有換行）。
	 *
	 * Convert0x0D()/Convert0x0A() convert one newline char of the text to this
	 * style when the newlines are changed; PatternPoints() is the small
	 * symbol drawn for "show end of line".
	 * Convert0x0D()／Convert0x0A() 在轉換換行字元時，把文字中的一個換行字元
	 * 轉成這種類型；PatternPoints() 是「顯示行尾」時畫出的小圖示。
	 */
	struct NewLineChar
	{
		NewLineChar() {}
		virtual bool IsDefault() const { return false; }
		virtual wxString Name() const = 0;
		virtual const wxString& Description() const = 0;
		virtual wxString wxValue() const = 0;
		virtual const ucs4string& Value() const = 0;
		virtual void ValueAppendTo(std::vector<ucs4_t>& vec) const = 0;
		virtual void Convert0x0D(ucs4_t& ch, std::vector<ucs4_t>& ucs) const = 0;
		virtual void Convert0x0A(ucs4_t& ch, std::vector<ucs4_t>& ucs) const = 0;
		virtual std::vector<wxPoint>& PatternPoints(MadEdit* edit) const = 0;

		virtual ~NewLineChar() {}
	protected:
		static const wxString MACDescription;
		static const wxString UNIXDescription;
		static const wxString DOSDescription;
		static const wxString NoneDescription;

		static const ucs4string MACValue;
		static const ucs4string UNIXValue;
		static const ucs4string DOSValue;
		static const ucs4string NoneValue;
	};

	struct NewLineDOS: public NewLineChar
	{
		NewLineDOS() {}
	private:
		virtual wxString Name() const override { return wxT("DOS"); }
		virtual const wxString& Description() const override { return DOSDescription; }
		virtual const ucs4string& Value() const override { return DOSValue; }
		virtual void Convert0x0D(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override { ucs.push_back(ch); ch = 0x0A; }
		virtual void Convert0x0A(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override { ucs.push_back(0x0D); }
		virtual std::vector<wxPoint>& PatternPoints(MadEdit* edit) const override;
	public:
		virtual wxString wxValue() const override { return wxT("\r\n"); }
		virtual void ValueAppendTo(std::vector<ucs4_t>& v) const override { v.push_back(0x0D); v.push_back(0x0A); }
	};

	struct NewLineUNIX: public NewLineChar
	{
		NewLineUNIX() {}
	private:
		virtual wxString Name() const override { return wxT("UNIX"); }
		virtual const wxString& Description() const override { return UNIXDescription; }
		virtual const ucs4string& Value() const override { return UNIXValue; }
		virtual void Convert0x0D(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override { ch = 0x0A; }
		virtual void Convert0x0A(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override {}
		virtual std::vector<wxPoint>& PatternPoints(MadEdit* edit) const override;
	public:
		virtual wxString wxValue() const override { return wxT("\n"); }
		virtual void ValueAppendTo(std::vector<ucs4_t>& v) const override { v.push_back(0x0A); }
	};

	/// The platform's default newline (CRLF on Windows, LF elsewhere).
	/// 平台預設的換行字元（Windows 為 CRLF，其他平台為 LF）。
	struct NewLineDefault : public
#ifdef __WXMSW__
		NewLineDOS
#else
		NewLineUNIX
#endif
	{
		NewLineDefault() {}
	private:
		virtual bool IsDefault() const override { return true; }
	};

	struct NewLineMAC: public NewLineChar
	{
		NewLineMAC() {}
	private:
		virtual wxString Name() const override { return wxT("MAC"); }
		virtual const wxString& Description() const override { return MACDescription; }
		virtual const ucs4string& Value() const override { return MACValue; }
		virtual void Convert0x0D(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override {}
		virtual void Convert0x0A(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override { ch = 0x0D; }
		virtual std::vector<wxPoint>& PatternPoints(MadEdit* edit) const override;
	public:
		virtual wxString wxValue() const override { return wxT("\r"); }
		virtual void ValueAppendTo(std::vector<ucs4_t>& v) const override { v.push_back(0x0D); }
	};

	struct NewLineNone: public NewLineChar
	{
		NewLineNone() {}
	private:
		virtual wxString Name() const override { return wxT("NoEOL"); }
		virtual const wxString& Description() const override { return NoneDescription; }
		virtual const ucs4string& Value() const override { return NoneValue; }
		virtual void Convert0x0D(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override {}
		virtual void Convert0x0A(ucs4_t& ch, std::vector<ucs4_t>& ucs) const override { ch = 0; }
		virtual wxString wxValue() const override { return wxT(""); }
		virtual void ValueAppendTo(std::vector<ucs4_t>& v) const override {}
		virtual std::vector<wxPoint>& PatternPoints(MadEdit* edit) const override;
	};

	/// Shared instances; MadLine::m_nl points to one of them.
	/// 共用的實例；MadLine::m_nl 指向其中之一。
	extern const NewLineDefault g_nl_default;
	extern const NewLineDOS     g_nl_dos;
	extern const NewLineUNIX    g_nl_unix;
	extern const NewLineMAC     g_nl_mac;
	extern const NewLineNone    g_nl_none;

	/// A UCQueue that also counts the UTF-16 index of the last char (for ICU).
	/// 同時記錄最後一個字元 UTF-16 索引的 UCQueue（供 ICU 使用）。
	struct ExtUCQueue
	{
		xm::UCQueue q;

		ExtUCQueue() : u16idx(0) {}
		void IncIndex()
		{
			u16idx += (q.back().ucs4() > 0x10000) ? 2 : 1;
		}
		int32_t U16Index() { return u16idx; }
		void pop_front() { q.pop_front(); }
		xm::CharUnit& back() { return q.back(); }
		xm::CharUnit& front() { return q.front(); }
		xm::CharUnit& operator[] (size_t idx) { return q[idx]; }
		bool empty() { return q.empty(); }
		size_t size() { return q.size(); }
		xm::UCQueue::iterator begin() { return q.begin(); }
		void clear()
		{
			u16idx = 0;
			q.clear();
		}
	private:
		int32_t u16idx;
	};
} // namespace wxm

using std::vector;
using std::list;
using std::deque;
using std::pair;

//===========================================================================
// MadFileNameIsUTF8, MadDirExists, MadConvFileName_WC2MB_UseLibc
// for Testing/Converting of FileName Encoding under Linux
//===========================================================================

// return 0: filename is not found, 1:yes, -1:no
int MadFileNameIsUTF8(const wxString& filename);

// return 0: name is not a dir or not found, 1:yes(utf8), -1:yes(libc)
int MadDirExists(const wxString& name);

extern bool g_WC2MB_2_utf8;
extern bool g_MB2WC_is_utf8;
extern bool g_MB2WC_check_dir_filename;//check dir, filename separately

/// RAII helper: convert file names with the C library's locale instead of UTF-8.
/// RAII 輔助類別：在生命週期內改用 C 函式庫的語系（而非 UTF-8）轉換檔名。
class MadConvFileName_WC2MB_UseLibc
{
public:
    MadConvFileName_WC2MB_UseLibc(bool uselibc)
    {
        g_WC2MB_2_utf8 = !uselibc;
    }
    ~MadConvFileName_WC2MB_UseLibc()
    {
        g_WC2MB_2_utf8=true;
    }
};

#ifndef __WXMSW__
/// File name converter that handles non-UTF-8 file names on Linux.
/// 在 Linux 上處理非 UTF-8 檔名的檔名轉換器。
class MadConvFileName : public wxMBConv
{
public:
    virtual size_t MB2WC(wchar_t *outputBuf, const char *psz, size_t outputSize) const override;
    virtual size_t WC2MB(char *outputBuf, const wchar_t *psz, size_t outputSize) const override;
    virtual wxMBConv *Clone() const override { return new MadConvFileName; }
};
#endif

//==================================================
/// Readable byte storage (a file or memory). 可讀取的位元組儲存區（檔案或記憶體）。
class MadInData
{
protected:
    wxFileOffset m_Size;
public:
    virtual ~MadInData() {}
    virtual wxByte Get(const wxFileOffset &pos) = 0;
    virtual void Get(const wxFileOffset &pos, wxByte *buffer, size_t size) = 0;
    wxFileOffset GetSize() { return m_Size; }
};

/// Appendable byte storage. 可附加資料的位元組儲存區。
class MadOutData
{
public:
    virtual ~MadOutData() {}
    virtual wxFileOffset Put(wxByte *buffer, size_t size) = 0;
};


/**
 * @brief In-memory storage of all inserted text, in 256 KB buffers.
 *        Data is only appended, never changed or freed until Reset().
 *        所有插入文字的記憶體儲存區，以 256 KB 為一個緩衝區。
 *        資料只會附加，在 Reset() 之前不會被修改或釋放。
 */
class MadMemData : public MadInData, public MadOutData
{
private:
    friend class MadLines;
    friend class MadEdit;

    vector <wxByte*> m_Buffers;
    void Reset() { m_Size = 0; }

public:
    MadMemData();
    virtual ~MadMemData();

    virtual wxByte Get(const wxFileOffset &pos) override;
    virtual void Get(const wxFileOffset &pos, wxByte *buffer, size_t size) override;
    virtual wxFileOffset Put(wxByte *buffer, size_t size) override;
};

/**
 * @brief The opened file, read through two 256 KB caches.
 *        已開啟的檔案，透過兩個 256 KB 的快取讀取。
 *
 * It is also used for the temporary file when saving needs to move data.
 * 儲存時若需要搬移資料，也用它來處理暫存檔。
 */
class MadFileData : public MadInData, public MadOutData
{
private:
    friend class MadLines;

    wxFile m_File;
    bool m_OpenSuccess;
    wxString m_Name;
    bool m_ReadOnly;

    wxByte *m_Buffer1,*m_Buffer2;
    wxFileOffset m_Buf1Pos,m_Buf2Pos;

    /// Position for the next Put(). 下一次 Put() 寫入的位置。
    wxFileOffset m_SavePos; // for Put()

    /// Open read-write, or read-only if that fails. 以讀寫模式開啟，失敗時改以唯讀開啟。
    bool OpenFile();
    bool Rename(const wxString &name);

public:
    MadFileData(const wxString &name);
    virtual ~MadFileData();
    virtual wxByte Get(const wxFileOffset &pos) override;
    virtual void Get(const wxFileOffset &pos, wxByte *buffer, size_t size) override;

    virtual wxFileOffset Put(wxByte *buffer, size_t size) override;
    void Read(const wxFileOffset &pos, wxByte *buffer, size_t size)
    {
        m_File.Seek(pos);
        m_File.Read(buffer, size);
    }

    bool OpenSuccess() { return m_OpenSuccess; }
    bool IsReadOnly() { return m_ReadOnly; }
};

//==================================================

/**
 * @brief A piece of text: @p m_Size bytes at @p m_Pos of @p m_Data.
 *        一段文字：@p m_Data 中從 @p m_Pos 開始的 @p m_Size 個位元組。
 */
struct MadBlock//:public Loki::SmallObject <>
{
    MadInData   *m_Data;
    wxFileOffset m_Pos;
    wxFileOffset m_Size;

    MadBlock():m_Data(nullptr), m_Pos(0), m_Size(0)
    {
    }
    MadBlock(MadInData *data, const wxFileOffset &pos, const wxFileOffset &size)
        :m_Data(data), m_Pos(pos), m_Size(size)
    {
    }
    void Reset()
    {
        m_Data = nullptr;
        m_Pos = 0;
        m_Size = 0;
    }
    wxByte Get(const wxFileOffset &pos)
    {
        wxASSERT(pos >= 0 && pos < m_Size);
        return m_Data->Get(m_Pos + pos);
    }
    void Get(const wxFileOffset &pos, wxByte *buffer, size_t size)
    {
        wxASSERT(pos >= 0 && pos < m_Size);
        m_Data->Get(m_Pos + pos, buffer, size);
    }
};

/// One display row of a line (a line has several rows when word-wrapped).
/// 一行中的一個顯示列（自動換行時一行會有多列）。
struct MadRowIndex    // wrapped-line index
{
    wxFileOffset m_Start;                   // start position
    int m_Width;                            // pixel-width of this row

    MadRowIndex():m_Start(0), m_Width(0)
    {
    }
    MadRowIndex(const wxFileOffset &start, int width):m_Start(start), m_Width(width)
    {
    }
    void Reset()
    {
        m_Start = 0;
        m_Width = 0;
    }
};

/**
 * @brief Syntax state at the beginning of a line (see MadState).
 *        某一行開頭的語法狀態（參見 MadState）。
 *
 * When a line is edited, the following lines are re-scanned until their
 * saved state equals the newly computed one.
 * 編輯某一行後，會重新掃描其後的各行，直到它們儲存的狀態與重新計算的
 * 狀態相同為止。
 */
struct MadLineState
{
    wxByte RangeId;     // 0: Global Range, 1..255: User Defined Range
    wxByte CommentId;   // 0: not in blockcomment, 1..255: User Defined BlockComment
    wxByte CommentOff;  // contains a BlockCommentOff string in this line, for speed-up of parsing
    wxByte StringId;    // 0: not in string, 1..255: in string
    wxByte LineComment; // 0: not in linecomment, 1..255: in linecomment
    wxByte Directive;   // 0: not in directive, 1..255: in directive

    MadLineState():RangeId(0),CommentId(0),CommentOff(0),StringId(0),LineComment(0),Directive(0)
    {
    }
    bool operator==(const MadLineState &ls) const
    {
        return RangeId == ls.RangeId && CommentId == ls.CommentId &&
            CommentOff == ls.CommentOff && StringId == ls.StringId &&
            LineComment == ls.LineComment && Directive == ls.Directive;
    }
};

/// Position of a brace in a line, for brace matching and highlighting.
/// 括號在行中的位置，用於括號配對與醒目提示。
struct BracePairIndex
{
    int          XPos;       // pixel-width pos
    wxUint16     Width;
    wxFileOffset LinePos;    // linepos
    wxUint16     Length;     // byte-length
    wxByte       LeftPair;   // non-zero: leftpair, zero: rightpair
    char         BraceIndex; //

    BracePairIndex()
    {}

    BracePairIndex(int xpos, wxUint16 wid, wxFileOffset lpos, wxUint16 len, wxByte lp, char bi)
        :XPos(xpos), Width(wid), LinePos(lpos), Length(len), LeftPair(lp), BraceIndex(bi)
    {}
};

typedef vector < MadRowIndex >::iterator MadRowIndexIterator;

/**
 * @brief One line of text, including its newline.
 *        一行文字（包含換行字元）。
 *
 * m_RowIndices has one entry per display row plus a last entry whose
 * m_Start is the line size, so the length of row i is
 * m_RowIndices[i+1].m_Start - m_RowIndices[i].m_Start.
 * m_RowIndices 每個顯示列一筆，最後再多一筆，其 m_Start 為該行大小，
 * 因此第 i 列的長度為 m_RowIndices[i+1].m_Start - m_RowIndices[i].m_Start。
 *
 * Folding: the depth after a line is the sum of m_FoldNet of all lines
 * above it; a line whose m_FoldNet > m_FoldMin starts a foldable block.
 * 摺疊：某一行之後的深度，為它及其上方所有行 m_FoldNet 的總和；
 * m_FoldNet > m_FoldMin 的行就是可摺疊區塊的開頭。
 */
struct MadLine
{
    /// The pieces that make up the line. 組成此行的各段區塊。
    xm::BlockVector         m_Blocks;
    vector <MadRowIndex>    m_RowIndices;
    wxFileOffset            m_Size;         // data size, include m_NewLineSize
    /// Bytes of the newline at the end (0 for the last line without newline).
    /// 行尾換行字元的位元組數（最後一行沒有換行時為 0）。
    wxByte                  m_NewLineSize;
    /// Newline style of this line. 此行的換行類型。
    const wxm::NewLineChar* m_nl;

    MadLineState            m_State;

    vector <BracePairIndex> m_BracePairIndices;

    // code folding
    wxInt16                 m_FoldNet = 0;      // depth change of this line
    wxInt16                 m_FoldMin = 0;      // lowest depth reached in this line (<= 0)
    // indentation folding (FoldIndent=Yes): the fold values of block comments and the
    // indentation of the line (-1: blank or comment line, -2: inside a block comment)
    wxInt16                 m_FoldIndent = -1;
    wxInt8                  m_FoldCNet = 0;
    wxInt8                  m_FoldCMin = 0;
    bool                    m_FoldHidden = false; // line is hidden inside a collapsed block
    bool                    m_Folded = false;   // this line is the header of a collapsed block
    int                     m_FoldCount = 0;    // number of lines hidden by this header

    /// True if this line starts a foldable block. 此行是否為可摺疊區塊的開頭。
    bool IsFoldHeader() const { return m_FoldNet > m_FoldMin; }

    MadLine():m_Size(0), m_NewLineSize(0), m_nl(&wxm::g_nl_none)
    {
    }
    void Reset();
    void Empty();
    bool IsEmpty() { return m_Size == 0; }

    // if false return 0 ; else return 0x0D or 0x0A
    /// @return 0x0D or 0x0A if the line ends with a newline, otherwise 0.
    /// 若此行以換行字元結尾，傳回 0x0D 或 0x0A，否則傳回 0。
    ucs4_t LastUCharIsNewLine(xm::Encoding *encoding);
    bool FirstUCharIs0x0A(xm::Encoding *encoding);

    wxByte Get(wxFileOffset pos)                            // get 1 byte
    {
        wxASSERT(pos >= 0 && pos < m_Size);

        xm::BlockIterator biter = m_Blocks.begin();
        if(pos >= biter->m_Size)
            do
            {
                pos -= biter->m_Size;
                ++biter;
            }
            while(pos >= biter->m_Size);

        return biter->Get(pos);
    }

    void Get(wxFileOffset pos, wxByte *buf, size_t size)    // get n bytes
    {
        wxASSERT(pos >= 0 && pos + (wxFileOffset)size <= m_Size);
        if (size == 0)
            return;

        xm::BlockIterator biter = m_Blocks.begin();
        if(pos >= biter->m_Size)
        {
            do
            {
                pos -= biter->m_Size;
            }
            while(pos >= (++biter)->m_Size);
        }

        size_t cnt;
        while(true)
        {
            cnt=size;
            if(wxFileOffset(pos+cnt) > biter->m_Size) cnt=(size_t)(biter->m_Size-pos);
            biter->Get(pos, buf, cnt);
            if((size-=cnt)==0) break;

            pos=0;
            buf+=cnt;
            ++biter;
        }
    }


    /// Number of display rows (0 if hidden by folding). 顯示列數（被摺疊隱藏時為 0）。
    size_t RowCount()
    {
        return m_FoldHidden ? 0 : m_RowIndices.size() - 1;
    }
    /// Number of rows, also for hidden lines. 列數，隱藏的行也照算。
    size_t RealRowCount()
    {
        return m_RowIndices.size() - 1;
    }
};

//==================================================

typedef xm::UCQueue::iterator      UCQueueIterator;
typedef list<MadLine>::iterator    MadLineIterator;
typedef vector<wxString>::iterator MadStringIterator;

/**
 * @brief The list of all lines, with bookmarks.
 *        所有行的串列，並管理書籤。
 *
 * Bookmarks are stored as iterators, so they move with their lines; erase()
 * removes the bookmark of an erased line.
 * 書籤以迭代器保存，因此會跟著所在的行移動；erase() 會一併移除被刪除行的書籤。
 */
class MadLineList : public list <MadLine>
{
    list<MadLineIterator> m_BookmarkList;

public:
    MadLineList();

    void ToggleBookmark( MadLineIterator position );      // toggle bookmark from given position
    int  GetNextBookmark( MadLineIterator position );     // return line number, or -1 if no bookmars
    int  GetPreviousBookmark( MadLineIterator position ); // return line number from the end to the beginning, or -1
    bool Bookmarked( MadLineIterator position );
    void ClearAllBookmarks();
    bool BookmarkExist() { return !m_BookmarkList.empty(); }

    /// Bookmarks as line numbers (kept across reloads). 以行號表示的書籤（重新載入時保留）。
    LineNumberList SaveBookmarkLineNumberList() const;
    void RestoreBookmarkByLineNumberList(const LineNumberList& linenums);

    MadLineIterator erase( MadLineIterator position );

private:
    // it is private because bookmarks removal is not implemented yet for it
    // in this way if someone try to use it, he will get compiler error
    MadLineIterator erase( MadLineIterator first, MadLineIterator last )
        { return list<MadLine>::erase(first, last); }
};
typedef list<MadLineIterator>::iterator  MadBookmarkIterator;

class MadEdit;
class MadSyntax;
struct MadSyntaxRange;

/**
 * @brief The text buffer of one MadEdit: lines, file data, encoding,
 *        syntax state and word wrapping.
 *        一個 MadEdit 的文字緩衝區：管理各行、檔案資料、編碼、語法狀態與自動換行。
 */
class MadLines: public xm::UChar32BytesMapper
{
private:
    friend class MadEdit;
    friend struct wxm::InFrameWXMEdit;
    friend class MadSyntax;
    friend struct wxm::WXMSearcher;

    MadEdit       *m_MadEdit;
    MadSyntax     *m_Syntax;
    xm::Encoding  *m_Encoding;

    MadLineList m_LineList;
    size_t m_LineCount, m_RowCount;         // line counts
    wxFileOffset m_Size;                    // total size

    /// Syntax state after the last line. 最後一行之後的語法狀態。
    MadLineState m_EndState;

    /// The opened file (nullptr for a new file). 開啟的檔案（新檔案時為 nullptr）。
    MadFileData *m_FileData;
    /// Temporary file that holds data moved away while saving. 儲存時用來存放被搬移資料的暫存檔。
    MadFileData *m_TmpFileData;

    /// All inserted text. 所有插入的文字。
    MadMemData *m_MemData;

    wxString    m_Name;
    bool        m_ReadOnly;
    int         m_MaxLineWidth;             //max pixel width of line/row

    wxByte          *m_WriteBuffer;
    vector<wxByte>  m_WriteBufferVector;

private:

    void Empty(bool freeAll);
    void Clear(bool freeAll);

    size_t ReformatCount;
    // reformat single line, return the state of line-end
    /**
     * @brief Re-scan one line: newline type, display rows (word wrap), braces,
     *        syntax state at its end, and folding values.
     *        重新掃描一行：換行類型、顯示列（自動換行）、括號、行尾的語法狀態與摺疊值。
     */
    MadLineState Reformat(MadLineIterator iter);
    // reformat lines in [first,last]
    size_t Reformat(MadLineIterator first, MadLineIterator last);
    // FoldIndent=Yes: indentation of a line for folding (see MadLine::m_FoldIndent)
    int FoldIndentOf(const UnicodeString &ustr, const MadLineState &state);
    // FoldIndent=Yes: turn the indentation of all lines into fold depth changes
    void ComputeIndentFolds();

    /// Update the syntax state for one char while reformatting (also records braces).
    /// 重新排版時，依一個字元更新語法狀態（同時記錄括號位置）。
    void DoCheckState(MadLineIterator iter, wxm::ExtUCQueue& ucqueue, xm::CharUnit& cu, ucs4_t prevuc, ucs4_t& lastuc, int& notSpaceCount, size_t& eatUCharCount, int& index, size_t& length, size_t bracepos, int*& bracexpos, int& bracexpos_count, MadLineState& state, MadStringIterator& sit, MadStringIterator& sitend, bool BeginOfLine, MadSyntaxRange*& srange);

    // Recount all lines' width
    /// Recompute the rows of all lines, e.g. after the font or wrap width changed.
    /// 重新計算所有行的顯示列，例如字型或換行寬度改變後。
    void RecountLineWidth(void);

    /// End the current row; with word wrap by words, the word that doesn't fit moves to the next row.
    /// 結束目前的列；以字為單位自動換行時，放不下的字會移到下一列。
    void DoWordWrap(MadLineIterator iter, wxm::BraceXPosAdjustor& brxpos_adj, bool word_canmove, bool canbreak, MadRowIndex& rowidx, size_t& rowlen, size_t& rowidx_idx, wxm::NoWrapData& nowrap);
    /// Track the bytes/width since the last possible break point. 記錄自上一個可斷行處以來的位元組數與寬度。
    void NoWrapAccumulate(wxm::NoWrapData& nowrap, int ucwidth, size_t uclen, bool canbreak);
    /// The line as UTF-16 (for ICU line breaking and folding). 以 UTF-16 取得該行（供 ICU 斷行與摺疊使用）。
    UnicodeString DumpUTF16String(MadLineIterator iter);

    // append lit2 after lit1
    void Append(const MadLineIterator &lit1, const MadLineIterator &lit2);

    // write to fd or file if which one isn't Null
    void WriteBlockToData(MadOutData *fd, const xm::BlockIterator &bit);
    /// Write all lines to @p file; blocks in @p oldfd are redirected to @p newfd.
    /// 將所有行寫入 @p file；原本指向 @p oldfd 的區塊改為指向 @p newfd。
    void WriteToFile(wxFile &file, MadFileData *oldfd, MadFileData *newfd);

    /// Size of the temporary file needed to save in place (see SaveToFile()).
    /// 原地儲存時所需的暫存檔大小（參見 SaveToFile()）。
    wxFileOffset GetMaxTempSize(const wxString &filename);

    /// Let the syntax tokenizer use this buffer and the editor's font. 讓語法斷詞器使用此緩衝區與編輯器的字型。
    void InitFileSyntax();

public:
    MadLines(MadEdit *madedit);
    virtual ~MadLines();

    /**
     * @brief Open a file: detect the encoding (unless given) and the syntax,
     *        and split it into lines.
     *        開啟檔案：偵測編碼（除非已指定）與語法，並切分成各行。
     * @param hexmode open for the hex editor (no syntax by file name) 以十六進位模式開啟
     */
    bool LoadFromFile(const wxString& filename, const std::wstring& encoding=wxEmptyString, bool hexmode=false);
    /**
     * @brief Save to @p filename.
     *        儲存到 @p filename。
     *
     * Saving to the opened file itself writes only the changed blocks back;
     * data in the file that would be overwritten before it is read is first
     * moved to memory, or to a temporary file in @p tempdir if one is given
     * (MadEdit::SaveToFile() does that when free memory is low).
     * 儲存回原本開啟的檔案時，只會寫回有變動的區塊；檔案中那些會在讀取前就被
     * 覆寫的資料，會先搬到記憶體；若有指定 @p tempdir，則搬到該目錄中的暫存檔
     * （可用記憶體不足時，MadEdit::SaveToFile() 會指定）。
     */
    bool SaveToFile(const wxString& filename, const wxString& tempdir);
    wxFileOffset GetSize() { return m_Size; }

// Decoding state: a small buffer over the bytes of the current line.
// 解碼狀態：目前所在行位元組的小型緩衝區。
private:  // NextUChar()
    wxByte          *m_NextUChar_Buffer;
    size_t          m_NextUChar_BufferStart;
    size_t          m_NextUChar_BufferSize;
    wxFileOffset    m_NextUChar_BufferNextPos;
    bool            m_NextUChar_BufferLoadNew;
    void LoadNewBuffer();


    MadLineIterator m_NextUChar_LineIter;
    wxFileOffset    m_NextUChar_LineSize;
    wxFileOffset    m_NextUChar_Pos;

    /// The syntax was chosen by the user (don't detect it on save). 語法由使用者手動選擇（儲存時不重新偵測）。
    bool m_manual;

    UErrorCode m_line_bi_status;
    /// ICU line break iterator for word wrap by words. 以字為單位自動換行時使用的 ICU 斷行迭代器。
    boost::scoped_ptr<BreakIterator> m_line_bi;

    virtual void MoveUChar32Bytes(xm::UCQueue &ucqueue, ucs4_t uc, size_t len) override;
    virtual ubyte* BufferLoadBytes(int64_t& rest, size_t buf_len) override;

    bool NextUCharIs0x0A(void);

    /// Choose the syntax again from the file name (after Save As). 依檔名重新選擇語法（另存新檔後）。
    void DetectSyntax(const wxString &filename);

    /// Use a forced encoding or a BOM, if any. 若有強制指定的編碼或 BOM，則使用它。
    bool PresetFileEncoding(const std::wstring& encoding, const wxByte* buf, size_t sz);
    /// Choose the encoding: given, BOM, detected, or the default. 選擇編碼：指定的、BOM、偵測結果，或預設值。
    void SetFileEncoding(const std::wstring& encoding, const std::wstring& defaultenc,
                         const wxByte* buf, size_t sz, bool skip_utf8);

    int FindStringCase(wxm::ExtUCQueue &ucqueue, MadStringIterator begin,
                   const MadStringIterator &end, size_t &len);

    // the [begin,end) iter must be lower case
    int FindStringNoCase(wxm::ExtUCQueue &ucqueue, MadStringIterator begin,
                   const MadStringIterator &end, size_t &len);

    typedef int (MadLines::*FindStringPtr)(wxm::ExtUCQueue &ucqueue,
                MadStringIterator begin, const MadStringIterator &end, size_t &len);

    FindStringPtr FindString;

public:
    void SetManual(bool manual) { m_manual = true; }
    void SetEncoding(xm::Encoding *encoding);

    /// Start decoding line @p iter at byte @p pos. 從 @p iter 這一行的第 @p pos 個位元組開始解碼。
    void InitNextUChar(const MadLineIterator &iter, const wxFileOffset pos);

    /// Decode the next char and append it to @p ucqueue; false at the end of the line.
    /// 解碼下一個字元並附加到 @p ucqueue；到行尾時傳回 false。
    bool NextUChar(xm::UCQueue &ucqueue);
    bool NextUChar(wxm::ExtUCQueue &ucq)
    {
        bool r = NextUChar(ucq.q);
        if (r)
            ucq.IncIndex();
        return r;
    }

    // should not frequently use this, it's slowly
    // if no, return xm::CharUnit(0, 0)
    xm::CharUnit PreviousUChar(/*IN_OUT*/MadLineIterator &lit, /*IN_OUT*/wxFileOffset &linepos);
};


#endif
