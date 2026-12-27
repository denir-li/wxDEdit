///////////////////////////////////////////////////////////////////////////////
// Name:        wxmedit/wxm_syntax.cpp
// Description: Syntax Parsing and Syntax File Management
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_syntax.cpp
 * @brief Loading of syntax files and color schemes, the highlighting
 *        tokenizer (NextWord) and the per-line folding scanner (ComputeFold).
 *        語法檔與配色方案的載入、語法高亮度斷詞器（NextWord），
 *        以及逐行的摺疊掃描器（ComputeFold）。
 */
#include "wxm_syntax.h"
#include "../xm/cxx11.h"
#include "wxmedit.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <unicode/uchar.h>
#include <wx/fileconf.h>
#include <wx/tokenzr.h>
#include <wx/dir.h>
#include <wx/textfile.h>
#include <wx/filename.h>
#include <wx/intl.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif


const wxChar *SystemAttributesName[] = {
    wxT("Text"), wxT("Delimiter"), wxT("Space"), wxT("Number"), wxT("String"), wxT("Comment"),
    wxT("Directive"), wxT("SpecialWord"), wxT("LineNumber"), wxT("ActiveLine"), wxT("Bookmark"),
};

/// Default text colors / background colors of the built-in elements (index: MadAttributeElement).
/// 內建元素的預設前景色與背景色（索引為 MadAttributeElement）。
const wxChar *SystemAttributesColor[]= {
    wxT("Black"), wxT("SaddleBrown"), wxT("Aqua"), wxT("Blue"), wxT("Red"), wxT("Teal"), wxT("Green"), wxT("Maroon"), wxT("White"), wxT("Fuchsia"), wxT("DeepSkyBlue")
};
const wxChar *SystemAttributesBgColor[]= {
    wxT("White"), wxT(""), wxT(""), wxT(""), wxT(""), wxT(""), wxT(""), wxT(""), wxT("#\xA0\xA0\xA0"), wxT(""), wxT("MediumBlue")
};

const wxString MadPlainTextTitle(wxT("Plain Text"));

/// Directories that contain syntax files, in search order. 存放語法檔的目錄，依搜尋順序排列。
vector<wxString> g_SynPaths;

typedef deque< pair<wxString, wxString> > StringPairTable;
typedef deque< pair<wxString, wxString> >::iterator StringPairIterator;

// synfile of g_TitleSynfileTable is full path
/// (title, full path) of every syntax, sorted by title; "Plain Text" first.
/// 每個語法的（標題, 完整路徑），依標題排序，「純文字」排第一。
StringPairTable g_TitleSynfileTable;

// syntax scheme files table (filename[*], fullpath)
StringPairTable g_NameSchfileTable;

typedef unordered_map<wxString, wxString, wxStringHash> StringMap;

// synfile of below is filename only
/// extension.list / firstline.list / filename.list: key -> .syn file name.
/// extension.list／firstline.list／filename.list：關鍵字 → .syn 檔名。
StringMap g_ExtSynfileMap;
StringMap g_FirstlineSynfileMap;
StringMap g_FilenameSynfileMap;

/// Translated title -> original title. 翻譯後的標題 → 原始標題。
std::map<wxString, wxString> g_l10n_syntitle_map;

/**
 * @brief Read a "key synfile" list file (lines starting with '#' are comments).
 *        讀取「關鍵字 語法檔」格式的清單檔（以 '#' 開頭的行為註解）。
 *
 * An existing key is not replaced, so files in earlier syntax paths win.
 * 已存在的關鍵字不會被取代，因此先加入的語法目錄優先。
 * @param noCase store the keys in upper case (case-insensitive lookup)
 *               以大寫儲存關鍵字（不分大小寫查詢）
 */
void LoadListFile(const wxString &listfile, StringMap &map, bool noCase)
{
    wxTextFile list;

    if(wxFileExists(listfile) && list.Open(listfile) && !list.Eof())
    {
        wxString str = list.GetFirstLine(), tok1, tok2;
        for(;;)
        {
            str.Trim(false);
            if(!str.IsEmpty() && str[0]!='#') // not a comment line
            {
                wxStringTokenizer tkz(str);
                tok1=tkz.GetNextToken();
                tok2=tkz.GetNextToken();

                if(!tok1.IsEmpty() && !tok2.IsEmpty())
                {
                    if(noCase)
                    {
                        tok1.MakeUpper();
                    }

                    StringMap::iterator it=map.find(tok1);
                    if(it==map.end())
                    {
                        map.insert(StringMap::value_type(tok1, tok2));
                    }
                }
            }

            if(list.Eof())
                break;

            str = list.GetNextLine();
        }

    }
}

// color scheme used for syntaxes without saved colors (.att file)
#define WXDEDIT_DEFAULT_SCHEME "Dark"

wxString MadSyntax::s_AttributeFilePath;
bool MadSyntax::s_Loaded=false;

/**
 * @brief Build the global syntax and scheme tables from all syntax paths.
 *        從所有語法目錄建立全域的語法表與配色方案表。
 *
 * Only the Title= entry of each .syn file is read here; the full file is
 * parsed later when a syntax is used. Built-in schemes (not in the user
 * directory) get a '*' after their name and are listed first.
 * 這裡只讀取各 .syn 檔的 Title= 項目，完整內容等到實際使用時才解析。
 * 內建配色方案（不在使用者目錄中）名稱後面會加上 '*'，並排在前面。
 */
void MadSyntax::LoadSyntaxFiles()
{
    for(size_t i=0;i<g_SynPaths.size();i++)
    {
        wxDir dir(g_SynPaths[i]);
        wxString filename;

        bool cont=dir.GetFirst(&filename, wxT("syntax_*.syn"), wxDIR_FILES);
        while(cont)
        {
            //wxLogMessage(filename);
            filename=g_SynPaths[i]+filename;
            wxFileConfig syn(wxEmptyString,wxEmptyString,filename,wxEmptyString,wxCONFIG_USE_RELATIVE_PATH|wxCONFIG_USE_NO_ESCAPE_CHARACTERS);

            wxString entry, title;
            long idx=0;
            bool econt=syn.GetNextEntry(entry, idx);
            while(econt)
            {
                syn.Read(entry, &title);
                entry.MakeLower();
                title.Trim(true);
                title.Trim(false);

                if(entry == wxT("title"))
                {
                    if(title==MadPlainTextTitle)
                    {
                        // "Plain Text" synfile must be first item of g_TitleSynfileTable
                        if(g_TitleSynfileTable.size()==0 || g_TitleSynfileTable[0].first!=title)
                        {
                            g_TitleSynfileTable.insert(g_TitleSynfileTable.begin(), pair<wxString, wxString>(title, filename));
                        }
                    }
                    else
                    {
                        StringPairIterator it=g_TitleSynfileTable.begin();
                        StringPairIterator itend=g_TitleSynfileTable.end();

                        bool insert=true;

                        if(it!=itend)
                        {
                            if(g_TitleSynfileTable[0].first==MadPlainTextTitle)
                            {
                                ++it;
                            }

                            while(it!=itend)
                            {
                                int cmp=it->first.CmpNoCase(title);
                                if(cmp==0)
                                {
                                    insert=false;
                                    break;
                                }
                                if(cmp>0)
                                {
                                    break;
                                }
                                ++it;
                            }
                        }

                        if(insert)
                        {
                            g_TitleSynfileTable.insert(it, pair<wxString, wxString>(title, filename));
                        }

                    }

                    wxString l10n_title = wxGetTranslation(title);
                    g_l10n_syntitle_map[l10n_title] = title;

                    break;
                }

                econt=syn.GetNextEntry(entry, idx);
            }

            cont = dir.GetNext(&filename);
        }

        // load syntax scheme files
        // built-in schemes are inserted at 'front', user schemes after them at 'back'
        // 內建配色方案插入在 front 位置，使用者配色方案則插在其後的 back 位置
        cont=dir.GetFirst(&filename, wxT("*.sch"), wxDIR_FILES);
        static int front=0, back=0;
        while(cont)
        {
            filename=g_SynPaths[i]+filename;
            wxFileName fn(filename);
            wxString name=fn.GetName();
            StringPairIterator it=g_NameSchfileTable.begin()+front;
#ifdef __WXMSW__
            if(filename.Upper().Find(s_AttributeFilePath.Upper().c_str())<0)
#else
            if(filename.Find(s_AttributeFilePath.c_str())<0)
#endif
            {
                name+=wxT('*');
                ++front;
            }
            else
            {
                it+=back;
                ++back;
            }
            g_NameSchfileTable.insert(it, pair<wxString, wxString>(name, filename));

            cont = dir.GetNext(&filename);
        }


        LoadListFile(g_SynPaths[i]+wxT("extension.list"), g_ExtSynfileMap, true);
        LoadListFile(g_SynPaths[i]+wxT("firstline.list"), g_FirstlineSynfileMap, false);
        LoadListFile(g_SynPaths[i]+wxT("filename.list"),  g_FilenameSynfileMap, true);
    }

    // make sure "Plain Text" was added, otherwise add it
    if(g_TitleSynfileTable.size()==0 || g_TitleSynfileTable[0].first!=MadPlainTextTitle)
    {
        g_TitleSynfileTable.insert(g_TitleSynfileTable.begin(), pair<wxString, wxString>(MadPlainTextTitle, wxEmptyString));
    }

    // add "Default*" to the g_NameSchfileTable
    g_NameSchfileTable.push_front(pair<wxString, wxString>(wxT("Default*"), wxEmptyString));

    s_Loaded=true;
}

void MadSyntax::AddSyntaxFilesPath(const wxString &path)
{
    if(wxDirExists(path)) g_SynPaths.push_back(path);
}

size_t MadSyntax::GetSyntaxCount()
{
    if(!s_Loaded) LoadSyntaxFiles();

    return g_TitleSynfileTable.size();
}

wxString MadSyntax::GetSyntaxTitle(size_t index)
{
    if(!s_Loaded) LoadSyntaxFiles();

    if(index<g_TitleSynfileTable.size())
    {
        return wxGetTranslation(g_TitleSynfileTable[index].first);
    }
    return wxEmptyString;
}

wxString MadSyntax::GetSyntaxFile(size_t index)
{
    if(!s_Loaded) LoadSyntaxFiles();

    if(index<g_TitleSynfileTable.size())
    {
        return g_TitleSynfileTable[index].second;
    }
    return wxEmptyString;
}

wxString MadSyntax::GetSyntaxFileByTitle(const wxString& l10n_title)
{
    if(!s_Loaded) LoadSyntaxFiles();

    wxString title = g_l10n_syntitle_map[l10n_title];
    for(size_t i=0;i<g_TitleSynfileTable.size();i++)
    {
        if(g_TitleSynfileTable[i].first==title)
        {
            return g_TitleSynfileTable[i].second;
        }
    }
    return wxEmptyString;
}

wxString MadSyntax::GetAttributeFileByTitle(const wxString &title)
{
    wxString file=GetSyntaxFileByTitle(title);
    if(file.IsEmpty())
    {
        file=s_AttributeFilePath +wxT("temp.att");
    }
    else
    {
        wxFileName fn(file);
        file=s_AttributeFilePath +fn.GetName() +wxT(".att");
    }
    return file;
}

/// Create the syntax with this (translated) title, or a plain text syntax.
/// 建立此（翻譯後）標題的語法；找不到時建立純文字語法。
MadSyntax* MadSyntax::GetSyntaxByTitle(const wxString &title)
{
    if(!s_Loaded) LoadSyntaxFiles();

    wxString synfile=GetSyntaxFileByTitle(title);
    if(wxFileExists(synfile))
    {
        return new MadSyntax(synfile);
    }

    return new MadSyntax(); // return a default syntax
}

