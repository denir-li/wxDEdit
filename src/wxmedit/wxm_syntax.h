///////////////////////////////////////////////////////////////////////////////
// Name:        wxmedit/wxm_syntax.h
// Description: Syntax Parsing and Syntax File Management
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_syntax.h
 * @brief Syntax definitions (.syn), color schemes (.sch/.att) and the
 *        syntax highlighting tokenizer.
 *        語法定義檔（.syn）、配色方案（.sch/.att）與語法高亮度斷詞器。
 *
 * A MadSyntax object is built from one syntax_*.syn file. It knows the
 * comment, string, range and keyword rules of a language, the colors of
 * every element, and the code folding rules. The editor asks it to split
 * each displayed row into colored words with InitNextWord1(),
 * InitNextWord2() and NextWord().
 *
 * 一個 MadSyntax 物件由一個 syntax_*.syn 檔建立，記錄該語言的註解、字串、
 * 範圍與關鍵字規則、各元素的顏色，以及程式碼摺疊規則。編輯器透過
 * InitNextWord1()、InitNextWord2() 與 NextWord() 把每一個顯示列切成
 * 帶顏色的字（word）。
 */
#ifndef _WXM_SYNTAX_H_
#define _WXM_SYNTAX_H_

#include "wxm_lines.h"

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
# include <wx/colour.h>
# include <wx/string.h>
#endif
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <boost/unordered_set.hpp>
using boost::unordered_set;

#include <map>
#include <vector>
using std::vector;


/// Set of keywords of one keyword group (lower-cased if case-insensitive).
/// 一個關鍵字群組的關鍵字集合（不分大小寫時存成小寫）。
typedef unordered_set<wxString, wxStringHash> MadKeywordSet;


/// Font style bits of a syntax element; can be combined with '|'.
/// 語法元素的字型樣式位元，可用 '|' 組合。
enum MadFontStyle { fsNone=0, fsBold=1, fsItalic=2, fsUnderline=4, fsStrikeOut=8 };
typedef int MadFontStyles;

/**
 * @brief Display attributes of a syntax element (colors and font style).
 *        語法元素的顯示屬性（前景色、背景色與字型樣式）。
 *
 * wxNullColour means "not set": the text color or the background of the
 * current range is used instead.
 * wxNullColour 代表「未設定」，此時改用一般文字顏色或目前範圍的背景色。
 */
struct MadAttributes    // font attributes
{
    wxColour color;        // text color
    wxColour bgcolor;      // background color
    MadFontStyles style;   // style
    MadAttributes():color(wxNullColour),bgcolor(wxNullColour),style(fsNone)
    {}
};

/**
 * @brief A user defined range (CustomRange=id begin end bgcolor).
 *        使用者自訂的範圍（CustomRange=編號 開始字串 結束字串 背景色）。
 *
 * Inside a range (for example the PHP code inside HTML) only the keywords,
 * strings and comments that list the range id in their InRange take effect,
 * and the background uses bgcolor. An end string of "\n" ends the range at
 * the end of the line.
 * 在範圍內（例如 HTML 中的 PHP 程式碼）只有 InRange 列出此範圍編號的
 * 關鍵字、字串與註解才會生效，背景使用 bgcolor。結束字串為 "\n" 時，
 * 範圍在行尾結束。
 */
struct MadSyntaxRange
{
    unsigned long id;
    wxString begin;
    wxString end;
    wxColour bgcolor;
    MadSyntaxRange():id(0),bgcolor(wxNullColour)
    {}
};

/**
 * @brief One keyword group of a syntax file ([n.Name] section).
 *        語法檔中的一個關鍵字群組（[編號.名稱] 區段）。
 *
 * m_InRange lists the range ids where the group is active (0 = outside of
 * all ranges). m_Keywords holds the words of the "Keyword=" line.
 * m_InRange 列出此群組生效的範圍編號（0 表示不在任何範圍內）；
 * m_Keywords 存放 "Keyword=" 那一行的所有關鍵字。
 */