/// Create the syntax for a file extension, nullptr if unknown.
/// 依副檔名建立語法；未知的副檔名傳回 nullptr。
MadSyntax* MadSyntax::GetSyntaxByExt(const wxString &ext)
{
    if(!s_Loaded) LoadSyntaxFiles();

    wxString synfile;

    StringMap::iterator it=g_ExtSynfileMap.find(ext.Upper());
    if(it!=g_ExtSynfileMap.end())
    {
        synfile=it->second;
    }

    if(!synfile.IsEmpty())
    {
        for(size_t idx=0;idx<g_SynPaths.size();idx++)
        {
            if(wxFileExists(g_SynPaths[idx]+synfile))
            {
                return new MadSyntax(g_SynPaths[idx]+synfile);
            }
        }
    }

    return nullptr;
}

/**
 * @brief Create the syntax whose firstline.list key appears in the first
 *        non-empty line of the file data (e.g. "#!/usr/bin/perl", "<?xml").
 *        若檔案內容第一個非空白行包含 firstline.list 中的某個關鍵字
 *        （例如 "#!/usr/bin/perl"、"<?xml"），就建立對應的語法。
 * @param data raw file bytes (treated as 8-bit chars) 檔案的原始位元組（視為 8 位元字元）
 * @return nullptr if no key matches 沒有符合的關鍵字時傳回 nullptr
 */
MadSyntax* MadSyntax::GetSyntaxByFirstLine(const wxByte* data, int size)
{
    if (data == nullptr || size == 0)
        return nullptr;

    wxString line;
    wxChar ch=0;
    // get first non-empty line
    do
    {
        while(size>0 && (ch=wxChar(*data))!=0x0D && ch!=0x0A && ch!=0)
        {
            line<<ch;
            ++data;
            --size;
        }
        ++data;
        --size;
        line.Trim(false);
    }
    while(line.IsEmpty() && size>0 && ch!=0);

    wxString synfile;

    if(!line.IsEmpty() && g_FirstlineSynfileMap.size()!=0)
    {
        StringMap::iterator it=g_FirstlineSynfileMap.begin();
        do
        {
            if(line.Find(it->first.c_str())>=0)
            {
                synfile=it->second;
                break;
            }
        }
        while(++it!=g_FirstlineSynfileMap.end());
    }

    if(!synfile.IsEmpty())
    {
        for(size_t idx=0;idx<g_SynPaths.size();idx++)
        {
            if(wxFileExists(g_SynPaths[idx]+synfile))
            {
                return new MadSyntax(g_SynPaths[idx]+synfile);
            }
        }
    }

    return nullptr;
}

/// Create the syntax for a full file name (filename.list), nullptr if unknown.
/// 依完整檔名（filename.list）建立語法；未知時傳回 nullptr。
MadSyntax* MadSyntax::GetSyntaxByFileName(const wxString &filename)
{
    if(!s_Loaded) LoadSyntaxFiles();

    wxString synfile;

    StringMap::iterator it=g_FilenameSynfileMap.find(filename.Upper());
    if(it!=g_FilenameSynfileMap.end())
    {
        synfile=it->second;
    }

    if(!synfile.IsEmpty())
    {
        for(size_t idx=0;idx<g_SynPaths.size();idx++)
        {
            if(wxFileExists(g_SynPaths[idx]+synfile))
            {
                return new MadSyntax(g_SynPaths[idx]+synfile);
            }
        }
    }

    return nullptr;
}

size_t MadSyntax::GetSchemeCount()
{
    if(!s_Loaded) LoadSyntaxFiles();

    return g_NameSchfileTable.size();
}
wxString MadSyntax::GetSchemeName(size_t index)
{
    if(!s_Loaded) LoadSyntaxFiles();

    if(index<g_NameSchfileTable.size())
    {
        return g_NameSchfileTable[index].first;
    }
    return wxEmptyString;
}

/**
 * @brief Path of a scheme file. "Default" means the colors written in the
 *        .syn file itself.
 *        取得配色方案檔的路徑。"Default" 代表 .syn 檔本身寫的顏色。
 * @param star [out] true for read-only (built-in) schemes 唯讀（內建）方案時為 true
 */
wxString MadSyntax::GetSchemeFileByName(const wxString &schname, MadSyntax *default_syn, bool &star)
{
    if(!s_Loaded) LoadSyntaxFiles();

    wxString name=schname;
    if(name.Right(1)==wxT('*')) name=schname.Left(schname.Len()-1);

    if(name==wxT("Default"))
    {
        star=true;
        if(default_syn) return GetSyntaxFileByTitle(default_syn->GetTitle());
        return wxEmptyString;
    }

    for(size_t i=0; i<g_NameSchfileTable.size(); i++)
    {
        wxFileName fn(g_NameSchfileTable[i].second);
        wxString n=fn.GetName();
        if(n==name) 
        {
            star= (g_NameSchfileTable[i].first.Last()==wxT('*'));
            return g_NameSchfileTable[i].second;
        }
    }
    star=false;
    return wxEmptyString;
}

/**
 * @brief Apply color scheme @p schname to @p syn.
 *        將配色方案 @p schname 套用到 @p syn。
 *
 * With SchemeKeywordColors=No (e.g. the log syntax, where red means an
 * error) the keyword colors and range backgrounds of @p syn are kept.
 * 若語法設定 SchemeKeywordColors=No（例如記錄檔語法中紅色代表錯誤），
 * 則保留 @p syn 原本的關鍵字顏色與範圍背景色。
 */
bool MadSyntax::LoadScheme(const wxString &schname, MadSyntax *syn)
{
    bool star;
    wxString schfile=GetSchemeFileByName(schname, syn, star);

    if(schfile.IsEmpty() && syn->m_Title==MadPlainTextTitle)
    {
        if(schname==wxT("Default*") || schname==wxT("Default"))
        {
            MadSyntax *sch=new MadSyntax(false);
            syn->AssignAttributes(sch);
            delete sch;
            return true;
        }
    }

    if(schfile.IsEmpty() || !wxFileExists(schfile)) return false;

    MadSyntax *sch=new MadSyntax(schfile, false);
    // SchemeKeywordColors=No: the keyword colors carry a meaning (e.g. errors in logs),
    // and the custom ranges only select where keywords apply: keep their background too
    vector<MadAttributes> keep;
    vector<wxColour> keeprange;
    if(!syn->m_SchemeKeywordColors)
    {
        for(size_t i=0; i<syn->m_CustomKeyword.size(); ++i)
            keep.push_back(syn->m_CustomKeyword[i].m_Attr);
        for(size_t i=0; i<syn->m_CustomRange.size(); ++i)
            keeprange.push_back(syn->m_CustomRange[i].bgcolor);
    }
    syn->AssignAttributes(sch);
    for(size_t i=0; i<keep.size() && i<syn->m_CustomKeyword.size(); ++i)
        syn->m_CustomKeyword[i].m_Attr = keep[i];
    for(size_t i=0; i<keeprange.size() && i<syn->m_CustomRange.size(); ++i)
        syn->m_CustomRange[i].bgcolor = keeprange[i];
    delete sch;
    return true;
}

/**
 * @brief Save the colors of @p syn as user scheme @p schname (.sch).
 *        將 @p syn 的顏色存成使用者配色方案 @p schname（.sch）。
 *
 * A new scheme gets at least 5 ranges and 10 keyword groups so it can be
 * applied to most syntaxes.
 * 新建的配色方案至少含 5 個範圍與 10 個關鍵字群組，以便套用到大多數語法。
 * @return false for built-in schemes 內建配色方案傳回 false
 */
bool MadSyntax::SaveScheme(const wxString &schname, MadSyntax *syn)
{
    wxASSERT(syn!=nullptr);

    wxString name=schname;
    if(name.Right(1)==wxT('*')) name=schname.Left(schname.Len()-1);

    bool star;
    wxString schfile=GetSchemeFileByName(name, syn, star);

    if(star || name.IsEmpty()) return false;

    if(schfile.IsEmpty() || !wxFileExists(schfile))
    {
        MadSyntax *sch=new MadSyntax(false);
        size_t i;
        
        MadSyntaxRange ra;
        ra.bgcolor=*wxWHITE;
        for(i=sch->m_CustomRange.size(); i<5; i++)
        {
            sch->m_CustomRange.push_back(ra);
        }
        
        MadSyntaxKeyword ke;
        ke.m_Attr.color=*wxBLACK;
        ke.m_Attr.bgcolor=wxNullColour;
        ke.m_Attr.style=fsNone;
        for(i=sch->m_CustomKeyword.size(); i<10; i++)
        {
            sch->m_CustomKeyword.push_back(ke);
        }
        
        sch->AssignAttributes(syn, true);
        if(schfile.IsEmpty())
        {
            schfile = s_AttributeFilePath +name +wxT(".sch");
            g_NameSchfileTable.push_back(pair<wxString, wxString>(name, schfile));
        }
        sch->SaveAttributes(schfile);
        delete sch;
    }
    else
    {
        MadSyntax *sch=new MadSyntax(schfile, false);
        sch->AssignAttributes(syn, true);
        sch->SaveAttributes(schfile);
        delete sch;
    }

    if(!wxFileExists(schfile)) return false;
    return true;
}

/// Delete a user scheme file (built-in schemes are not deleted).
/// 刪除使用者配色方案檔（不會刪除內建方案）。
bool MadSyntax::DeleteScheme(const wxString &schname)
{
    bool star;
    wxString schfile=GetSchemeFileByName(schname, nullptr, star);

    if(star || schfile.IsEmpty()) return false;

    StringPairIterator it=g_NameSchfileTable.begin();
    do
    {
        if(it->second == schfile)
        {
            g_NameSchfileTable.erase(it);
            break;
        }
    }while(++it != g_NameSchfileTable.end());

    wxRemoveFile(schfile);
    return true;
}

//========================================================

MadSyntax::MadSyntax(const wxString &filename, bool loadAttr)
{
    LoadFromFile(filename);
    wxFileName fn(filename);
    if(loadAttr && fn.GetExt().CmpNoCase(wxT("syn"))==0)
    {
        LoadAttributes();
    }
}

MadSyntax::MadSyntax(bool loadAttr)
{
    Reset();    // use default attributes
    if(loadAttr) LoadAttributes();
}

MadSyntax::~MadSyntax()
{
    Reset();    // free memories
}

void MadSyntax::LoadFromFile(const wxString &filename)
{
    Reset();    // reset attributes
    ParseSyntax(filename);
}

/**
 * @brief Parse all entries of a syntax / scheme / attribute file.
 *        解析語法檔、配色方案檔或屬性檔的所有項目。
 *
 * The file is an INI file read with wxFileConfig. Keys are
 * case-insensitive. Global keys describe the language (comments, strings,
 * folding...), "xxxColor/xxxBgColor/xxxStyle" set the built-in element
 * attributes, and every [n.Name] group is a keyword group. After reading,
 * the InRange lists get their defaults and the strings are lower-cased
 * when the syntax is case-insensitive.
 *
 * 檔案為 INI 格式，以 wxFileConfig 讀取，鍵名不分大小寫。全域鍵描述語言本身
 * （註解、字串、摺疊等）；"xxxColor/xxxBgColor/xxxStyle" 設定內建元素的屬性；
 * 每個 [編號.名稱] 群組為一個關鍵字群組。讀完後會為 InRange 清單補上預設值，
 * 若語法不分大小寫，則把各字串轉成小寫。
 *
 * Note: wxFileConfig keeps only the last value of a repeated key, so every
 * keyword group must have exactly one "Keyword=" line.
 * 注意：wxFileConfig 對重複的鍵只保留最後一個值，因此每個關鍵字群組只能有
 * 一行 "Keyword="。
 */