struct MadSyntaxKeyword
{
    wxString m_Name;
    MadAttributes m_Attr;
    vector < int > m_InRange;
    MadKeywordSet m_Keywords;
    bool m_CaseSensitive;

    MadSyntaxKeyword() : m_CaseSensitive(false)
    {}
};

/**
 * @brief The built-in syntax elements; index of MadSyntax::m_SystemAttributes.
 *        內建的語法元素，用來索引 MadSyntax::m_SystemAttributes。
 *
 * aeText: normal text 一般文字; aeDelimiter: delimiters 分隔字元;
 * aeSpace: spaces and tabs 空白與 Tab; aeNumber: numbers 數字;
 * aeString: strings 字串; aeComment: comments 註解;
 * aeDirective: preprocessor directives 前置處理指令;
 * aeSpecialWord: words after SpecialWordPrefix 特殊字;
 * aeLineNumber: the line number area 行號區; aeActiveLine: the current line
 * 目前所在行; aeBookmark: bookmarked lines 書籤行; aeNone: count 數量。
 */
enum MadAttributeElement
{
    aeText, aeDelimiter, aeSpace, aeNumber, aeString, aeComment, aeDirective,
    aeSpecialWord, aeLineNumber, aeActiveLine, aeBookmark, aeNone
};

/**
 * @brief Tokenizer state while scanning a line.
 *        掃描一行時斷詞器的狀態。
 *
 * Each id is 1-based; 0 means "not inside". The state at the beginning of
 * every line is kept in MadLineState so a line can be drawn without
 * scanning the lines above it.
 * 各編號從 1 開始，0 代表「不在其中」。每一行開頭的狀態另存於
 * MadLineState，因此繪製某一行時不必重新掃描上面的所有行。
 */
struct MadState
{
    /// Current custom range id. 目前所在的自訂範圍編號。
    wxByte rangeid;
    /// Current block comment (index of BlockComment + 1). 目前的區塊註解（BlockComment 索引 + 1）。
    wxByte blkcmtid;
    /// Current line comment (index of LineComment + 1). 目前的行註解（LineComment 索引 + 1）。
    wxByte linecmt;
    /// Current string (index of StringChar + 1). 目前的字串（StringChar 索引 + 1）。
    wxByte stringid;
    /// Non-zero inside a preprocessor directive. 非 0 表示在前置處理指令中。
    wxByte directive;
    void Reset()
    {
        rangeid=blkcmtid=stringid=linecmt=directive=0;
    }
};


class MadEdit;
class wxFileConfig;
namespace wxm
{
    struct WXMEncoding;
    struct InFrameWXMEdit;
}

/**
 * @brief A syntax definition with its colors, its tokenizer and its folding rules.
 *        語法定義，包含其顏色設定、斷詞器與摺疊規則。
 *
 * Static members manage the list of all syntax files and color schemes
 * found in the syntax directories (loaded once, on first use).
 * Non-static members describe one language.
 *
 * 靜態成員管理在語法目錄中找到的所有語法檔與配色方案（第一次使用時
 * 才載入一次）；非靜態成員則描述單一語言。
 *
 * Tokenizer usage 斷詞器的用法:
 * @code
 * syn->InitNextWord1(lines, wordbuf, widthbuf, font, size, family); // once 一次
 * syn->InitNextWord2(lineiter, row);   // for every row 每一列
 * while((len = syn->NextWord(width)) != 0) { draw nw_Word with nw_Color ... }
 * @endcode
 */
class MadSyntax
{
private: // syntax files manager
    static wxString s_AttributeFilePath;
    static bool s_Loaded;
    /// Scan all syntax paths for syntax_*.syn, *.sch and the .list files.
    /// 掃描所有語法目錄，讀入 syntax_*.syn、*.sch 與各 .list 檔。
    static void LoadSyntaxFiles();
public:
    /// Set the user directory where .att and user .sch files are saved.
    /// 設定儲存 .att 與使用者 .sch 檔的使用者目錄。
    static void SetAttributeFilePath(const wxString &path) // where to load/save .clr files
    {
        s_AttributeFilePath=path;
    }
    /// Add a directory that contains syntax files (searched in the order added).
    /// 加入一個存放語法檔的目錄（依加入順序搜尋）。
    static void AddSyntaxFilesPath(const wxString &path);
    /// Number of syntaxes; index 0 is always "Plain Text".
    /// 語法數量；索引 0 永遠是「純文字」。
    static size_t GetSyntaxCount();
    /// Translated title of syntax @p index. 第 @p index 個語法的翻譯後標題。
    static wxString GetSyntaxTitle(size_t index); //index must < GetSyntaxCount()
    /// Full path of the .syn file of syntax @p index. 第 @p index 個語法的 .syn 完整路徑。
    static wxString GetSyntaxFile(size_t index); //index must < GetSyntaxCount()
    /// Full path of the .syn file by (translated) title. 依（翻譯後的）標題取得 .syn 完整路徑。
    static wxString GetSyntaxFileByTitle(const wxString &title);
    /// Path of the user's .att color file of a syntax. 取得某語法的使用者 .att 顏色檔路徑。
    static wxString GetAttributeFileByTitle(const wxString &title);

    // if title was not found it will return a default MadSyntax obj
    /// @return a new MadSyntax (caller deletes it). 傳回新建的 MadSyntax（由呼叫端 delete）。
    static MadSyntax* GetSyntaxByTitle(const wxString &title);

    // below functions will return nullptr if not found
    /// Look up extension.list (case-insensitive). 查詢 extension.list（不分大小寫）。
    static MadSyntax* GetSyntaxByExt(const wxString &ext);
    /// Look up firstline.list with the first non-empty line (e.g. "#!/bin/sh").
    /// 以第一個非空白行查詢 firstline.list（例如 "#!/bin/sh"）。
    static MadSyntax* GetSyntaxByFirstLine(const wxByte* data, int size);
    /// Look up filename.list (e.g. "Makefile"). 查詢 filename.list（例如 "Makefile"）。
    static MadSyntax* GetSyntaxByFileName(const wxString &filename);

    // .sch files management functions
    /// Number of color schemes; built-in ones end with '*'. 配色方案數量；內建方案名稱以 '*' 結尾。
    static size_t GetSchemeCount();
    static wxString GetSchemeName(size_t index);
    /// Find the .sch file of a scheme; @p star is set for built-in (read-only) schemes.
    /// 找出配色方案的 .sch 檔；內建（唯讀）方案會將 @p star 設為 true。
    static wxString GetSchemeFileByName(const wxString &schname, MadSyntax *default_syn, bool &star);
    /// Apply a scheme; with SchemeKeywordColors=No the keyword colors are kept.
    /// 套用配色方案；若語法設定 SchemeKeywordColors=No，則保留關鍵字顏色。
    static bool LoadScheme(const wxString &schname, MadSyntax *syn); // apply scheme to syn
    /// Save the colors of @p syn as a user scheme (built-in schemes can't be overwritten).
    /// 將 @p syn 的顏色存成使用者配色方案（內建方案不可覆寫）。
    static bool SaveScheme(const wxString &schname, MadSyntax *syn); // save scheme from syn
    static bool DeleteScheme(const wxString &schname);

private:
    friend class MadEdit;
    friend class MadLines;
    friend struct wxm::InFrameWXMEdit;
    MadAttributes m_SystemAttributes[aeNone];