void MadSyntax::ParseSyntax(const wxString &filename)
{
    wxFileConfig syn(wxEmptyString,wxEmptyString,filename,wxEmptyString,wxCONFIG_USE_RELATIVE_PATH|wxCONFIG_USE_NO_ESCAPE_CHARACTERS);

    wxString entry, value;

    m_Title=wxT("No Title");

    long idx=0;
    bool cont=syn.GetNextEntry(entry, idx);
    while(cont)
    {
        //wxLogMessage(entry);
        syn.Read(entry, &value);
        entry.MakeLower();
        value.Trim(true);
        value.Trim(false);

        if(entry == wxT("title"))
        {
            m_Title = value;
        }
        else if(entry == wxT("encoding"))
        {
            m_Encoding = value;
        }
        else if(entry == wxT("casesensitive"))
        {
            if(value.Lower() == wxT("yes"))
                m_CaseSensitive = true;
        }
        else if(entry == wxT("delimiter"))
        {
            m_Delimiter = value;
        }
        else if(entry == wxT("escapechar"))
        {
            m_EscapeChar = value;
            if(!m_EscapeChar.IsEmpty())
                nw_EscapeChar = m_EscapeChar[0];
        }
        else if(entry == wxT("schemekeywordcolors"))
        {
            if(value.Lower() == wxT("no"))
                m_SchemeKeywordColors=false;
        }
        else if(entry == wxT("escapecharinstring"))
        {
            if(value.Lower() == wxT("no"))
                m_EscapeInString=false;
        }
        else if(entry == wxT("stringchar"))
        {
            wxStringTokenizer tkz(value);
            wxString s=tkz.GetNextToken();
            while(!s.IsEmpty())
            {
                m_StringChar += s;
                s=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("directiveleading"))
        {
            m_DirectiveLeading = value;
        }
        else if(entry == wxT("directiveleadingatbol"))
        {
            if(value.Lower() == wxT("yes"))
                m_DirectiveLeadingAtBOL=true;
        }
        else if(entry == wxT("keywordprefix"))
        {
            m_KeywordPrefix = value;
        }
        else if(entry == wxT("specialwordprefix"))
        {
            m_SpecialWordPrefix = value;
        }
        else if(entry == wxT("indentchar"))
        {
            wxStringTokenizer tkz(value);
            wxString s=tkz.GetNextToken();
            while(!s.IsEmpty())
            {
                m_IndentChar += s;
                s=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("unindentchar"))
        {
            wxStringTokenizer tkz(value);
            wxString s=tkz.GetNextToken();
            while(!s.IsEmpty())
            {
                m_UnindentChar += s;
                s=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("bracepair"))
        {
            wxStringTokenizer tkz(value);
            wxString pl=tkz.GetNextToken();
            wxString pr=tkz.GetNextToken();
            while(!pl.IsEmpty() && !pr.IsEmpty())
            {
                m_LeftBrace.push_back(pl);
                m_RightBrace.push_back(pr);

                pl=tkz.GetNextToken();
                pr=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("foldbraces"))
        {
            wxStringTokenizer tkz(value);
            wxString pl=tkz.GetNextToken();
            wxString pr=tkz.GetNextToken();
            while(pl.Len()==1 && pr.Len()==1)
            {
                m_FoldBraceOpen.push_back((ucs4_t)wxUniChar(pl[0]).GetValue());
                m_FoldBraceClose.push_back((ucs4_t)wxUniChar(pr[0]).GetValue());
                pl=tkz.GetNextToken();
                pr=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("foldopen") || entry == wxT("foldclose") || entry == wxT("foldmiddle"))
        {
            vector<FoldWord> &fw = (entry == wxT("foldopen")) ? m_FoldOpen :
                                   (entry == wxT("foldclose")) ? m_FoldClose : m_FoldMiddle;
            wxStringTokenizer tkz(value);
            while(tkz.HasMoreTokens())
            {
                wxString tok = tkz.GetNextToken();
                if(tok.IsEmpty()) continue;
                FoldWord w;
                wxString first = tok.BeforeFirst(wxT('>'));
                wxString last = tok.Contains(wxT(">")) ? tok.AfterFirst(wxT('>')) : wxString();
                for(size_t i=0;i<first.Len();i++) w.word.push_back((ucs4_t)wxUniChar(first[i]).GetValue());
                for(size_t i=0;i<last.Len();i++) w.lastword.push_back((ucs4_t)wxUniChar(last[i]).GetValue());
                fw.push_back(w);
            }
        }
        else if(entry == wxT("foldfirstwordonly"))
        {
            if(value.Lower() == wxT("yes"))
                m_FoldFirstWordOnly=true;
        }
        else if(entry == wxT("foldstatementstart"))
        {
            if(value.Lower() == wxT("yes"))
                m_FoldStatementStart=true;
        }
        else if(entry == wxT("foldcomment"))
        {
            if(value.Lower() == wxT("yes"))
                m_FoldComment=true;
        }
        else if(entry == wxT("foldindent"))
        {
            if(value.Lower() == wxT("yes"))
                m_FoldIndent=true;
        }
        else if(entry == wxT("autocompletepair"))
        {
            wxStringTokenizer tkz(value);
            wxString p=tkz.GetNextToken();
            while(!p.IsEmpty())
            {
                if(p.Len()==2)
                {
                    m_AutoCompleteLeftChar += p[0];
                    m_AutoCompleteRightChar += p[1];
                }

                p=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("customrange"))
        {
            wxStringTokenizer tkz(value);
            MadSyntaxRange ra;

            while(true)
            {
                wxString s=tkz.GetNextToken();
                if(!s.ToULong(&ra.id)) break;

                if((ra.begin=tkz.GetNextToken()).IsEmpty()) break;
                m_RangeBeginString.push_back(ra.begin);

                if((ra.end=tkz.GetNextToken()).IsEmpty()) break;
                // "\n": the range ends at the end of the line
                if(ra.end == wxT("\\n")) ra.end = wxT("\n");

                if((s=tkz.GetNextToken()).IsEmpty()) break;
                SetColor(s, ra.bgcolor);

                m_CustomRange.push_back(ra);
            }
        }
        else if(entry == wxT("stringinrange"))
        {
            SetInRange(value, m_StringInRange);
        }
        else if(entry == wxT("linecomment"))
        {
            wxStringTokenizer tkz(value);
            wxString s=tkz.GetNextToken();
            while(!s.IsEmpty())
            {
                m_LineComment.push_back(s);
                s=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("linecommentinrange"))
        {
            SetInRange(value, m_LineCommentInRange);
        }
        else if(entry == wxT("linecommentwholeword"))
        {
            if(value.Lower() == wxT("yes"))
                m_LineCommentWholeWord=true;
        }
        else if(entry == wxT("linecommentatbol"))
        {
            if(value.Lower() == wxT("yes"))
                m_LineCommentAtBOL=true;
            else if(value.Lower() == wxT("indented"))    // only spaces/tabs before the comment
                m_LineCommentAtBOL=m_LineCommentIndented=true;
        }
        else if(entry == wxT("blockcomment"))
        {
            wxStringTokenizer tkz(value);
            wxString on=tkz.GetNextToken();
            wxString off=tkz.GetNextToken();
            while(!on.IsEmpty() && !off.IsEmpty())
            {
                m_BlockCommentOn.push_back(on);
                m_BlockCommentOff.push_back(off);

                on=tkz.GetNextToken();
                off=tkz.GetNextToken();
            }
        }
        else if(entry == wxT("blockcommentinrange"))
        {
            wxStringTokenizer tkz(value, wxT(","), wxTOKEN_RET_EMPTY_ALL);
            size_t idx=0;
            while(tkz.HasMoreTokens())
            {
                wxString s=tkz.GetNextToken();
                m_BlockCommentInRange.push_back(vector<int>());
                SetInRange(s, m_BlockCommentInRange[idx++]);
            }
        }
        else
        {
            wxString s;
            int attr=0, alen=5;
            if(entry.Right(7)==wxT("bgcolor"))
            {
                attr=1;
                alen=7;
            }
            else if((s=entry.Right(5))==wxT("color"))
            {
                attr=2;
            }
            else if(s==wxT("style"))
            {
                attr=3;
            }

            int elen=(int)entry.size();
            if(attr!=0 && (elen-=alen)>0)
            {
                MadAttributes *at = GetAttributes(entry.Left(elen));
                if(at)
                {
                    switch(attr)
                    {
                    case 1:
                        SetColor(value, at->bgcolor);
                        break;
                    case 2:
                        SetColor(value, at->color);
                        break;
                    case 3:
                        SetStyle(value, at->style);
                        break;
                    }
                }
            }

        }

        cont=syn.GetNextEntry(entry, idx);
    }

    size_t kwlen;
    nw_MaxKeywordLen=0;

    // load custom keywords
    wxString group;
    long gidx=0;
    bool gcont=syn.GetNextGroup(group, gidx);
    while(gcont)
    {
        //wxLogMessage(entry);
        MadSyntaxKeyword *ck = GetCustomKeyword(group);
        ck->m_CaseSensitive = m_CaseSensitive;

        syn.SetPath(wxString(wxT('/'))+group);
        idx=0;
        cont=syn.GetNextEntry(entry, idx);
        while(cont)
        {
            syn.Read(entry, &value);
            entry.MakeLower();
            value.Trim(true);
            value.Trim(false);

            if(entry == wxT("color"))
            {
                SetColor(value, ck->m_Attr.color);
            }
            else if(entry == wxT("style"))
            {
                SetStyle(value, ck->m_Attr.style);
            }
            else if(entry == wxT("inrange"))
            {
                SetInRange(value, ck->m_InRange);
            }
            else if(entry == wxT("casesensitive"))
            {
                value.MakeLower();
                if(value==wxT("yes")) ck->m_CaseSensitive=true;
                else if(value==wxT("no")) ck->m_CaseSensitive=false;
            }
            else if(entry == wxT("keyword"))
            {
                wxStringTokenizer tkz(value);
                wxString kw=tkz.GetNextToken();
                while(!kw.IsEmpty())
                {
                    if((kwlen=kw.size())>nw_MaxKeywordLen)
                    {
                        nw_MaxKeywordLen=kwlen;
                    }

                    if(!ck->m_CaseSensitive)
                        kw.MakeLower();

                    ck->m_Keywords.insert(kw);

                    kw=tkz.GetNextToken();
                }

            }

            cont=syn.GetNextEntry(entry, idx);
        }

        syn.SetPath(wxString(wxT('/')));
        gcont=syn.GetNextGroup(group, gidx);
    }

    // syn loaded, begin post-processing

    if(m_SystemAttributes[aeText].color==wxNullColour ||
        m_SystemAttributes[aeText].bgcolor==wxNullColour)
    {
        m_SystemAttributes[aeText].color=*wxBLACK;
        m_SystemAttributes[aeText].bgcolor=*wxWHITE;
    }

    vector < MadSyntaxKeyword >::iterator kit = m_CustomKeyword.begin();
    vector < MadSyntaxKeyword >::iterator kend = m_CustomKeyword.end();
    while(kit != kend)
    {
        if(kit->m_InRange.empty())
            kit->m_InRange.push_back(0); // Keyword have effect in global range

        ++kit;
    }

    if(m_StringInRange.empty())
        m_StringInRange.push_back(0); // String have effect in global range

    if(!m_LineComment.empty() && m_LineCommentInRange.empty())
        m_LineCommentInRange.push_back(0);        // m_LineComment have effect in global range

    size_t si = m_BlockCommentOn.size();
    if(si > m_BlockCommentInRange.size())
    {
        m_BlockCommentInRange.resize(si);
        for(size_t sz = 0; sz < si; sz++)
        {
            if(m_BlockCommentInRange[sz].empty())
                m_BlockCommentInRange[sz].push_back(0);     // BlockComment[i] have effect in global range
        }
    }


    vector < wxString >::iterator sit, send;
    if(m_CaseSensitive == false)
    {
        // change string data to lowercase
        sit = m_LineComment.begin();
        send = m_LineComment.end();
        while(sit != send)
        {
            sit->MakeLower();
            ++sit;
        }

        sit = m_BlockCommentOn.begin();
        send = m_BlockCommentOn.end();
        while(sit != send)
        {
            sit->MakeLower();
            ++sit;
        }

        sit = m_BlockCommentOff.begin();
        send = m_BlockCommentOff.end();
        while(sit != send)
        {
            sit->MakeLower();
            ++sit;
        }

        sit = m_LeftBrace.begin();
        send = m_LeftBrace.end();
        while(sit != send)
        {
            sit->MakeLower();
            ++sit;
        }

        sit = m_RightBrace.begin();
        send = m_RightBrace.end();
        while(sit != send)
        {
            sit->MakeLower();
            ++sit;
        }
    }

    if(!m_LineComment.empty() || !m_BlockCommentOn.empty() || !m_StringChar.IsEmpty()
        || !m_DirectiveLeading.IsEmpty() || !m_CustomRange.empty() || !m_LeftBrace.empty())
    {
        m_CheckState = true;
    }

}

/// Clear the rules and set the default attributes (also frees memory).
/// 清除規則並設定預設屬性（同時釋放記憶體）。
void MadSyntax::Reset()
{
    m_Title = MadPlainTextTitle;
    m_CaseSensitive = false;
    m_Delimiter = wxT("~`!@#$%^&*()-+=|\\{}[]:;\"\',.<>/?");

    m_LineComment.clear();
    m_BlockCommentOn.clear();
    m_BlockCommentOff.clear();
    m_EscapeChar.clear();
    m_StringChar.clear();
    m_DirectiveLeading.clear();
    m_KeywordPrefix.clear();
    m_SpecialWordPrefix.clear();
    m_IndentChar.clear();
    m_UnindentChar.clear();
    m_LeftBrace.clear();
    m_RightBrace.clear();
    m_AutoCompleteLeftChar.clear();
    m_AutoCompleteRightChar.clear();

    m_Encoding.clear();

    nw_EscapeChar=0xFFFFFFFF;

    m_StringInRange.clear();
    m_LineCommentInRange.clear();

    size_t i;
    for(i = 0; i < m_BlockCommentInRange.size(); i++)
    {
        m_BlockCommentInRange[i].clear();
    }
    m_BlockCommentInRange.clear();

    m_LineCommentAtBOL=false;
    m_LineCommentIndented=false;
    m_LineCommentWholeWord=false;
    m_EscapeInString=true;
    m_SchemeKeywordColors=true;
    m_DirectiveLeadingAtBOL=false;

    m_FoldBraceOpen.clear();
    m_FoldBraceClose.clear();
    m_FoldOpen.clear();
    m_FoldClose.clear();
    m_FoldMiddle.clear();
    m_FoldFirstWordOnly=false;
    m_FoldStatementStart=false;
    m_FoldComment=false;
    m_FoldIndent=false;

    m_CustomRange.clear();
    m_RangeBeginString.clear();

    for(i = 0; i < m_CustomKeyword.size(); i++)
    {
        m_CustomKeyword[i].m_InRange.clear();
        m_CustomKeyword[i].m_Keywords.clear();
    }
    m_CustomKeyword.clear();

    m_CheckState = false;

    nw_MaxKeywordLen=0;

    // default Text color bgcolor
    MadAttributes *pat = m_SystemAttributes;

    for(i = 0; i < aeNone; i++)
    {
        if(SystemAttributesColor[i][0]==0)
            pat->color = wxNullColour;
        else if(SystemAttributesColor[i][0]==wxT('#'))
            pat->color.Set(wxByte(SystemAttributesColor[i][1]), wxByte(SystemAttributesColor[i][2]), wxByte(SystemAttributesColor[i][3]));
        else
            pat->color = wxColour(SystemAttributesColor[i]);

        if(SystemAttributesBgColor[i][0]==0)
            pat->bgcolor = wxNullColour;
        else if(SystemAttributesBgColor[i][0]==wxT('#'))
            pat->bgcolor.Set(wxByte(SystemAttributesBgColor[i][1]), wxByte(SystemAttributesBgColor[i][2]), wxByte(SystemAttributesBgColor[i][3]));
        else
            pat->bgcolor = wxColour(SystemAttributesBgColor[i]);

        pat->style=fsNone;
        pat++;
    }
}

MadAttributes *MadSyntax::GetAttributes(const wxString &name)
{
    for(int i = 0; i < aeNone; i++)
    {
        if(name.CmpNoCase(SystemAttributesName[i])==0)
            return &m_SystemAttributes[i];
    }
    return nullptr;
}

MadSyntaxKeyword *MadSyntax::GetCustomKeyword(const wxString &name)
{
    vector < MadSyntaxKeyword >::iterator it = m_CustomKeyword.begin();
    while(it != m_CustomKeyword.end())
    {
        if(it->m_Name == name)
        {
            return &(*it);
        }
        ++it;
    }

    it = m_CustomKeyword.insert(m_CustomKeyword.end(), MadSyntaxKeyword());
    it->m_Name = name;
    return &(*it);
}

/// Parse a color: a name from wxTheColourDatabase, RRGGBB, or "None".
/// 解析顏色：wxTheColourDatabase 中的名稱、RRGGBB，或 "None"。
void MadSyntax::SetColor(const wxString &value, wxColour &c)
{
    if(value.Upper()==wxT("NONE"))
    {
        c=wxNullColour;
    }
    else
    {
        c=wxTheColourDatabase->Find(value);
        if(!c.Ok() && !value.IsEmpty())
        {
            unsigned long ul;
            if(value.ToULong(&ul,16))
            {
                c.Set((ul>>16)&0xFF, (ul>>8)&0xFF, ul&0xFF);
            }
        }
    }
}

/// Parse a style string with the words Bold / Italic / Underline / StrikeOut.
/// 解析包含 Bold／Italic／Underline／StrikeOut 的樣式字串。
void MadSyntax::SetStyle(const wxString &value, MadFontStyles &fs)
{
    wxStringTokenizer tkz(value);
    wxString s=tkz.GetNextToken();

    while(!s.IsEmpty())
    {
        s.MakeLower();

        if(s == wxT("bold"))
        {
            fs |= fsBold;
        }
        else if(s == wxT("italic"))
        {
            fs |= fsItalic;
        }
        else if(s == wxT("underline"))
        {
            fs |= fsUnderline;
        }
        else if(s == wxT("strikeout"))
        {
            fs |= fsStrikeOut;
        }

        s=tkz.GetNextToken();
    }
}

/// Parse a space/comma separated list of range ids. 解析以空白或逗號分隔的範圍編號清單。
void MadSyntax::SetInRange(const wxString &value, vector < int > &ir)
{
    wxStringTokenizer tkz(value);
    wxString s=tkz.GetNextToken();
    unsigned long ul;

    while(!s.IsEmpty())
    {
        if(s.ToULong(&ul))
        {
            ir.push_back(ul);
        }
        s=tkz.GetNextToken();
    }
}

bool MadSyntax::IsInRange(int range, vector < int >&InRangeVector)
{
    if(!InRangeVector.empty())
    {
        vector < int >::iterator it = InRangeVector.begin();
        do
        {
            if(range == *it) return true;
            ++it;
        }
        while(it != InRangeVector.end());
    }
    return false;
}

MadSyntaxRange *MadSyntax::GetSyntaxRange(int rangeid)
{
    if(!m_CustomRange.empty())
    {
        vector < MadSyntaxRange >::iterator it = m_CustomRange.begin();
        do
        {
            if((int)it->id == rangeid) return &(*it);
            ++it;
        }
        while(it != m_CustomRange.end());
    }
    return nullptr;
}

wxString MadSyntax::GetAttributeName(MadAttributeElement ae)
{
    return wxGetTranslation(wxString(SystemAttributesName[ae]));
}

/**
 * @brief Set nw_Color, nw_BgColor and nw_Font for the next word.
 *        為下一個字設定 nw_Color、nw_BgColor 與 nw_Font。
 *
 * Normal text keeps the background of the current range / comment / string.
 * 一般文字沿用目前範圍、註解或字串的背景色。
 */
void MadSyntax::SetAttributes(MadAttributes *attr)
{
    if(attr == m_SystemAttributes + aeText)
    {
        nw_BgColor = nw_CurrentBgColor;
    }
    else 
    {
        nw_BgColor = attr->bgcolor;
    }
    if(nw_BgColor==wxNullColour)
    {
        nw_BgColor = nw_CurrentBgColor;
    }

    if((nw_Color = attr->color) == wxNullColour)
    {
        nw_Color = m_SystemAttributes[aeText].color;
    }

    //if((attr->style&fsStrikeOut)!=0)
    
    if( attr != &m_SystemAttributes[aeSpace] &&
        attr != &m_SystemAttributes[aeActiveLine] &&
        attr != &m_SystemAttributes[aeBookmark] )
    {
        nw_Font=wxTheFontList->FindOrCreateFont(nw_FontSize, (wxFontFamily)nw_FontFamily,
            (attr->style&fsItalic) == 0 ? wxFONTSTYLE_NORMAL : wxFONTSTYLE_ITALIC, 
            (attr->style&fsBold) == 0 ? wxFONTWEIGHT_NORMAL : wxFONTWEIGHT_BOLD,
            (attr->style&fsUnderline) != 0,
            nw_FontName);
    }
}


/**
 * @brief First stage of tokenizer setup, once per paint or print page.
 *        斷詞器設定的第一階段，每次繪製或每頁列印做一次。
 * @param word   output buffer of the chars of a word 輸出字元的緩衝區
 * @param widths output buffer of the char widths 輸出字元寬度的緩衝區
 */
void MadSyntax::InitNextWord1(MadLines *madlines, ucs4_t *word, int *widths, const wxString &fontname, int fontsize, int fontfamily)
{
    nw_MadLines=madlines;
    nw_MadEdit=madlines->m_MadEdit;
    nw_Encoding=nw_MadEdit->m_Encoding;
    nw_Word=word;
    nw_Widths=widths;
    nw_FontName=fontname;
    nw_FontSize=fontsize;
    nw_FontFamily=fontfamily;
    nw_Font=wxTheFontList->FindOrCreateFont(nw_FontSize, (wxFontFamily)nw_FontFamily,
        wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL, false, nw_FontName);

    if(m_CaseSensitive)
        FindString=&MadSyntax::FindStringCase;
    else
        FindString=&MadSyntax::FindStringNoCase;
}

/**
 * @brief Second stage: start a row. The state saved at the start of the
 *        line (MadLineState) is restored, so strings and comments that
 *        started on earlier lines continue correctly.
 *        第二階段：開始處理一列。還原該行開頭儲存的狀態（MadLineState），
 *        讓從前面行延續下來的字串與註解能正確接續。
 * @param row row index inside the (wrapped) line 在（自動換行的）行中的列索引
 */
void MadSyntax::InitNextWord2(MadLineIterator &lit, size_t row)
{
    nw_LineIter = lit;

    nw_State.Reset();

    nw_CommentUntilEOL = false;
    nw_BeginOfLine = (row==0);
    nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor; // set bgcolor for empty lines

    nw_RowIndexIter = lit->m_RowIndices.begin();
    std::advance(nw_RowIndexIter, row);
    nw_MadLines->InitNextUChar(lit, nw_RowIndexIter->m_Start);

    nw_NotSpaceCount = 0;
    nw_LineWidth = 0;
    nw_FirstIndex = 0;
    nw_RestCount = 0;
    nw_MaxLength = size_t(lit->m_RowIndices[row+1].m_Start - nw_RowIndexIter->m_Start);

    if(m_CheckState)
    {
        MadLineState &state = lit->m_State;

        nw_SynRange = 0;
        if((nw_State.rangeid = state.RangeId) != 0)
        {
            nw_SynRange = GetSyntaxRange(nw_State.rangeid);
            nw_CurrentBgColor = nw_SynRange->bgcolor; // set bgcolor for empty lines
            if(nw_CurrentBgColor==wxNullColour)
            {
                nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
            }
        }

        if((nw_State.blkcmtid = state.CommentId) != 0)
        {
            if(m_SystemAttributes[aeComment].bgcolor != wxNullColour)
            {
                nw_CurrentBgColor = m_SystemAttributes[aeComment].bgcolor; // set bgcolor for empty lines
            }
        }
        nw_ContainCommentOff = (state.CommentOff!=0);

        if((nw_State.stringid = state.StringId) != 0)
        {
            nw_StringChar = m_StringChar[nw_State.stringid-1];
            if(m_SystemAttributes[aeString].bgcolor != wxNullColour)
            {
                nw_CurrentBgColor = m_SystemAttributes[aeString].bgcolor; // set bgcolor for empty lines
            }
        }

        if((nw_State.linecmt = state.LineComment) !=0)
        {
            nw_CommentUntilEOL = true;
        }

        nw_State.directive = state.Directive;
    }
    nw_NextState = nw_State;

    nw_EndOfLine = false;
    if(nw_RowIndexIter->m_Width == 0)
    {
        nw_EndOfLine = true;
    }

    if(!nw_ucqueue.empty())
    {
        nw_ucqueue.clear();
    }
    nw_LastPopped = 0;
}

// LineCommentWholeWord=Yes: the line comment at first (len chars) is a word
/**
 * @brief LineCommentWholeWord=Yes: check that the line comment leader found
 *        at nw_ucqueue[first] (@p len chars) is a whole word.
 *        LineCommentWholeWord=Yes 時，檢查在 nw_ucqueue[first] 找到的
 *        行註解起始字串（@p len 個字元）是否為完整的字。
 *
 * The char before it must be the line start, a space or a delimiter, and
 * the char after it must be the line end, a space or a delimiter. This
 * makes OPL "REM" a comment, but not the "rem" inside "premium%".
 * 它前面的字元必須是行首、空白或分隔字元，後面的字元必須是行尾、空白或
 * 分隔字元。如此 OPL 的 "REM" 會被視為註解，而 "premium%" 中的 "rem" 不會。
 */
bool MadSyntax::LineCommentIsWord(size_t first, size_t len)
{
    ucs4_t prev = (first > 0) ? nw_ucqueue[first - 1].ucs4() : nw_LastPopped;
    if(prev != 0 && !IsSpace(prev) && !IsDelimiter(prev))
        return false;
    size_t n = first + len;
    if(n >= nw_ucqueue.size())
        nw_MadLines->NextUChar(nw_ucqueue); // the char after it (or nothing at the end of the line)
    if(n < nw_ucqueue.size())
    {
        ucs4_t next = nw_ucqueue[n].ucs4();
        if(next != 0x0D && next != 0x0A && !IsSpace(next) && !IsDelimiter(next))
            return false;
    }
    return true;
}

void MadSyntax::SetEncoding(xm::Encoding *encoding)
{
    nw_Encoding=encoding;
}

/// Case-sensitive version, see the declaration. 區分大小寫的版本，說明見宣告處。
// 0: none, 1: first, 2:...
int MadSyntax::FindStringCase(xm::UCQueue & ucqueue, size_t first,
                        MadStringIterator begin, const MadStringIterator & end,
                        size_t & len)
{
    int idx = 1;
    ucs4_t firstuc = ucqueue[first].ucs4();
    size_t ucsize = ucqueue.size() - first;
    wxASSERT(ucsize > 0);
    bool noNewLine = true;
    if(ucsize > 1)
    {
		ucs4_t uc = ucqueue.back().ucs4();
        if(uc==0x0D || uc==0x0A)
        {
            noNewLine = false;
            --ucsize; // exclude NewLine char
        }
    }

    do
    {
        const wchar_t *cstr = begin->c_str();
        len = begin->size();

        if(firstuc == (ucs4_t)cstr[0])
        {
            if(len == 1) return idx;

            if(ucsize < len && noNewLine)
            {
                while( nw_MadLines->NextUChar(ucqueue) )
                {
					ucs4_t uc = ucqueue.back().ucs4();
                    if(uc==0x0D || uc==0x0A)
                    {
                        noNewLine = false;
                        break;
                    }
                    if((++ucsize) >= len) break;
                }
            }

            if(ucsize >= len)
            {
                UCQueueIterator it = ucqueue.begin();
                std::advance(it, first + 1);
                while(*(++cstr) != 0)
                {
					if ((ucs4_t)*cstr != it->ucs4()) break;
                    ++it;
                }
                if(*cstr == 0) return idx;
            }
        }

        ++idx;
    }
    while(++begin != end);

    return 0;
}

/// Case-insensitive version (ASCII letters only); the strings are already lower case.
/// 不分大小寫的版本（只處理 ASCII 字母）；要比對的字串已事先轉成小寫。
int MadSyntax::FindStringNoCase(xm::UCQueue & ucqueue, size_t first,
                   MadStringIterator begin, const MadStringIterator & end,
                   size_t & len)
{
    int idx = 1;
	ucs4_t firstuc = ucqueue[first].ucs4();

    if(firstuc>='A' && firstuc<='Z')
    {
        firstuc |= 0x20; // to lower case
    }

    size_t ucsize = ucqueue.size() - first;
    wxASSERT(ucsize > 0);
    bool noNewLine = true;
    if(ucsize > 1)
    {
		ucs4_t uc = ucqueue.back().ucs4();
        if(uc==0x0D || uc==0x0A)
        {
            noNewLine = false;
            --ucsize; // exclude NewLine char
        }
    }

    do
    {
        const wchar_t *cstr = begin->c_str();
        len = begin->size();

        if(firstuc == (ucs4_t)cstr[0])
        {
            if(len == 1) return idx;

            if(ucsize < len && noNewLine)
            {
                while( nw_MadLines->NextUChar(ucqueue) )
                {
					ucs4_t uc = ucqueue.back().ucs4();
                    if(uc==0x0D || uc==0x0A)
                    {
                        noNewLine = false;
                        break;
                    }
                    if((++ucsize) >= len) break;
                }
            }

            if(ucsize >= len)
            {
                UCQueueIterator it = ucqueue.begin();
                std::advance(it, first + 1);
                while(*(++cstr) != 0)
                {
                    ucs4_t uc = it->ucs4();
                    if(uc>='A' && uc<='Z')
                    {
                        uc |= 0x20; // to lower case
                    }

                    if((ucs4_t)*cstr != uc) break;
                    ++it;
                }
                if(*cstr == 0) return idx;
            }
        }

        ++idx;
    }
    while(++begin != end);

    return 0;
}

/**
 * @brief The highlighting tokenizer: return the next word of the row.
 *        語法高亮度斷詞器：傳回該列的下一個字。
 *
 * Stage 1 (when nw_RestCount is 0) is a state machine that reads chars
 * into nw_ucqueue until the state changes (a string, comment, range or
 * directive starts or ends) or the row ends. The checks are done in this
 * order: escape char, string end, block comment end, range end, directive,
 * block comment start, line comment start, string start, range start.
 *
 * Stage 2 cuts the first word out of the queue and classifies it: spaces,
 * comment, directive, string, number, special word, keyword (with or
 * without KeywordPrefix), delimiters, or plain text (chars >= 0x100 are
 * always text). A word never crosses the row width.
 *
 * 第一階段（nw_RestCount 為 0 時）是一個狀態機：持續把字元讀入 nw_ucqueue，
 * 直到狀態改變（字串、註解、範圍或前置處理指令開始或結束）或該列結束。
 * 檢查順序為：跳脫字元、字串結束、區塊註解結束、範圍結束、前置處理指令、
 * 區塊註解開始、行註解開始、字串開始、範圍開始。
 *
 * 第二階段從佇列中切出第一個字並加以分類：空白、註解、前置處理指令、字串、
 * 數字、特殊字、關鍵字（有或沒有 KeywordPrefix）、分隔字元，或一般文字
 * （>= 0x100 的字元一律視為文字）。一個字不會超過該列的寬度。
 */
// return wordlength
int MadSyntax::NextWord(int &wordwidth)
{
    wordwidth = 0;

    if(nw_RestCount == 0)
    {
        if(nw_EndOfLine && nw_ucqueue.empty())
            return 0;

        MadStringIterator sit, sitend;
        size_t strlen;
        int idx;

        nw_RestCount += nw_FirstIndex;

        do
        {
            if(nw_EndOfLine == false)
            {
                nw_MadLines->NextUChar(nw_ucqueue);
            }

            size_t ucsize = nw_ucqueue.size();
            if(ucsize)
            {
                ucs4_t lastuc = nw_ucqueue.back().ucs4();
                if(lastuc == 0x0D || lastuc == 0x0A)
                {
                    nw_ucqueue.pop_back();
                    --ucsize;
                }
            }

            if(nw_FirstIndex >= ucsize)
            {
                //nw_EndOfLine = true;

                if(nw_RestCount == 0)
                    return 0;

                break;
            }

            // Inside a line comment nothing else is checked until the end of the line.
            // 在行註解中，直到行尾都不再檢查其他規則。
            if(!nw_CommentUntilEOL)
            {
				ucs4_t firstuc = nw_ucqueue[nw_FirstIndex].ucs4();

                if( /*firstuc < 0x100 && */ !IsSpace(firstuc))
                {
                    ++nw_NotSpaceCount;

                    if(m_CheckState && firstuc < 0x100)
                    {
                        // EscapeCharInString=No: the escape char only works outside strings (Markdown code spans).
                        // EscapeCharInString=No：跳脫字元只在字串外有效（Markdown 的程式碼片段）。
                        // check EscapeChar
                        if(firstuc == nw_EscapeChar && (m_EscapeInString || nw_State.stringid == 0))
                        {
                            nw_MadLines->NextUChar(nw_ucqueue);
                            idx = (int)nw_FirstIndex + 1;
                            if(nw_ucqueue.size() > (size_t) idx)
                            {
								ucs4_t c = nw_ucqueue[idx].ucs4();
                                if(c!=0x0D && c!=0x0A)
                                {
                                    ++nw_FirstIndex;
                                    ++nw_RestCount;
                                }
                            }
                            goto _NEXTUCHAR_;
                        }

                        // check String Off
                        if(nw_State.stringid != 0)
                        {
                            if(firstuc == nw_StringChar)
                            {
                                nw_NextState.stringid = 0;
                                ++nw_FirstIndex;
                                ++nw_RestCount;
                                break;
                            }
                            goto _NEXTUCHAR_;
                        }

                        // check Block Comment Off
                        if(nw_State.blkcmtid != 0)
                        {
                            if(!nw_ContainCommentOff)
                            {
                                nw_CommentUntilEOL = true;
                                goto _NEXTUCHAR_;
                            }

                            sit = m_BlockCommentOff.begin();
                            std::advance(sit, nw_State.blkcmtid - 1);
                            sitend = sit;
                            ++sitend;
                            if((this->*FindString)(nw_ucqueue, nw_FirstIndex, sit, sitend, strlen) != 0)
                            {
                                nw_NextState.blkcmtid = 0;
                                nw_FirstIndex += strlen;
                                nw_RestCount = nw_FirstIndex;
                                break;
                            }
                            goto _NEXTUCHAR_;
                        }

                        // check Range Off
                        if(nw_State.rangeid != 0)
                        {
                            if(nw_SynRange)
                            {
                                vector < wxString > strvec;
                                strvec.push_back(nw_SynRange->end);
                                if((this->*FindString)(nw_ucqueue, nw_FirstIndex,
                                    strvec.begin(), strvec.end(), strlen) != 0)
                                {
                                    nw_NextState.rangeid = 0;
                                    nw_FirstIndex += strlen;
                                    nw_RestCount = nw_FirstIndex;
                                    break;
                                }
                            }
                        }

                        // check Directive
                        if(!m_DirectiveLeadingAtBOL||nw_BeginOfLine)
                        {
                            if(nw_NotSpaceCount == 1 && !m_DirectiveLeading.IsEmpty())
                            {
                                if(m_DirectiveLeading.Find(wxChar(firstuc)) >= 0)
                                {
                                    nw_NextState.directive=1;
                                    nw_FirstIndex += 1;

                                    if(nw_RestCount == 0)
                                    {
                                        nw_State = nw_NextState;
                                        nw_RestCount = nw_FirstIndex;
                                        continue;
                                    }

                                    break;
                                }
                            }
                        }

                        // check Block Comment On
                        if(!m_BlockCommentOn.empty())
                        {
                            idx =(this->*FindString)(nw_ucqueue, nw_FirstIndex,
                                m_BlockCommentOn.begin(), m_BlockCommentOn.end(), strlen);
                            if(idx != 0)
                            {
                                // check InRange
                                if(IsInRange(nw_State.rangeid, m_BlockCommentInRange[idx - 1]))
                                {
                                    nw_NextState.blkcmtid = idx;
                                    nw_FirstIndex += strlen;

                                    if(nw_RestCount == 0)
                                    {
                                        nw_State = nw_NextState;
                                        nw_RestCount = nw_FirstIndex;
                                        continue;
                                    }

                                    break;
                                }
                            }
                        }

                        // LineCommentAtBOL: only at column 0 (diff/patch); LineCommentIndented: spaces before allowed.
                        // LineCommentAtBOL：只在第 0 欄（diff/patch）；LineCommentIndented：允許前面有空白。
                        // check Line Comment On
                        if(!m_LineCommentAtBOL||nw_BeginOfLine||(m_LineCommentIndented&&nw_NotSpaceCount==1))
                        {
                            if(!m_LineComment.empty())
                            {
                                idx =(this->*FindString)(nw_ucqueue, nw_FirstIndex,
                                    m_LineComment.begin(), m_LineComment.end(), strlen);
                                if(idx != 0 && m_LineCommentWholeWord && !LineCommentIsWord(nw_FirstIndex, strlen))
                                    idx = 0;
                                if(idx != 0)
                                {
                                    if(IsInRange(nw_State.rangeid, m_LineCommentInRange))
                                    {
                                        // range-off mark may be beyond linecomment (ex: javascript)
                                        if(nw_State.rangeid==0)
                                        {
                                            nw_CommentUntilEOL = true;
                                        }
                                        nw_NextState.linecmt = idx;
                                        nw_FirstIndex += strlen;

                                        if(nw_RestCount == 0)
                                        {
                                            nw_State = nw_NextState;
                                            nw_RestCount = nw_FirstIndex;
                                            continue;
                                        }

                                        break;
                                    }
                                }
                            }
                        }

                        // check String On
                        if(!m_StringChar.IsEmpty()
                             && IsInRange(nw_State.rangeid, m_StringInRange))
                        {
                            if((idx = m_StringChar.Find(wxChar(firstuc))+1) > 0)
                            {
                                nw_NextState.stringid = idx;
                                nw_StringChar = firstuc;
                                ++nw_FirstIndex;

                                if(nw_RestCount == 0)
                                {
                                    nw_State = nw_NextState;
                                    nw_RestCount = nw_FirstIndex;
                                    continue;
                                }

                                break;
                            }
                        }

                        // check Range On
                        if(nw_State.rangeid == 0 && !m_RangeBeginString.empty())
                        {
                            idx = (this->*FindString)(nw_ucqueue, nw_FirstIndex,
                                m_RangeBeginString.begin(), m_RangeBeginString.end(), strlen);
                            if(idx != 0)
                            {
                                nw_NextState.rangeid = wxByte(m_CustomRange[idx - 1].id);
                                nw_SynRange = GetSyntaxRange(nw_NextState.rangeid);

                                nw_FirstIndex += strlen;

                                if(nw_RestCount == 0)
                                {
                                    nw_State = nw_NextState;
                                    nw_RestCount = nw_FirstIndex;
                                    continue;
                                }

                                break;
                            }
                        }
                    }
                }
            }
        // No state change at this char: it belongs to the current word(s).
        // 此字元沒有造成狀態改變：它屬於目前的字。
        _NEXTUCHAR_:
            ++nw_FirstIndex;
            ++nw_RestCount;
            nw_BeginOfLine=false;
        }
        while(nw_RestCount < nw_MaxLength);
    }

    wxASSERT(nw_RestCount != 0);
    wxASSERT(nw_RowIndexIter->m_Width != 0);

    nw_BeginOfLine=false;

    // Stage 2: the background follows the state (comment > directive > string > range > text).
    // 第二階段：背景色依狀態決定（註解 > 前置處理指令 > 字串 > 範圍 > 一般文字）。
    // set current bgcolor by state
    bool setbgcolor=false;
    if(nw_State.blkcmtid!=0 || nw_State.linecmt!=0)
    {
        nw_CurrentBgColor = m_SystemAttributes[aeComment].bgcolor;
        if(nw_CurrentBgColor!=wxNullColour) setbgcolor=true;
    }
    if(setbgcolor==false)
    {
        if(nw_State.directive)
        {
            nw_CurrentBgColor = m_SystemAttributes[aeDirective].bgcolor;
            if(nw_CurrentBgColor!=wxNullColour) setbgcolor=true;
        }
        else if(nw_State.stringid!=0)
        {
            nw_CurrentBgColor = m_SystemAttributes[aeString].bgcolor;
            if(nw_CurrentBgColor!=wxNullColour) setbgcolor=true;
        }
    }
    if(setbgcolor==false)
    {
        if(nw_State.rangeid!=0)
        {
            MadSyntaxRange * r=GetSyntaxRange(nw_State.rangeid);
            nw_CurrentBgColor = r->bgcolor;
            if(nw_CurrentBgColor==wxNullColour)
            {
                nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
            }
        }
        else
        {
            nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
        }
    }


    // now the nw_ucqueue is the wanted Word
    // calc the width/length/type and return the word

    int idx = 0;
    int old_line_width = nw_LineWidth;

    int width;
    ucs4_t uc = nw_ucqueue.front().ucs4();
    if(IsSpace(uc))
    {
        SetAttributes(aeSpace);

        do
        {
            nw_Word[idx] = uc;
            { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

            width = nw_MadEdit->GetUCharTextFontWidth(uc, nw_RowIndexIter->m_Width, nw_LineWidth);
            nw_Widths[idx] = width;

            nw_LineWidth += width;
            ++idx;
            --nw_FirstIndex;
        }
        while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                    && IsSpace(uc = nw_ucqueue.front().ucs4()));

        nw_Word[idx] = 0;

    }
    else if(nw_State.blkcmtid != 0 || nw_State.linecmt != 0)
    {
        SetAttributes(aeComment);

        do
        {
            nw_Word[idx] = uc;
            { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

            width = nw_MadEdit->GetUCharWidth(uc);
            nw_Widths[idx] = width;
            nw_LineWidth += width;
            ++idx;
            --nw_FirstIndex;
        }
        while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                    && !IsSpace(uc = nw_ucqueue.front().ucs4()));

        nw_Word[idx] = 0;

    }
    else if(nw_State.directive)
    {
        SetAttributes(aeDirective);

        do
        {
            nw_Word[idx] = uc;
            { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

            width = nw_MadEdit->GetUCharWidth(uc);
            nw_Widths[idx] = width;
            nw_LineWidth += width;
            ++idx;
            --nw_FirstIndex;
        }
        while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                    && !IsSpace(uc = nw_ucqueue.front().ucs4()));

        nw_Word[idx] = 0;

    }
    else if(nw_State.stringid != 0)
    {
        SetAttributes(aeString);

        do
        {
            nw_Word[idx] = uc;
            { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

            width = nw_MadEdit->GetUCharWidth(uc);
            nw_Widths[idx] = width;
            nw_LineWidth += width;
            ++idx;
            --nw_FirstIndex;
        }
        while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                    && !IsSpace(uc = nw_ucqueue.front().ucs4()));

        nw_Word[idx] = 0;

    }
    else if(uc < 0x100)
    {

        if(uc >= '0' && uc <= '9')
        {
            SetAttributes(aeNumber);

            do
            {
                nw_Word[idx] = uc;
                { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

                width = nw_MadEdit->GetUCharWidth(uc);
                nw_Widths[idx] = width;
                nw_LineWidth += width;
                ++idx;
                --nw_FirstIndex;
            }
            while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                        && IsNotDelimiter(uc = nw_ucqueue.front().ucs4()));

            nw_Word[idx] = 0;

        }
        else if(m_SpecialWordPrefix.Find(wxChar(uc))>=0)
        {
            SetAttributes(aeSpecialWord);

            do
            {
                nw_Word[idx] = uc;
                { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

                width = nw_MadEdit->GetUCharWidth(uc);
                nw_Widths[idx] = width;
                nw_LineWidth += width;
                ++idx;
                --nw_FirstIndex;
            }
            while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                        && IsNotDelimiter(uc = nw_ucqueue.front().ucs4()));

            nw_Word[idx] = 0;

        }
        // A KeywordPrefix char starts a keyword only if the whole word is a
        // keyword; otherwise the prefix char alone is returned as a delimiter.
        // KeywordPrefix 字元只有在整個字是關鍵字時才算關鍵字開頭，
        // 否則只把這個字元當成分隔字元傳回。
        else if(m_KeywordPrefix.Find(wxChar(uc))>=0)
        {
            size_t old_firstindex = nw_FirstIndex;
            size_t old_rest_count = nw_RestCount;
            int old_line_width = nw_LineWidth;
            // get full word
            do
            {
                nw_Word[idx] = uc;
                //{ nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); } // cannot pop here

                width = nw_MadEdit->GetUCharWidth(uc);
                nw_Widths[idx] = width;
                nw_LineWidth += width;
                ++idx;
                --nw_FirstIndex;
            }
            while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                        && (uc = nw_ucqueue[idx].ucs4()) < 0x100 && IsNotDelimiter(uc));

            nw_Word[idx] = 0;

            // check if is Keyword
            vector < MadSyntaxKeyword >::iterator kit = m_CustomKeyword.begin();
            vector < MadSyntaxKeyword >::iterator kend = m_CustomKeyword.end();
            bool bIsKeyword = false;

            if(nw_MaxKeywordLen != 0 && idx <= (int)nw_MaxKeywordLen && kit != kend)
            {
                wxString strorg(wxT(' '), idx), strlower(wxT(' '), idx);
                ucs4_t *puc=nw_Word;
                for(int i=0; i<idx; ++i)
                {
                    ucs4_t uc = *puc++;
#ifdef __WXMSW__
                    if(uc < 0x10000)
#endif
                    {
                        strorg[i] = wxChar(uc);

                        if(uc<=(ucs4_t)wxT('Z') && uc>=(ucs4_t)wxT('A'))
                            strlower[i] = wxChar(uc|0x20);
                        else
                            strlower[i] = wxChar(uc);
                    }
#ifdef __WXMSW__
                    else
                    {
                        //to surrogates????
                        strorg[i] = wxChar(0xFFFF);
                        strlower[i] = wxChar(0xFFFF);
                    }
#endif
                }

                MadKeywordSet::iterator it;
                do
                {
                    if(IsInRange(nw_State.rangeid, kit->m_InRange))
                    {
                        if(kit->m_CaseSensitive) it = kit->m_Keywords.find(strorg);
                        else                     it = kit->m_Keywords.find(strlower);
                        if(it != kit->m_Keywords.end())
                        {
                            bIsKeyword = true;
                            break;
                        }
                    }
                }
                while(++kit != kend);
            }

            if(bIsKeyword)
            {
                SetAttributes(&(kit->m_Attr));
                int i = 0;
                while(i < idx)
                {
                    { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }
                    ++i;
                }
            }
            else
            {
                SetAttributes(aeDelimiter);
                idx = 1;
                nw_Word[1] = 0;
                { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }
                nw_FirstIndex = old_firstindex - 1;
                nw_RestCount = old_rest_count - 1;
                nw_LineWidth = old_line_width + nw_MadEdit->GetUCharWidth(nw_Word[0]);
            }

        }
        else if(IsDelimiter(uc))
        {
            SetAttributes(aeDelimiter);

            do
            {
                nw_Word[idx] = uc;
                { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

                width = nw_MadEdit->GetUCharWidth(uc);
                nw_Widths[idx] = width;
                nw_LineWidth += width;
                ++idx;
                --nw_FirstIndex;
            }
            while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                        && IsDelimiter(uc = nw_ucqueue.front().ucs4())
                        && m_KeywordPrefix.Find(wxChar(uc)) < 0
                        && m_SpecialWordPrefix.Find(wxChar(uc)) < 0);

            nw_Word[idx] = 0;

        }
        // A word of letters/digits: look it up in every keyword group active in this range.
        // 由字母與數字組成的字：在此範圍內生效的每個關鍵字群組中查詢。
        else // for Keywords
        {
            // get full word
            do
            {
                nw_Word[idx] = uc;
                { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

                width = nw_MadEdit->GetUCharWidth(uc);
                nw_Widths[idx] = width;
                nw_LineWidth += width;
                ++idx;
                --nw_FirstIndex;
            }
            while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                        && IsNotDelimiter(uc = nw_ucqueue.front().ucs4()));

            nw_Word[idx] = 0;

            // check if is Keyword
            vector < MadSyntaxKeyword >::iterator kit = m_CustomKeyword.begin();
            vector < MadSyntaxKeyword >::iterator kend = m_CustomKeyword.end();
            bool bIsKeyword = false;

            if(nw_MaxKeywordLen != 0 && idx <= (int)nw_MaxKeywordLen && kit != kend)
            {
                wxString strorg(wxT(' '), idx), strlower(wxT(' '), idx);
                ucs4_t *puc=nw_Word;
                for(int i=0; i<idx; ++i)
                {
                    ucs4_t uc = *puc++;
#ifdef __WXMSW__
                    if(uc < 0x10000)
#endif
                    {
                        strorg[i] = wxChar(uc);

                        if(uc<=(ucs4_t)wxT('Z') && uc>=(ucs4_t)wxT('A'))
                            strlower[i] = wxChar(uc|0x20);
                        else
                            strlower[i] = wxChar(uc);
                    }
#ifdef __WXMSW__
                    else
                    {
                        //to surrogates????
                        strorg[i] = wxChar(0xFFFF);
                        strlower[i] = wxChar(0xFFFF);
                    }
#endif
                }

                MadKeywordSet::iterator it;
                do
                {
                    if(IsInRange(nw_State.rangeid, kit->m_InRange))
                    {
                        if(kit->m_CaseSensitive) it = kit->m_Keywords.find(strorg);
                        else                     it = kit->m_Keywords.find(strlower);
                        if(it != kit->m_Keywords.end())
                        {
                            bIsKeyword = true;
                            break;
                        }
                    }
                }
                while(++kit != kend);
            }

            if(bIsKeyword)
            {
                SetAttributes(&(kit->m_Attr));
            }
            else
            {
                SetAttributes(aeText);
            }
        }

    }
    else                                                    // Text
    {
        SetAttributes(aeText);

        do
        {
            nw_Word[idx] = uc;
            { nw_LastPopped = nw_ucqueue.front().ucs4(); nw_ucqueue.pop_front(); }

            width = nw_MadEdit->GetUCharWidth(uc);
            nw_Widths[idx] = width;
            nw_LineWidth += width;
            ++idx;
            --nw_FirstIndex;
        }
        while(--nw_RestCount && nw_LineWidth < nw_RowIndexIter->m_Width
                    && (uc = nw_ucqueue.front().ucs4()) >= 0x100);

        nw_Word[idx] = 0;

    }

    //wxASSERT(nw_RowIndexIter->m_Width >= nw_LineWidth);
    //if(nw_RowIndexIter->m_Width < nw_LineWidth)
    //    nw_LineWidth += 0;

    wordwidth = nw_LineWidth - old_line_width;

    // The queued words of this state are done: switch to the next state.
    // 此狀態下佇列中的字已處理完：切換到下一個狀態。
    if(nw_RestCount == 0)
    {
        // reset bgcolor
        if(nw_NextState.rangeid != nw_State.rangeid)
        {
            nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
        }
        else if(nw_NextState.blkcmtid != nw_State.blkcmtid ||
                nw_NextState.stringid != nw_State.stringid )
        {
            if(nw_NextState.directive!=0)
            {
                nw_CurrentBgColor = m_SystemAttributes[aeDirective].bgcolor;
                if(nw_CurrentBgColor==wxNullColour)
                {
                    nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
                }
            }
            else
            {
                if(nw_NextState.rangeid!=0)
                {
                    MadSyntaxRange * r=GetSyntaxRange(nw_NextState.rangeid);
                    nw_CurrentBgColor = r->bgcolor;
                    if(nw_CurrentBgColor==wxNullColour)
                    {
                        nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
                    }
                }
                else
                {
                    nw_CurrentBgColor = m_SystemAttributes[aeText].bgcolor;
                }
            }
        }

        nw_State = nw_NextState;
    }

    // End of the row: continue with the next row of a wrapped line.
    // 該列結束：接著處理自動換行後的下一列。
    if(nw_LineWidth == nw_RowIndexIter->m_Width)
    {
        nw_LineWidth = 0;

        if((++nw_RowIndexIter)->m_Width == 0)
        {
            nw_EndOfLine = true;
        }
        else
        {
            MadRowIndexIterator nextit=nw_RowIndexIter;
            ++nextit;
            nw_MaxLength = size_t(nextit->m_Start - nw_RowIndexIter->m_Start);
        }
    }

    return idx;
}

// for Printing
/// Before printing without syntax colors: save all colors and use black on white.
/// 不帶語法顏色列印前：保存所有顏色，改用白底黑字。
void MadSyntax::BeginPrint(bool printSyntax)
{
    m_PrintSyntax=printSyntax;

    if(m_PrintSyntax) return;

    // store colors
    MadAttributes *pat = m_SystemAttributes;
    MadAttributes *old = m_old_SystemAttributes;
    for(int i = 0; i < aeNone; i++)
    {
        old->color=pat->color;
        old->bgcolor=pat->bgcolor;

        pat->color=*wxBLACK;
        pat->bgcolor=*wxWHITE;

        ++pat;
        ++old;
    }

    size_t count=m_CustomRange.size();
    m_CustomRangeBgColor.resize(count);
    for(size_t i=0;i<count;i++)
    {
        m_CustomRangeBgColor[i]=m_CustomRange[i].bgcolor;
        m_CustomRange[i].bgcolor=*wxWHITE;
    }

    count = m_CustomKeyword.size();
    m_CustomKeywordColor.resize(count);
    for(size_t i=0;i<count;i++)
    {
        m_CustomKeywordColor[i].color=m_CustomKeyword[i].m_Attr.color;
        m_CustomKeywordColor[i].bgcolor=m_CustomKeyword[i].m_Attr.bgcolor;

        m_CustomKeyword[i].m_Attr.color=*wxBLACK;
        m_CustomKeyword[i].m_Attr.bgcolor=*wxWHITE;
    }
}

/// Restore the colors saved by BeginPrint(). 還原 BeginPrint() 保存的顏色。
void MadSyntax::EndPrint()
{
    if(m_PrintSyntax) return;

    // store colors
    MadAttributes *pat = m_SystemAttributes;
    MadAttributes *old = m_old_SystemAttributes;
    for(int i = 0; i < aeNone; i++)
    {
        pat->color=old->color;
        pat->bgcolor=old->bgcolor;

        ++pat;
        ++old;
    }

    size_t count=m_CustomRange.size();
    for(size_t i=0;i<count;i++)
    {
        m_CustomRange[i].bgcolor=m_CustomRangeBgColor[i];
    }

    count = m_CustomKeyword.size();
    for(size_t i=0;i<count;i++)
    {
        m_CustomKeyword[i].m_Attr.color=m_CustomKeywordColor[i].color;
        m_CustomKeyword[i].m_Attr.bgcolor=m_CustomKeywordColor[i].bgcolor;
    }
}

/**
 * @brief Load the user's colors of this syntax (.att), or a given file.
 *        載入此語法的使用者顏色（.att）或指定的檔案。
 *
 * If the user never saved colors, wxDEdit applies the default "Dark" scheme.
 * 若使用者從未儲存過顏色，wxDEdit 會套用預設的 "Dark" 配色方案。
 */
void MadSyntax::LoadAttributes(const wxString &file)
{
    wxString attfile=file;
    if(attfile.IsEmpty())
    {
        attfile=GetAttributeFileByTitle(m_Title);
    }
    if(wxFileExists(attfile))
    {
        MadSyntax *att=new MadSyntax(attfile);
        AssignAttributes(att);
        delete att;
    }
    else if(file.IsEmpty())
    {
        // no colors saved for this syntax: use the default scheme (Dark)
        if(!s_Loaded) LoadSyntaxFiles();
        LoadScheme(wxT(WXDEDIT_DEFAULT_SCHEME), this);
    }
}

/// Color name for saving: a known name, RRGGBB, or "None".
/// 儲存用的顏色名稱：已知的名稱、RRGGBB，或 "None"。
wxString GetColorName(wxColour &c)
{
    if(!c.Ok() || c==wxNullColour) return wxString(wxT("None"));
    
    wxString name=wxTheColourDatabase->FindName(c);
    if(name.IsEmpty())
    {
        name.Printf(wxT("%02X%02X%02X"), c.Red(), c.Green(), c.Blue());
    }
    return name;
}
/// Style string for saving, e.g. " Bold Italic". 儲存用的樣式字串，例如 " Bold Italic"。
wxString GetStyleString(MadFontStyles s)
{
    wxString str;
    if((s&fsBold)!=0) str+=wxT(" Bold");
    if((s&fsItalic)!=0) str+=wxT(" Italic");
    if((s&fsUnderline)!=0) str+=wxT(" Underline");
    return str;
}

/// Save the colors (ranges, built-in elements, keyword groups) to an .att/.sch file.
/// 將顏色（範圍、內建元素、關鍵字群組）存到 .att／.sch 檔。
void MadSyntax::SaveAttributes(const wxString &file)
{
    wxString attfile=file;
    if(attfile.IsEmpty())
    {
        attfile=GetAttributeFileByTitle(m_Title);
    }
    wxFileName fn(attfile);
    wxString dir=fn.GetPath(wxPATH_GET_VOLUME );
    if(!wxDirExists(dir))
    {
        wxMkdir(dir);
    }

    wxFileConfig syn(wxEmptyString,wxEmptyString,attfile,wxEmptyString,wxCONFIG_USE_RELATIVE_PATH|wxCONFIG_USE_NO_ESCAPE_CHARACTERS);

    // write custom ranges
    wxString str, value;
    size_t i;
    for(i=0; i<m_CustomRange.size(); i++)
    {
        wxString s, cname;
        cname=GetColorName(m_CustomRange[i].bgcolor);
        s.Printf(wxT(" %d b%d e%d %s"), int(i+1), int(i+1), int(i+1), cname.c_str());
        str+=s;
    }
    syn.Write(wxT("/CustomRange"), str);

    // write system attributes
    for(i=aeText; i<aeActiveLine; ++i)
    {
        str.Printf(wxT("/%sColor"), SystemAttributesName[i]);
        value.Printf(wxT("%s"), GetColorName(m_SystemAttributes[i].color).c_str());
        syn.Write(str, value);
        str.Printf(wxT("/%sBgColor"), SystemAttributesName[i]);
        value.Printf(wxT("%s"), GetColorName(m_SystemAttributes[i].bgcolor).c_str());
        syn.Write(str, value);
        str.Printf(wxT("/%sStyle"), SystemAttributesName[i]);
        value.Printf(wxT("%s"), GetStyleString(m_SystemAttributes[i].style).c_str());
        syn.Write(str, value);
    }
    str.Printf(wxT("/%sColor"), SystemAttributesName[aeActiveLine]);
    value.Printf(wxT("%s"), GetColorName(m_SystemAttributes[aeActiveLine].color).c_str());
    syn.Write(str, value);

    str.Printf(wxT("/%sColor"), SystemAttributesName[aeBookmark]);
    value.Printf(wxT("%s"), GetColorName(m_SystemAttributes[aeBookmark].color).c_str());
    syn.Write(str, value);
	str.Printf(wxT("/%sBgColor"), SystemAttributesName[aeBookmark]);
	value.Printf(wxT("%s"), GetColorName(m_SystemAttributes[aeBookmark].bgcolor).c_str());
	syn.Write(str, value);

    // write custom keywords
    for(i=0; i<m_CustomKeyword.size(); i++)
    {
        str.Printf(wxT("/%x.Keyword/Color"), int(i+1));
        value.Printf(wxT("%s"), GetColorName(m_CustomKeyword[i].m_Attr.color).c_str());
        syn.Write(str, value);
        str.Printf(wxT("/%x.Keyword/BgColor"), int(i+1));
        value.Printf(wxT("%s"), GetColorName(m_CustomKeyword[i].m_Attr.bgcolor).c_str());
        syn.Write(str, value);
        str.Printf(wxT("/%x.Keyword/Style"), int(i+1));
        value.Printf(wxT("%s"), GetStyleString(m_CustomKeyword[i].m_Attr.style).c_str());
        syn.Write(str, value);
    }
}

/// Copy the colors of @p syn by position (range n, keyword group n).
/// 依位置（第 n 個範圍、第 n 個關鍵字群組）複製 @p syn 的顏色。
void MadSyntax::AssignAttributes(MadSyntax *syn, bool add)
{
    if(this == syn || syn == nullptr) return;

    size_t i;
    for(i=0; i<m_CustomRange.size() && i<syn->m_CustomRange.size(); i++)
    {
        m_CustomRange[i].bgcolor = syn->m_CustomRange[i].bgcolor;
    }
    if(add)
    {
        for(; i<syn->m_CustomRange.size(); i++)
        {
            MadSyntaxRange ra;
            ra.bgcolor = syn->m_CustomRange[i].bgcolor;
            m_CustomRange.push_back(ra);
        }
    }

    for(i=aeText; i<aeNone; ++i)
    {
        m_SystemAttributes[i].color = syn->m_SystemAttributes[i].color;
        m_SystemAttributes[i].bgcolor = syn->m_SystemAttributes[i].bgcolor;
        m_SystemAttributes[i].style = syn->m_SystemAttributes[i].style;
    }

    for(i=0; i<m_CustomKeyword.size() && i<syn->m_CustomKeyword.size(); i++)
    {
        m_CustomKeyword[i].m_Attr.color = syn->m_CustomKeyword[i].m_Attr.color;
        m_CustomKeyword[i].m_Attr.bgcolor = syn->m_CustomKeyword[i].m_Attr.bgcolor;
        m_CustomKeyword[i].m_Attr.style = syn->m_CustomKeyword[i].m_Attr.style;
    }
    if(add)
    {
        for(; i<syn->m_CustomKeyword.size(); i++)
        {
            MadSyntaxKeyword ke;
            ke.m_Attr.color  = syn->m_CustomKeyword[i].m_Attr.color;
            ke.m_Attr.bgcolor = syn->m_CustomKeyword[i].m_Attr.bgcolor;
            ke.m_Attr.style = syn->m_CustomKeyword[i].m_Attr.style;
            m_CustomKeyword.push_back(ke);
        }
    }
}


//===========================================================================
// code folding: per-line scanner
//===========================================================================
namespace
{
    /// Unicode lower case for case-insensitive folding words. 摺疊關鍵字不分大小寫時用的 Unicode 小寫轉換。
    inline ucs4_t FoldLower(ucs4_t c)
    {
        return (ucs4_t)u_tolower((UChar32)c);
    }

    // match string s (wxString) at position i of line
    bool FoldMatchAt(const std::vector<ucs4_t> &line, size_t i, const wxString &s, bool cs)
    {
        if(s.IsEmpty() || i + s.Len() > line.size()) return false;
        for(size_t k = 0; k < s.Len(); ++k)
        {
            ucs4_t a = line[i + k], b = (ucs4_t)wxUniChar(s[k]).GetValue();
            if(cs ? (a != b) : (FoldLower(a) != FoldLower(b))) return false;
        }
        return true;
    }
}

/**
 * Folding is computed per line from the line text and the tokenizer state
 * at its start, independent of the drawing code:
 *  1. Skip strings and comments, collect brace events and words.
 *  2. A block comment that spans lines is a fold when FoldComment=Yes.
 *  3. Resolve the words: FoldOpen +1, FoldClose -1, FoldMiddle -1 then +1.
 *     FoldFirstWordOnly keeps only the first word, FoldStatementStart only
 *     words after ; & | ( { ` (shell), and a FoldWord with a lastword
 *     (TTL "if ... then") counts only if the line ends with it.
 * The editor sums @p net over the lines to get the depth of every line.
 *
 * 摺疊依據每一行的文字與該行開頭的斷詞器狀態逐行計算，與繪製程式碼無關：
 *  1. 略過字串與註解，收集括號事件與字。
 *  2. 當 FoldComment=Yes 時，跨行的區塊註解可摺疊。
 *  3. 判定各字：FoldOpen +1、FoldClose -1、FoldMiddle 先 -1 再 +1。
 *     FoldFirstWordOnly 只看第一個字；FoldStatementStart 只看 ; & | ( { `
 *     之後的字（shell）；帶有 lastword 的 FoldWord（TTL 的 "if ... then"）
 *     只有在該行以它結尾時才算數。
 * 編輯器把各行的 @p net 累加起來，即得到每一行的深度。
 */
void MadSyntax::ComputeFold(const UnicodeString &ustr, const MadLineState &state, int &net, int &minv)
{
    net = 0;
    minv = 0;
    if(!HasFolding())
        return;

    // decode the line (stop at newline)
    std::vector<ucs4_t> line;
    line.reserve(ustr.length());
    for(int32_t i = 0; i < ustr.length(); )
    {
        UChar32 c = ustr.char32At(i);
        if(c == 0x0D || c == 0x0A) break;
        line.push_back((ucs4_t)c);
        i += U16_LENGTH(c);
    }
    const size_t n = line.size();
    const bool cs = m_CaseSensitive;

    // events: +1 open, -1 close; keywords are collected first and resolved later
    struct Ev { int delta; size_t word; };   // word: index into words, or size_t(-1) for braces
    std::vector<Ev> evs;
    std::vector<std::vector<ucs4_t> > words;

    size_t incomment = state.CommentId;      // 1-based block comment id
    size_t instring = state.StringId;        // 1-based string char id
    bool only_space_before = true;
    ucs4_t prev_sig = 0;                     // previous significant (non-space) char outside strings/comments
    std::vector<bool> word_at_stmt;          // per word: is at statement start
    bool comment_from_prev_line = (incomment != 0);
    bool comment_opened_here = false;

    size_t i = 0;
    while(i < n)
    {
        ucs4_t c = line[i];

        if(incomment)
        {
            if(incomment <= m_BlockCommentOff.size() && FoldMatchAt(line, i, m_BlockCommentOff[incomment-1], cs))
            {
                i += m_BlockCommentOff[incomment-1].Len();
                incomment = 0;
                if(m_FoldComment && comment_from_prev_line)
                    evs.push_back(Ev{-1, size_t(-1)});
                comment_from_prev_line = false;
                comment_opened_here = false;
            }
            else ++i;
            continue;
        }
        if(instring)
        {
            if(c == nw_EscapeChar && m_EscapeInString) i += 2;
            else
            {
                if(instring <= m_StringChar.Len() && c == (ucs4_t)wxUniChar(m_StringChar[instring-1]).GetValue())
                    instring = 0;
                ++i;
            }
            continue;
        }

        // (always as a whole word for word-like leaders, independent of LineCommentWholeWord)
        // （像字一樣的起始字串一律需為完整的字，與 LineCommentWholeWord 無關）
        // line comment: rest of line is ignored
        bool is_lc = false;
        for(size_t k = 0; k < m_LineComment.size(); ++k)
        {
            if((!m_LineCommentAtBOL || only_space_before) && FoldMatchAt(line, i, m_LineComment[k], cs))
            {
                // word-like comment leaders (e.g. "rem") must be whole words
                const wxString &lc = m_LineComment[k];
                ucs4_t lc0 = (ucs4_t)wxUniChar(lc[0]).GetValue();
                if(!IsDelimiter(lc0) && lc0 > 0x20)
                {
                    size_t e = i + lc.Len();
                    bool prev_ok = (i == 0) || IsDelimiter(line[i-1]) || line[i-1] <= 0x20;
                    bool next_ok = (e >= n) || IsDelimiter(line[e]) || line[e] <= 0x20;
                    if(!prev_ok || !next_ok) continue;
                }
                is_lc = true;
                break;
            }
        }
        if(is_lc) break;

        // block comment on
        bool is_bc = false;
        for(size_t k = 0; k < m_BlockCommentOn.size(); ++k)
        {
            if(FoldMatchAt(line, i, m_BlockCommentOn[k], cs))
            {
                incomment = k + 1;
                i += m_BlockCommentOn[k].Len();
                is_bc = true;
                comment_opened_here = true;
                break;
            }
        }
        if(is_bc) { only_space_before = false; continue; }

        // string
        int sidx = m_StringChar.Find(wxUniChar(c));
        if(c > 0x20 && sidx != wxNOT_FOUND)
        {
            instring = size_t(sidx) + 1;
            ++i;
            only_space_before = false;
            prev_sig = c;
            continue;
        }

        if(c == nw_EscapeChar && i + 1 < n) { i += 2; only_space_before = false; continue; }

        // braces
        bool is_brace = false;
        for(size_t k = 0; k < m_FoldBraceOpen.size(); ++k)
        {
            if(c == m_FoldBraceOpen[k]) { evs.push_back(Ev{+1, size_t(-1)}); is_brace = true; break; }
            if(c == m_FoldBraceClose[k]) { evs.push_back(Ev{-1, size_t(-1)}); is_brace = true; break; }
        }
        if(is_brace) { ++i; only_space_before = false; prev_sig = c; continue; }

        // word ('#' directly before a word is part of it: "#if", "#endif")
        const bool hashword = (c == '#' && i + 1 < n && line[i+1] > 0x20 && !IsDelimiter(line[i+1]));
        if(hashword || (c > 0x20 && !IsDelimiter(c)))
        {
            std::vector<ucs4_t> w;
            if(hashword) { w.push_back('#'); ++i; }
            while(i < n && line[i] > 0x20 && !IsDelimiter(line[i]))
            {
                w.push_back(cs ? line[i] : FoldLower(line[i]));
                ++i;
            }
            if(!m_FoldOpen.empty() || !m_FoldClose.empty() || !m_FoldMiddle.empty())
            {
                const bool stmt = (prev_sig == 0 || prev_sig == ';' || prev_sig == '&' || prev_sig == '|' ||
                                   prev_sig == '(' || prev_sig == '{' || prev_sig == '`');
                words.push_back(w);
                word_at_stmt.push_back(stmt);
                evs.push_back(Ev{0, words.size() - 1});
            }
            only_space_before = false;
            prev_sig = 'a';
            continue;
        }

        if(c > 0x20) { only_space_before = false; prev_sig = c; }
        ++i;
    }

    // a block comment that starts here and continues on the next line opens a fold
    if(m_FoldComment && incomment != 0 && comment_opened_here)
        evs.push_back(Ev{+1, size_t(-1)});

    // resolve keywords
    auto eq = [&](const std::vector<ucs4_t> &a, const std::vector<ucs4_t> &b) -> bool
    {
        if(a.size() != b.size()) return false;
        for(size_t k = 0; k < a.size(); ++k)
        {
            ucs4_t x = cs ? b[k] : FoldLower(b[k]);
            if(a[k] != x) return false;
        }
        return true;
    };
    auto find = [&](const std::vector<FoldWord> &list, const std::vector<ucs4_t> &w) -> const FoldWord*
    {
        for(size_t k = 0; k < list.size(); ++k)
            if(eq(w, list[k].word)) return &list[k];
        return nullptr;
    };

    int d = 0;
    for(size_t e = 0; e < evs.size(); ++e)
    {
        if(evs[e].word == size_t(-1))
        {
            d += evs[e].delta;
        }
        else
        {
            const size_t wi = evs[e].word;
            // first-word-only languages (TTL, ASPECT, UEFI shell): only the statement keyword counts
            if(m_FoldFirstWordOnly && !(wi == 0 && e == 0))
                continue;
            if(m_FoldStatementStart && !word_at_stmt[wi])
                continue;

            const std::vector<ucs4_t> &w = words[wi];
            if(const FoldWord *fw = find(m_FoldOpen, w))
            {
                if(!fw->lastword.empty() && !eq(words.back(), fw->lastword))
                    continue;
                d += 1;
            }
            else if(find(m_FoldClose, w))
            {
                d -= 1;
            }
            else if(find(m_FoldMiddle, w))
            {
                d -= 1;
                if(d < minv) minv = d;
                d += 1;
            }
        }
        if(d < minv) minv = d;
    }
    net = d;
}