    /// Read every entry of a .syn / .sch / .att file. 讀入 .syn / .sch / .att 檔的所有設定項目。
    void  ParseSyntax(const wxString &filename);
    /// Attributes of a built-in element by its name in the file (e.g. "comment").
    /// 依檔案中的名稱（例如 "comment"）取得內建元素的屬性。
    MadAttributes *GetAttributes(const wxString &name);
    /// Find or create a keyword group by section name. 依區段名稱尋找或建立關鍵字群組。
    MadSyntaxKeyword *GetCustomKeyword(const wxString &name);

    /// Parse a color name or RRGGBB; "None" gives wxNullColour. 解析顏色名稱或 RRGGBB；"None" 代表 wxNullColour。
    void  SetColor(const wxString &value, wxColour &c);
    /// Parse "Bold Italic Underline". 解析 "Bold Italic Underline" 樣式字串。
    void  SetStyle(const wxString &value, MadFontStyles &fs);
    /// Parse a list of range ids. 解析範圍編號清單。
    void  SetInRange(const wxString &value, vector < int > &ir);

    /// Untranslated title ("Title=" entry). 未翻譯的標題（"Title=" 項目）。
    wxString            m_Title;
public:
    wxString            GetTitle() { return wxGetTranslation(m_Title); }
    /// Keywords and folding words are case-sensitive. 關鍵字與摺疊關鍵字是否區分大小寫。
    bool                m_CaseSensitive;
    /// Characters that separate words (spaces always do). 分隔字的字元（空白一定是分隔字元）。
    wxString            m_Delimiter;
    /// Line comment leaders, e.g. "//". 行註解起始字串，例如 "//"。
    vector < wxString > m_LineComment;
    /// Block comment start strings, e.g. "/*". 區塊註解開始字串，例如 "/*"。
    vector < wxString > m_BlockCommentOn;
    /// Matching block comment end strings, e.g. "*/". 對應的區塊註解結束字串，例如 "*/"。
    vector < wxString > m_BlockCommentOff;
    /// Escape character, e.g. '\\'. 跳脫字元，例如 '\\'。
    wxString            m_EscapeChar;
    bool                m_EscapeInString; // EscapeCharInString=No: no escapes in strings (Markdown code spans)
    bool                m_SchemeKeywordColors; // SchemeKeywordColors=No: schemes keep the keyword colors (log files)
    /// Characters that start and end a string, e.g. "\"'". 字串的開始與結束字元，例如 "\"'"。
    wxString            m_StringChar;
    /// First character of a directive, e.g. '#'. 前置處理指令的開頭字元，例如 '#'。
    wxString            m_DirectiveLeading;
    /// Characters that may start a keyword although they are delimiters (e.g. '@').
    /// 雖是分隔字元但可作為關鍵字開頭的字元（例如 '@'）。
    wxString            m_KeywordPrefix;
    /// A word starting with one of these chars is a "special word" (e.g. '$' variables).
    /// 以這些字元開頭的字視為「特殊字」（例如以 '$' 開頭的變數）。
    wxString            m_SpecialWordPrefix;
    /// Typing Enter after this char adds one indentation level. 在此字元後按 Enter 會多縮排一層。
    wxString            m_IndentChar;
    /// Typing this char at the start of a line removes one indentation level.
    /// 在行首輸入此字元會減少一層縮排。
    wxString            m_UnindentChar;
    /// Opening braces for brace matching. 括號配對用的左括號。
    vector < wxString > m_LeftBrace;
    /// Closing braces for brace matching. 括號配對用的右括號。
    vector < wxString > m_RightBrace;
    /// Auto-completed pairs: typing a left char inserts the right char.
    /// 自動補全的成對字元：輸入左字元時自動插入右字元。
    wxString            m_AutoCompleteLeftChar;
    wxString            m_AutoCompleteRightChar;
    /// Default encoding for files of this syntax ("Encoding=" entry). 此語法檔案的預設編碼（"Encoding=" 項目）。
    std::wstring        m_Encoding;

    /// Ranges where strings / line comments / block comments are recognized.
    /// 可辨識字串／行註解／區塊註解的範圍。
    vector < int >      m_StringInRange;
    vector < int >      m_LineCommentInRange;
    vector < std::vector < int > >m_BlockCommentInRange;

    bool                m_LineCommentAtBOL; // for diff/patch syntax
    bool                m_LineCommentIndented; // LineCommentAtBOL=Indented: spaces before are allowed
    bool                m_LineCommentWholeWord; // LineCommentWholeWord=Yes: e.g. REM only as a word, not in "premium"
    bool                m_DirectiveLeadingAtBOL;

    /// All custom ranges, and their begin strings (same order).
    /// 所有自訂範圍，以及其開始字串（順序相同）。
    vector < MadSyntaxRange > m_CustomRange; // user defined ranges
    vector < wxString >       m_RangeBeginString;

    vector < MadSyntaxKeyword > m_CustomKeyword; // user defined keywords

    /// True if the syntax has comments/strings/ranges/directives, i.e. the
    /// per-line state must be tracked.
    /// 語法含有註解、字串、範圍或前置處理指令時為 true，表示需要追蹤每一行的狀態。
    bool m_CheckState;

    // ---- code folding (FoldBraces / FoldOpen / FoldClose / FoldMiddle / FoldFirstWordOnly) ----
    /// A folding keyword (FoldOpen/FoldClose/FoldMiddle). 摺疊關鍵字（FoldOpen/FoldClose/FoldMiddle）。
    struct FoldWord
    {
        std::vector<ucs4_t> word;     // lower-cased when !m_CaseSensitive
        std::vector<ucs4_t> lastword; // non-empty: only counts when the line's last word is this (e.g. TTL "if>then")
    };
    /// FoldBraces=: pairs of single characters, e.g. "{}". FoldBraces=：成對的單一字元，例如 "{}"。
    vector < ucs4_t >   m_FoldBraceOpen;
    vector < ucs4_t >   m_FoldBraceClose;
    /// Words that open a block, e.g. "if". 開啟區塊的關鍵字，例如 "if"。
    vector < FoldWord > m_FoldOpen;
    /// Words that close a block, e.g. "endif". 結束區塊的關鍵字，例如 "endif"。
    vector < FoldWord > m_FoldClose;
    /// Words that close and reopen a block, e.g. "else". 結束後再開啟區塊的關鍵字，例如 "else"。
    vector < FoldWord > m_FoldMiddle;
    /// Only the first word of a line counts (TTL, ASPECT, UEFI shell). 只有每行第一個字算數（TTL、ASPECT、UEFI shell）。
    bool                m_FoldFirstWordOnly;
    bool                m_FoldStatementStart;  // keywords only count at statement start (shell)
    bool                m_FoldComment;         // multi-line block comments are foldable
    bool                m_FoldIndent;          // blocks are defined by indentation (Python)

    /// True if this syntax defines any folding rule. 此語法是否定義了任何摺疊規則。
    bool HasFolding() const
    {
        return !m_FoldBraceOpen.empty() || !m_FoldOpen.empty() || m_FoldComment || m_FoldIndent;
    }
    // scan one line (without strings/comments); net: depth change, minv: lowest depth reached (<=0)
    /**
     * @brief Compute the fold depth change of one line.
     *        計算一行造成的摺疊深度變化。
     * @param ustr  the line text 該行文字
     * @param state tokenizer state at the beginning of the line 該行開頭的斷詞器狀態
     * @param net   [out] depth change of the line (+1 opens a block) 該行的深度變化（+1 表示開啟一個區塊）
     * @param minv  [out] lowest relative depth reached in the line (<= 0);
     *              e.g. "else" gives net 0, minv -1
     *              該行中達到的最低相對深度（<= 0），例如 "else" 的 net 為 0、minv 為 -1
     */
    void ComputeFold(const UnicodeString &ustr, const MadLineState &state, int &net, int &minv);

public:
    /// Load a .syn file; @p loadAttr also loads the user's colors (.att) or the default scheme.
    /// 載入 .syn 檔；@p loadAttr 為 true 時同時載入使用者顏色（.att）或預設配色方案。
    MadSyntax(const wxString &filename, bool loadAttr = true);
    /// An empty "Plain Text" syntax. 空的「純文字」語法。
    MadSyntax(bool loadAttr = true);
    ~MadSyntax();

    void LoadFromFile(const wxString &filename);
    /// Clear all rules and set the default colors. 清除所有規則並設定預設顏色。
    void Reset();
    void LoadAttributes(const wxString &file = wxEmptyString); // if file IsEmpty, load from default .att file
    void SaveAttributes(const wxString &file = wxEmptyString); // if file IsEmpty, save to default .att file
    /// Copy colors and styles from @p syn; @p add also appends extra ranges/keyword groups.
    /// 從 @p syn 複製顏色與樣式；@p add 為 true 時也附加多出的範圍與關鍵字群組。
    void AssignAttributes(MadSyntax *syn, bool add = false); // assign attributes from syn

    /// True if @p range is one of @p InRangeVector. @p range 是否在 @p InRangeVector 之中。
    bool IsInRange(int range, vector < int >&InRangeVector);
    /// Find a custom range by id (nullptr if not found). 依編號尋找自訂範圍（找不到時傳回 nullptr）。
    MadSyntaxRange *GetSyntaxRange(int rangeid);

    MadAttributes *GetAttributes(MadAttributeElement ae)
    {
        return m_SystemAttributes + ae;
    }
    static wxString GetAttributeName(MadAttributeElement ae);

    /// Space, tab, CR, LF, VT or FF. 空白、Tab、CR、LF、VT 或 FF。
    bool IsSpace(ucs4_t uc)
    {
        return (uc == 0x20 || (uc <= 0x0D && uc >= 0x09));
    }

    /// True if @p uc is listed in Delimiter= (only chars < 0x100). @p uc 是否列於 Delimiter=（只限 < 0x100 的字元）。
    bool IsDelimiter(ucs4_t uc)
    {
        return (uc < 0x100 && m_Delimiter.Find(wxChar(uc))>=0);
    }
    bool IsNotDelimiter(ucs4_t uc)
    {
        return (uc < 0x100 && m_Delimiter.Find(wxChar(uc))<0 && !IsSpace(uc));
    }

    /// Select the color and font of the next word. 選定下一個字的顏色與字型。
    void SetAttributes(MadAttributeElement ae)
    {
        SetAttributes(m_SystemAttributes+ae);
    }
    void SetAttributes(MadAttributes *attr);

/*
 * Working state of the tokenizer (prefix nw_ = NextWord).
 * 斷詞器的工作狀態（前綴 nw_ 代表 NextWord）。
 *
 * nw_ucqueue holds the characters read ahead from the line; nw_FirstIndex is
 * how far the state machine has looked into it, nw_RestCount how many chars
 * of the queue belong to the next word(s) with the same state.
 * nw_ucqueue 存放從該行預先讀入的字元；nw_FirstIndex 是狀態機已檢查到的
 * 位置，nw_RestCount 則是佇列中屬於下一個（同狀態）字的字元數。
 */
private: // for NextWord()
    MadLines    *nw_MadLines;
    MadEdit     *nw_MadEdit;
    xm::Encoding *nw_Encoding;
    ucs4_t      *nw_Word;
    int         *nw_Widths;
    wxString    nw_FontName;
    int         nw_FontSize;
    int         nw_FontFamily;

    size_t      nw_MaxKeywordLen;

    MadState nw_State, nw_NextState;

    size_t nw_NotSpaceCount;
    bool nw_ContainCommentOff;
    bool nw_CommentUntilEOL;
    bool nw_BeginOfLine;
    /// Used by LineCommentWholeWord: is the comment leader a whole word?
    /// 供 LineCommentWholeWord 使用：行註解起始字串是否為完整的字？
    ucs4_t nw_LastPopped; // the char before the queue (0 at the beginning of the line)
    bool LineCommentIsWord(size_t first, size_t len);

    MadSyntaxRange *nw_SynRange;

    ucs4_t nw_StringChar, nw_EscapeChar;

    MadLineIterator nw_LineIter;
    MadRowIndexIterator nw_RowIndexIter;

    int nw_LineWidth;
    size_t nw_FirstIndex;
    size_t nw_RestCount;
    size_t nw_MaxLength;
    xm::UCQueue nw_ucqueue;

    bool nw_EndOfLine;
    wxColor nw_Color, nw_BgColor, nw_CurrentBgColor;
    wxFont *nw_Font;

    /**
     * @brief Find which string of [begin, end) starts at ucqueue[first].
     *        找出 [begin, end) 中哪一個字串出現在 ucqueue[first]。
     *
     * More characters are read into the queue when needed (but not past the
     * end of the line).
     * 必要時會再讀入更多字元到佇列中（但不會超過行尾）。
     * @return 1-based index of the found string, 0 if none; @p len is its length.
     *         找到的字串索引（從 1 開始），找不到時為 0；@p len 為其長度。
     */
    int FindStringCase(xm::UCQueue & ucqueue, size_t first,
                   MadStringIterator begin, const MadStringIterator & end,
                   size_t & len);
    int FindStringNoCase(xm::UCQueue & ucqueue, size_t first,
                   MadStringIterator begin, const MadStringIterator & end,
                   size_t & len);

    typedef int (MadSyntax::*FindStringPtr)(xm::UCQueue & ucqueue, size_t first,
                   MadStringIterator begin, const MadStringIterator & end,
                   size_t & len);
    /// FindStringCase or FindStringNoCase, depending on m_CaseSensitive.
    /// 依 m_CaseSensitive 指向 FindStringCase 或 FindStringNoCase。
    FindStringPtr FindString;

public:
    /// Prepare the tokenizer for drawing: output buffers and font.
    /// 為繪製做準備：設定輸出緩衝區與字型。
    void InitNextWord1(MadLines *madlines, ucs4_t *word, int *widths, const wxString &fontname, int fontsize, int fontfamily);
    /// Start tokenizing row @p row of line @p lit, using the saved line state.
    /// 從該行儲存的狀態開始，對 @p lit 這一行的第 @p row 列進行斷詞。
    void InitNextWord2(MadLineIterator &lit, size_t row);
    /// Encoding used to decode the line bytes. 用來解碼該行位元組的編碼。
    void SetEncoding(xm::Encoding *encoding);

    // return wordlength
    /**
     * @brief Get the next word of the row with its colors.
     *        取得該列的下一個字以及它的顏色。
     *
     * The word is stored in nw_Word (0-terminated), the width of every char in
     * nw_Widths; nw_Color, nw_BgColor and nw_Font are set.
     * 字存放在 nw_Word（以 0 結尾），各字元寬度存放在 nw_Widths，
     * 並設定 nw_Color、nw_BgColor 與 nw_Font。
     * @param wordwidth [out] pixel width of the word 字的像素寬度
     * @return number of chars, 0 at the end of the row 字元數；列尾時傳回 0
     */
    int NextWord(int &wordwidth);

/// Printing without syntax colors temporarily sets every color to black on white.
/// 不帶語法顏色列印時，暫時把所有顏色改成白底黑字。
private: // for Printing
    bool m_PrintSyntax;
    MadAttributes m_old_SystemAttributes[aeNone];
    vector < wxColour > m_CustomRangeBgColor;
    vector < MadAttributes > m_CustomKeywordColor;
    void BeginPrint(bool printSyntax);
    void EndPrint();

};

/// "Plain Text", the title of the default syntax. "Plain Text"，預設語法的標題。
extern const wxString MadPlainTextTitle;

#endif
