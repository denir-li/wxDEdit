///////////////////////////////////////////////////////////////////////////////
// vim:         sw=4 ts=4 expandtab
// Name:        wxmedit/wxmedit_advanced.cpp
// Description: Advanced Functions of wxMEdit
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2006-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxmedit_advanced.cpp
 * @brief MadEdit functions of the Edit and Tools menus: BOM, encoding and
 *        Chinese conversion, newline conversion, indent, comment, case,
 *        half / full width, word count, sorting, wrap / newline and
 *        space / tab conversion, and the multiple insertion points.
 *        MadEdit 在「編輯」與「工具」選單中的功能：BOM、編碼與中文轉換、
 *        換行字元轉換、縮排、註解、大小寫、半形／全形、字數統計、排序、
 *        自動換行與換行字元互轉、空白與 Tab 互轉，以及多重插入點。
 */
#include "wxmedit.h"
#include "../xm/cxx11.h"
#include "trad_simp.h"
#include "../wxm/case_conv.h"
#include "../xm/ublock.h"
#include "../xm/uutils.h"
#include "../mad_utils.h"
#include "../wxm/searcher.h"

#include <boost/scoped_ptr.hpp>
#include <climits>
#include <algorithm>
#include <boost/algorithm/string/predicate.hpp>

#include <algorithm>
#include <vector>
using std::vector;

#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif

namespace algo = boost::algorithm;

//==============================================================================

/// Add or remove the BOM of a Unicode file (one Undo step). 加入或移除 Unicode 檔案的 BOM（一個復原步驟）。
void MadEdit::ToggleBOM()
{
    if(IsReadOnly() || !IsTextFile() || !IsUnicodeFile())
        return;

    size_t len = size_t(m_Lines->m_LineList.begin()->m_RowIndices[0].m_Start);

    if(len!=0)    // remove BOM
    {
        MadDeleteUndoData *dudata = new MadDeleteUndoData;

        dudata->m_Pos = 0;
        dudata->m_Size = len;

        MadLineIterator lit = DeleteInsertData(dudata->m_Pos, dudata->m_Size, &dudata->m_Data, 0, nullptr);

        MadUndo *undo = m_UndoBuffer->Add();
        undo->m_CaretPosBefore = m_CaretPos.pos;
        undo->m_Undos.push_back(dudata);

        m_Lines->Reformat(lit, lit);

        if((m_CaretPos.pos-=len)<0) m_CaretPos.pos=0;

        undo->m_CaretPosAfter = m_CaretPos.pos;

        UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);

        // update selection pos
        // 更新選取位置
        if(m_Selection)
        {
            if((m_SelectionBegin->pos-=len)<0) m_SelectionBegin->pos=0;
            if((m_SelectionEnd->pos-=len)<0)   m_SelectionEnd->pos=0;
            UpdateSelectionPos();
        }
    }
    else            // add BOM
    {
        MadBlock blk(m_Lines->m_MemData, -1, 0);
        ucs4_t bom=0xFEFF;
        UCStoBlock(&bom, 1, blk);

        MadInsertUndoData *insud = new MadInsertUndoData;
        insud->m_Pos = 0;
        insud->m_Size = blk.m_Size;

        insud->m_Data.push_back(blk);

        MadUndo *undo = m_UndoBuffer->Add();
        undo->m_CaretPosBefore = m_CaretPos.pos;
        undo->m_CaretPosAfter = m_CaretPos.pos+blk.m_Size;
        undo->m_Undos.push_back(insud);

        MadLineIterator lit = DeleteInsertData(insud->m_Pos, 0, nullptr, insud->m_Size, &insud->m_Data);

        m_Lines->Reformat(lit, lit);

        m_CaretPos.pos=undo->m_CaretPosAfter;
        UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);

        if(m_Selection)
        {
            m_SelectionBegin->pos+=blk.m_Size;
            m_SelectionEnd->pos+=blk.m_Size;
            UpdateSelectionPos();
        }
    }

    if(m_EditMode==emHexMode)
    {
        m_RepaintAll=true;
        Refresh(false);
    }

    m_Modified = true;

    DoSelectionChanged();
    DoStatusChanged();
}


/// Simplified / Traditional / Japanese kanji conversion of a text (trad_simp tables).
/// 文字的簡體／繁體／日文漢字轉換（使用 trad_simp 對照表）。
wxString *ConvertTextToNewString(const wxString& text, MadConvertChineseFlag flag)
{
    wxString *ptext=nullptr;
    if(text.Len()!=0)
    {
        wxChar *str=new wxChar[text.Len()];
        int count=::ConvertChinese(text.c_str(), str, text.Len(), flag);
        if(count>0)
        {
            ptext=new wxString(str, text.Len());
        }
        delete []str;
    }
    return ptext;
}

/// Decode the text, optionally convert Chinese, and re-encode it in @p newenc (one Undo step).
/// 解碼文字，視需要進行中文轉換，再以 @p newenc 重新編碼（一個復原步驟）。
void MadEdit::ConvertEncoding(const std::wstring & newenc, MadConvertEncodingFlag flag)
{
    if (IsReadOnly() || !IsTextFile())
        return;

    if (algo::iequals(newenc, m_Encoding->GetName()))
    {
        switch(flag)
        {
        case cefTC2SC:
        case cefSC2TC:
        case cefJK2TC:
        case cefJK2SC:
        case cefC2JK:
            ConvertChinese(flag);
            break;
        default: break;
        }
        return;
    }

    if (m_Lines->m_Size == 0)
    {
        SetEncoding(newenc);
        return;
    }

    WXMLocations loc = SaveLocations();

    bool ignoreBOM=true;
    xm::Encoding* enc = xm::EncodingManager::Instance().GetEncoding(newenc);
    if (enc->IsUnicodeEncoding())
    {
        ignoreBOM=false;
    }

    wxString text, *ptext=nullptr;
    GetText(text, ignoreBOM);

    if (flag != cefNone)
    {
        MadConvertEncodingFlag cefs[]= { cefSC2TC, cefTC2SC, cefJK2TC, cefJK2SC, cefC2JK };
        MadConvertChineseFlag ccfs[]= { ccfSimp2Trad, ccfTrad2Simp, ccfKanji2Trad, ccfKanji2Simp, ccfChinese2Kanji };
        for (size_t i=0; i<sizeof(cefs)/sizeof(cefs[0]); ++i)
        {
            if (flag==cefs[i])
            {
                ptext=ConvertTextToNewString(text, ccfs[i]);
                break;
            }
        }
    }

    m_LoadingFile=true; // don't reformat
    SetEncoding(newenc);
    m_LoadingFile=false;

    if (ptext)
    {
        SetText(*ptext);
        delete ptext;
    }
    else
    {
        SetText(text);
    }

    RestoreLocations(loc);
}

/// Chinese conversion of the selection or the whole text, in the same encoding.
/// 在相同編碼下，對選取範圍或整份文字進行中文轉換。
void MadEdit::ConvertChinese(MadConvertEncodingFlag flag)
{
    if(IsReadOnly() || !IsTextFile() || m_Lines->m_Size==0)
        return;

    WXMLocations loc = SaveLocations();

    wxString text, *ptext=nullptr;
    GetText(text, false);

    if(flag != cefNone)
    {
        MadConvertEncodingFlag cefs[]=
            { cefSC2TC, cefTC2SC, cefJK2TC, cefJK2SC, cefC2JK };
        MadConvertChineseFlag ccfs[]=
            { ccfSimp2Trad, ccfTrad2Simp, ccfKanji2Trad, ccfKanji2Simp, ccfChinese2Kanji };
        for(size_t i=0; i<sizeof(cefs)/sizeof(cefs[0]); ++i)
        {
            if(flag==cefs[i])
            {
                ptext=ConvertTextToNewString(text, ccfs[i]);
                break;
            }
        }
    }

    if(ptext!=nullptr)
    {
        SetText(*ptext);
        delete ptext;
    }

    RestoreLocations(loc);
}

/// Rewrite every newline as @p nl (one Undo step). 將每個換行字元改寫為 @p nl（一個復原步驟）。
void MadEdit::ConvertNewLine(const wxm::NewLineChar& nl)
{
    if(IsReadOnly() || !IsTextFile())
        return;

    if(m_Lines->m_LineCount<2)
    {
        m_newline = &nl;
        m_newline_for_insert = &nl;
        DoStatusChanged();
        return;
    }

    MadBlock newline_blk(m_Lines->m_MemData, -1, 0);
    NewLineToBlock(nl, newline_blk);

    wxByte newlinedata[16];
    size_t newlinesize = size_t(newline_blk.m_Size);
    m_Lines->m_MemData->Get(newline_blk.m_Pos, newlinedata, newlinesize);

    vector<wxByte> buffervector;
    wxByte *buf=nullptr;

    MadBlock blk(m_Lines->m_MemData, m_Lines->m_MemData->m_Size, 0);

    MadLineIterator lit=m_Lines->m_LineList.begin();
    int lineid=0;
    int count=int(m_Lines->m_LineCount-1);

    wxFileOffset newCaretPos=m_CaretPos.pos;

    do
    {
        size_t size = size_t(lit->m_Size-lit->m_NewLineSize);

        if(size>0)
        {
            if(buffervector.size()<size)
            {
                buffervector.resize(size);
                buf=&buffervector[0];
            }

            // add line text
            // 加入該行文字
            lit->Get(0, buf, size);
            m_Lines->m_MemData->Put(buf, size);
            blk.m_Size+=size;
        }

        if(lineid==count)   // last line
            break;

        // add newline char
        // 加入換行字元
        m_Lines->m_MemData->Put(newlinedata, newlinesize);
        blk.m_Size+=newlinesize;

        if(lineid<m_CaretPos.lineid)
        {
            newCaretPos= newCaretPos - lit->m_NewLineSize + newlinesize;
        }
        else if(lineid==m_CaretPos.lineid)
        {
            wxFileOffset len = lit->m_Size - lit->m_NewLineSize;
            if(m_CaretPos.linepos > len)
            {
                len = m_CaretPos.linepos - len;
                if(len>=(wxFileOffset)newlinesize)
                {
                    wxFileOffset newlen= newlinesize - 1;
                    newCaretPos -= (len-newlen);
                }
            }
        }

        ++lit;
    }
    while(++lineid<=count);

    MadOverwriteUndoData *oudata = new MadOverwriteUndoData();

    oudata->m_Pos = 0;
    oudata->m_DelSize = m_Lines->m_Size;

    oudata->m_InsSize = blk.m_Size;
    oudata->m_InsData.push_back(blk);

    DeleteInsertData(oudata->m_Pos, oudata->m_DelSize, &oudata->m_DelData,
                                    oudata->m_InsSize, &oudata->m_InsData);

    MadUndo *undo=m_UndoBuffer->Add();
    undo->m_CaretPosBefore=m_CaretPos.pos;
    undo->m_CaretPosAfter=newCaretPos;
    undo->m_Undos.push_back(oudata);

    m_CaretPos.pos=newCaretPos;

    if(m_Selection)
    {
        m_Selection=false;
        m_RepaintSelection=true;
    }
    m_RepaintAll=true;
    Refresh(false);

    ReformatAll();

    m_newline = &nl;
    m_newline_for_insert = &nl;
    m_Modified=true;

    DoSelectionChanged();
    DoStatusChanged();
}

/// The selected bytes as hex text ("0D 0A" or "0D0A"). 以十六進位文字表示選取的位元組（"0D 0A" 或 "0D0A"）。
void MadEdit::GetSelHexString(wxString &ws, bool withSpace)
{
    if(!m_Selection) return;

    MadLineIterator lit=m_SelectionBegin->iter;
    wxFileOffset linepos=m_SelectionBegin->linepos;
    wxFileOffset pos=m_SelectionBegin->pos;

    do
    {
        int b=lit->Get(linepos);

        ws<< wxChar(ToHex(b>>4));
        ws<< wxChar(ToHex(b&0xf));

        if(withSpace)
        {
            ws<< wxChar(' ');
        }

        if(++linepos == lit->m_Size)
        {
            ++lit;
            linepos=0;
        }
    }
    while(++pos < m_SelectionEnd->pos);

}

void MadEdit::CopyAsHexString(bool withSpace)
{
    if(!m_Selection) return;

    wxString ws;
    GetSelHexString(ws, withSpace);
    PutTextToClipboard(ws);
}


/// Indent / unindent the selected lines (or the caret line) by one level. 將選取的行（或插入點所在行）增加／減少一層縮排。
void MadEdit::IncreaseDecreaseIndent(bool incIndent)
{
    if(IsReadOnly() || m_EditMode==emHexMode)
        return;

    bool oldModified=m_Modified;

    MadBlock blk(m_Lines->m_MemData, m_Lines->m_MemData->m_Size, 0);

    MadLineIterator lit;
    size_t count;
    bool SelEndAtBOL=false;
    wxFileOffset linestartpos;
    if(m_Selection && m_SelectionBegin->lineid!=m_SelectionEnd->lineid)
    {
        lit=m_SelectionBegin->iter;
        if(m_SelectionEnd->linepos == 0) // selend at begin of line
        {
            count = m_SelectionEnd->lineid - m_SelectionBegin->lineid;
            SelEndAtBOL=true;
        }
        else
        {
            count = m_SelectionEnd->lineid - m_SelectionBegin->lineid +1;
        }

        // save first line pos
        // 記下第一行的位置
        linestartpos=lit->m_RowIndices.front().m_Start;
        m_SelectionPos1.pos = m_SelectionBegin->pos - m_SelectionBegin->linepos + linestartpos;
    }
    else
    {
        lit=m_CaretPos.iter;
        count=1;
        SelEndAtBOL=true;

        // save first line pos
        linestartpos=lit->m_RowIndices.front().m_Start;
        m_SelectionPos1.pos = m_CaretPos.pos - m_CaretPos.linepos + linestartpos;
    }

    vector<wxByte> buffervector;
    buffervector.resize(2048);
    wxByte *buf=&buffervector[0];

    vector <ucs4_t> spaces;
    xm::UCQueue ucqueue;
    wxFileOffset delsize=0;
    for(;;)  // for each line
    {
        --count;
        m_Lines->InitNextUChar(lit, linestartpos);

        delsize += (lit->m_Size-linestartpos);
        ucs4_t uc=0x0D;
        wxFileOffset nonspacepos=linestartpos;

        linestartpos=0;
        spaces.clear();
        ucqueue.clear();

        // get spaces at begin of line
        // 取得行首的空白
        while(m_Lines->NextUChar(ucqueue))
        {
            uc=ucqueue.back().ucs4();
            if(uc==0x20 || uc==0x09)
            {
                spaces.push_back(uc);
                nonspacepos+=ucqueue.back().nbytes();
            }
            else
            {
                break;
            }
        }

        // writeback the indent-spaces and rest content of line
        // 寫回縮排空白與該行其餘內容
        if(spaces.size()!=0 || (uc!=0x0D && uc!=0x0A)) // this line is not a empty line
        {
            if(incIndent)
                IncreaseIndentSpaces(spaces);
            else
                DecreaseIndentSpaces(spaces);

            if(spaces.size()!=0)
                UCStoBlock(&spaces[0], spaces.size(), blk);
        }

        size_t size = size_t(lit->m_Size - nonspacepos);
        if(count==0 && !SelEndAtBOL)
        {
            // exclude NewLine chars
            // 不包含換行字元
            size -= lit->m_NewLineSize;
            delsize -= lit->m_NewLineSize;
        }

        if(size>0)
        {
            if(buffervector.size()<size)
            {
                buffervector.resize(size);
                buf=&buffervector[0];
            }

            lit->Get(nonspacepos, buf, size);
            m_Lines->m_MemData->Put(buf, size);
            blk.m_Size+=size;
        }

        if(count==0)
            break;

        ++lit;
    }

    if(blk.m_Size==0 && delsize==0)
        return;

    MadOverwriteUndoData *oudata = new MadOverwriteUndoData();

    oudata->m_Pos = m_SelectionPos1.pos;
    oudata->m_DelSize = delsize;

    oudata->m_InsSize = blk.m_Size;
    oudata->m_InsData.push_back(blk);

    lit = DeleteInsertData(oudata->m_Pos, oudata->m_DelSize, &oudata->m_DelData,
                                          oudata->m_InsSize, &oudata->m_InsData);

    MadUndo *undo=m_UndoBuffer->Add();
    undo->m_CaretPosBefore=m_CaretPos.pos;
    undo->m_CaretPosAfter=oudata->m_Pos;
    undo->m_Undos.push_back(oudata);

    /*count = */m_Lines->Reformat(lit, lit);

    m_CaretPos.pos=oudata->m_Pos;
    UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);

    m_Selection=true;
    m_SelectionPos2.pos=m_SelectionPos1.pos+blk.m_Size;
    UpdateSelectionPos();
    m_SelectionBegin=&m_SelectionPos1;
    m_SelectionEnd=&m_SelectionPos2;

    AppearCaret();
    UpdateScrollBarPos();
    m_LastCaretXPos = m_CaretPos.xpos;

    m_RepaintAll = true;
    Refresh(false);

    bool sc=(oldModified==false);
    m_Modified=true;

    DoSelectionChanged();
    if(sc) DoStatusChanged();
}

/// Insert / remove the syntax's line comment after the indentation of every selected line (one Undo step).
/// 在每個選取行的縮排之後插入／移除語法的行註解字串（一個復原步驟）。
void MadEdit::CommentUncomment(bool comment)
{
    if(IsReadOnly() || m_EditMode==emHexMode || m_Syntax->m_LineComment.empty())
        return;

    bool oldModified=m_Modified;

    MadBlock blk(m_Lines->m_MemData, m_Lines->m_MemData->m_Size, 0);

    MadLineIterator lit;
    size_t count;
    bool SelEndAtBOL=false;
    wxFileOffset linestartpos;
    if(m_Selection && m_SelectionBegin->lineid!=m_SelectionEnd->lineid)
    {
        lit=m_SelectionBegin->iter;
        if(m_SelectionEnd->linepos == 0) // selend at begin of line
        {
            count = m_SelectionEnd->lineid - m_SelectionBegin->lineid;
            SelEndAtBOL=true;
        }
        else
        {
            count = m_SelectionEnd->lineid - m_SelectionBegin->lineid +1;
        }

        // save first line pos
        linestartpos=lit->m_RowIndices.front().m_Start;
        m_SelectionPos1.pos = m_SelectionBegin->pos - m_SelectionBegin->linepos + linestartpos;
    }
    else
    {
        lit=m_CaretPos.iter;
        count=1;
        SelEndAtBOL=true;

        // save first line pos
        linestartpos=lit->m_RowIndices.front().m_Start;
        m_SelectionPos1.pos = m_CaretPos.pos - m_CaretPos.linepos + linestartpos;
    }

    wxString &str=m_Syntax->m_LineComment.front();
    vector <ucs4_t> commentstr;
    const size_t commentlen=str.size();
    for(size_t i=0;i<commentlen;i++)
    {
        commentstr.push_back(str[i]);
    }

    vector<wxByte> buffervector;
    buffervector.resize(2048);
    wxByte *buf=&buffervector[0];

    vector <ucs4_t> spaces;
    xm::UCQueue ucqueue;
    wxFileOffset delsize=0;
    for(;;)  // for each line
    {
        --count;
        m_Lines->InitNextUChar(lit, linestartpos);

        delsize += (lit->m_Size-linestartpos);
        ucs4_t uc=0x0D;
        wxFileOffset nonspacepos=linestartpos;

        linestartpos=0;
        spaces.clear();
        ucqueue.clear();

        // get spaces at begin of line
        while(m_Lines->NextUChar(ucqueue))
        {
            uc=ucqueue.back().ucs4();
            if(uc==0x20 || uc==0x09)
            {
                spaces.push_back(uc);
                nonspacepos+=ucqueue.back().nbytes();
            }
            else
            {
                break;
            }
        }

        // comment/uncomment the line
        // 加上或移除該行的註解
        if(uc!=0x0D && uc!=0x0A) // this line is not a empty line
        {
            // get data from the line
            vector<ucs4_t> cmt;
            size_t cmtsize=0;
            do
            {
                cmt.push_back(ucqueue.back().ucs4());
                cmtsize+=ucqueue.back().nbytes();
            }
            while(cmt.size()<commentlen && m_Lines->NextUChar(ucqueue));

            if(comment)
            {
                if(cmt!=commentstr)
                {
                    // insert the comment string
                    // 插入註解字串
                    spaces.insert(spaces.end(), commentstr.begin(), commentstr.end());
                }
            }
            else // uncomment
            {
                if(cmt==commentstr)
                {
                    nonspacepos+=cmtsize;
                }
            }
        }

        if(spaces.size()!=0)
            UCStoBlock(&spaces[0], spaces.size(), blk);

        size_t size = size_t(lit->m_Size - nonspacepos);
        if(count==0 && !SelEndAtBOL)
        {
            // exclude NewLine chars
            size -= lit->m_NewLineSize;
            delsize -= lit->m_NewLineSize;
        }

        if(size>0)
        {
            if(buffervector.size()<size)
            {
                buffervector.resize(size);
                buf=&buffervector[0];
            }

            lit->Get(nonspacepos, buf, size);
            m_Lines->m_MemData->Put(buf, size);
            blk.m_Size+=size;
        }

        if(count==0)
            break;

        ++lit;
    }

    if(blk.m_Size==0 && delsize==0)
        return;

    MadOverwriteUndoData *oudata = new MadOverwriteUndoData();

    oudata->m_Pos = m_SelectionPos1.pos;
    oudata->m_DelSize = delsize;

    oudata->m_InsSize = blk.m_Size;
    oudata->m_InsData.push_back(blk);

    lit = DeleteInsertData(oudata->m_Pos, oudata->m_DelSize, &oudata->m_DelData,
                                          oudata->m_InsSize, &oudata->m_InsData);

    MadUndo *undo=m_UndoBuffer->Add();
    undo->m_CaretPosBefore=m_CaretPos.pos;
    undo->m_CaretPosAfter=oudata->m_Pos;
    undo->m_Undos.push_back(oudata);

    /*count = */m_Lines->Reformat(lit, lit);

    m_CaretPos.pos=oudata->m_Pos;
    UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);

    m_Selection=true;
    m_SelectionPos2.pos=m_SelectionPos1.pos+blk.m_Size;
    UpdateSelectionPos();
    m_SelectionBegin=&m_SelectionPos1;
    m_SelectionEnd=&m_SelectionPos2;

    AppearCaret();
    UpdateScrollBarPos();
    m_LastCaretXPos = m_CaretPos.xpos;

    m_RepaintAll = true;
    Refresh(false);

    bool sc=(oldModified==false);
    m_Modified=true;

    DoSelectionChanged();
    if(sc) DoStatusChanged();
}


/// Case conversion of the selection (see wxm/case_conv). 選取範圍的大小寫轉換（參見 wxm/case_conv）。
void MadEdit::ToUpperCase()
{
    if(IsReadOnly() || !m_Selection)
        return;

    wxString text;
    GetSelText(text);

    wxm::WxUpperCaseConverter upperconv(text);
    upperconv.Convert();
    if(upperconv.Modified())
    {
        vector<ucs4_t> ucs;
        TranslateText(text.c_str(), text.Len(), ucs, true);

        if(m_EditMode==emColumnMode)
        {
            int colcount = m_SelectionEnd->rowid - m_SelectionBegin->rowid + 1;
            InsertColumnString(&ucs[0], ucs.size(), colcount, false, true);
        }
        else
        {
            InsertString(&ucs[0], ucs.size(), false, false, true);
        }
    }
}

void MadEdit::ToLowerCase()
{
    if(IsReadOnly() || !m_Selection)
        return;

    wxString text;
    GetSelText(text);

    wxm::WxLowerCaseConverter lowerconv(text);
    lowerconv.Convert();
    if(lowerconv.Modified())
    {
        vector<ucs4_t> ucs;
        TranslateText(text.c_str(), text.Len(), ucs, true);

        if(m_EditMode==emColumnMode)
        {
            int colcount = m_SelectionEnd->rowid - m_SelectionBegin->rowid + 1;
            InsertColumnString(&ucs[0], ucs.size(), colcount, false, true);
        }
        else
        {
            InsertString(&ucs[0], ucs.size(), false, false, true);
        }
    }
}

void MadEdit::InvertCase()
{
    if(IsReadOnly() || !m_Selection)
        return;

    wxString text;
    GetSelText(text);

    wxm::WxCaseInverter caseinv(text);
    caseinv.Convert();
    if(caseinv.Modified())
    {
        vector<ucs4_t> ucs;
        TranslateText(text.c_str(), text.Len(), ucs, true);

        if(m_EditMode==emColumnMode)
        {
            int colcount = m_SelectionEnd->rowid - m_SelectionBegin->rowid + 1;
            InsertColumnString(&ucs[0], ucs.size(), colcount, false, true);
        }
        else
        {
            InsertString(&ucs[0], ucs.size(), false, false, true);
        }
    }
}

//==============================================================================
// data are from http://zh.wikipedia.org/wiki/%E5%85%A8%E5%BD%A2
// 半形／全形對照資料取自維基百科「全形」條目
ucs2_t ASCII_Halfwidth_Fullwidth_Table[]=
{
    //halfwidth, fullwidth,
    //ASCII char
    0x0020, 0x3000,
    0x0021, 0xFF01,
    0x0022, 0xFF02,
    0x0023, 0xFF03,
    0x0024, 0xFF04,
    0x0025, 0xFF05,
    0x0026, 0xFF06,
    0x0027, 0xFF07,
    0x0028, 0xFF08,
    0x0029, 0xFF09,
    0x002A, 0xFF0A,
    0x002B, 0xFF0B,
    0x002C, 0xFF0C,
    0x002D, 0xFF0D,
    0x002E, 0xFF0E,
    0x002F, 0xFF0F,
    0x0030, 0xFF10,
    0x0031, 0xFF11,
    0x0032, 0xFF12,
    0x0033, 0xFF13,
    0x0034, 0xFF14,
    0x0035, 0xFF15,
    0x0036, 0xFF16,
    0x0037, 0xFF17,
    0x0038, 0xFF18,
    0x0039, 0xFF19,
    0x003A, 0xFF1A,
    0x003B, 0xFF1B,
    0x003C, 0xFF1C,
    0x003D, 0xFF1D,
    0x003E, 0xFF1E,
    0x003F, 0xFF1F,
    0x0040, 0xFF20,
    0x0041, 0xFF21,
    0x0042, 0xFF22,
    0x0043, 0xFF23,
    0x0044, 0xFF24,
    0x0045, 0xFF25,
    0x0046, 0xFF26,
    0x0047, 0xFF27,
    0x0048, 0xFF28,
    0x0049, 0xFF29,
    0x004A, 0xFF2A,
    0x004B, 0xFF2B,
    0x004C, 0xFF2C,
    0x004D, 0xFF2D,
    0x004E, 0xFF2E,
    0x004F, 0xFF2F,
    0x0050, 0xFF30,
    0x0051, 0xFF31,
    0x0052, 0xFF32,
    0x0053, 0xFF33,
    0x0054, 0xFF34,
    0x0055, 0xFF35,
    0x0056, 0xFF36,
    0x0057, 0xFF37,
    0x0058, 0xFF38,
    0x0059, 0xFF39,
    0x005A, 0xFF3A,
    0x005B, 0xFF3B,
    0x005C, 0xFF3C,
    0x005D, 0xFF3D,
    0x005E, 0xFF3E,
    0x005F, 0xFF3F,
    0x0060, 0xFF40,
    0x0061, 0xFF41,
    0x0062, 0xFF42,
    0x0063, 0xFF43,
    0x0064, 0xFF44,
    0x0065, 0xFF45,
    0x0066, 0xFF46,
    0x0067, 0xFF47,
    0x0068, 0xFF48,
    0x0069, 0xFF49,
    0x006A, 0xFF4A,
    0x006B, 0xFF4B,
    0x006C, 0xFF4C,
    0x006D, 0xFF4D,
    0x006E, 0xFF4E,
    0x006F, 0xFF4F,
    0x0070, 0xFF50,
    0x0071, 0xFF51,
    0x0072, 0xFF52,
    0x0073, 0xFF53,
    0x0074, 0xFF54,
    0x0075, 0xFF55,
    0x0076, 0xFF56,
    0x0077, 0xFF57,
    0x0078, 0xFF58,
    0x0079, 0xFF59,
    0x007A, 0xFF5A,
    0x007B, 0xFF5B,
    0x007C, 0xFF5C,
    0x007D, 0xFF5D,
    0x007E, 0xFF5E,
    0
};
ucs2_t Japanese_Halfwidth_Fullwidth_Table[]=
{
    //halfwidth, fullwidth,
    //Japanese char
    0xFF61, 0x3002,
    0xFF62, 0x300C,
    0xFF63, 0x300D,
    0xFF64, 0x3001,
    0xFF65, 0x30FB,
    0xFF66, 0x30F2,
    0xFF67, 0x30A1,
    0xFF68, 0x30A3,
    0xFF69, 0x30A5,
    0xFF6A, 0x30A7,
    0xFF6B, 0x30A9,
    0xFF6C, 0x30E3,
    0xFF6D, 0x30E5,
    0xFF6E, 0x30E7,
    0xFF6F, 0x30C3,
    0xFF70, 0x30FC,
    0xFF71, 0x30A2,
    0xFF72, 0x30A4,
    0xFF73, 0x30A6,
    0xFF74, 0x30A8,
    0xFF75, 0x30AA,
    0xFF76, 0x30AB,
    0xFF77, 0x30AD,
    0xFF78, 0x30AF,
    0xFF79, 0x30B1,
    0xFF7A, 0x30B3,
    0xFF7B, 0x30B5,
    0xFF7C, 0x30B7,
    0xFF7D, 0x30B9,
    0xFF7E, 0x30BB,
    0xFF7F, 0x30BD,
    0xFF80, 0x30BF,
    0xFF81, 0x30C1,
    0xFF82, 0x30C4,
    0xFF83, 0x30C6,
    0xFF84, 0x30C8,
    0xFF85, 0x30CA,
    0xFF86, 0x30CB,
    0xFF87, 0x30CC,
    0xFF88, 0x30CD,
    0xFF89, 0x30CE,
    0xFF8A, 0x30CF,
    0xFF8B, 0x30D2,
    0xFF8C, 0x30D5,
    0xFF8D, 0x30D8,
    0xFF8E, 0x30DB,
    0xFF8F, 0x30DE,
    0xFF90, 0x30DF,
    0xFF91, 0x30E0,
    0xFF92, 0x30E1,
    0xFF93, 0x30E2,
    0xFF94, 0x30E4,
    0xFF95, 0x30E6,
    0xFF96, 0x30E8,
    0xFF97, 0x30E9,
    0xFF98, 0x30EA,
    0xFF99, 0x30EB,
    0xFF9A, 0x30EC,
    0xFF9B, 0x30ED,
    0xFF9C, 0x30EF,
    0xFF9D, 0x30F3,
    0xFF9E, 0x309B,
    0xFF9F, 0x309C,
    0
};
ucs2_t Korean_Halfwidth_Fullwidth_Table[]=
{
    //halfwidth, fullwidth,
    //Korean char
    0xFFA0, 0x3164,
    0xFFA1, 0x3131,
    0xFFA2, 0x3132,
    0xFFA3, 0x3133,
    0xFFA4, 0x3134,
    0xFFA5, 0x3135,
    0xFFA6, 0x3136,
    0xFFA7, 0x3137,
    0xFFA8, 0x3138,
    0xFFA9, 0x3139,
    0xFFAA, 0x313A,
    0xFFAB, 0x313B,
    0xFFAC, 0x313C,
    0xFFAD, 0x313D,
    0xFFAE, 0x313E,
    0xFFAF, 0x313F,
    0xFFB0, 0x3140,
    0xFFB1, 0x3141,
    0xFFB2, 0x3142,
    0xFFB3, 0x3143,
    0xFFB4, 0x3144,
    0xFFB5, 0x3145,
    0xFFB6, 0x3146,
    0xFFB7, 0x3147,
    0xFFB8, 0x3148,
    0xFFB9, 0x3149,
    0xFFBA, 0x314A,
    0xFFBB, 0x314B,
    0xFFBC, 0x314C,
    0xFFBD, 0x314D,
    0xFFBE, 0x314E,
    0xFFC2, 0x314F,
    0xFFC3, 0x3150,
    0xFFC4, 0x3151,
    0xFFC5, 0x3152,
    0xFFC6, 0x3153,
    0xFFC7, 0x3154,
    0xFFCA, 0x3155,
    0xFFCB, 0x3156,
    0xFFCC, 0x3157,
    0xFFCD, 0x3158,
    0xFFCE, 0x3159,
    0xFFCF, 0x315A,
    0xFFD2, 0x315B,
    0xFFD3, 0x315C,
    0xFFD4, 0x315D,
    0xFFD5, 0x315E,
    0xFFD6, 0x315F,
    0xFFD7, 0x3160,
    0xFFDA, 0x3161,
    0xFFDB, 0x3162,
    0xFFDC, 0x3163,
    0
};
ucs2_t Other_Halfwidth_Fullwidth_Table[]=
{
    //halfwidth, fullwidth,
    //other1
    0x2985, 0xFF5F,
    0x2986, 0xFF60,
    0x00A2, 0xFFE0,
    0x00A3, 0xFFE1,
    0x00AC, 0xFFE2,
    0x00AF, 0xFFE3,
    0x00A6, 0xFFE4,
    0x00A5, 0xFFE5,
    0x20A9, 0xFFE6,
    //other2
    0xFFE8, 0x2502,
    0xFFE9, 0x2190,
    0xFFEA, 0x2191,
    0xFFEB, 0x2192,
    0xFFEC, 0x2193,
    0xFFED, 0x25A0,
    0xFFEE, 0x25CB,
    0
};

void InitHalfwidthTable(ucs2_t *Halfwidth_Table, ucs2_t *hftable)
{
    do
    {
        Halfwidth_Table[*hftable] = *(hftable+1);
        hftable+=2;
    }
    while(*hftable != 0);
}
void InitFullwidthTable(ucs2_t *Fullwidth_Table, ucs2_t *hftable)
{
    do
    {
        Fullwidth_Table[*(hftable+1)] = *hftable;
        hftable+=2;
    }
    while(*hftable != 0);
}

/// Build (once) the conversion table for the chosen character groups. 為選定的字元群組建立（一次）轉換表。
ucs2_t *GetHalfwidthTable(bool ascii, bool japanese, bool korean, bool other)
{
    static ucs2_t *Halfwidth_Table=nullptr; // halfwidth-char to fullwidth-char table

    if(Halfwidth_Table==nullptr)
    {
        Halfwidth_Table=new ucs2_t[65536];
    }
    memset(Halfwidth_Table, 0, sizeof(ucs2_t)*65536);

    if(ascii)    InitHalfwidthTable(Halfwidth_Table, ASCII_Halfwidth_Fullwidth_Table);
    if(japanese) InitHalfwidthTable(Halfwidth_Table, Japanese_Halfwidth_Fullwidth_Table);
    if(korean)   InitHalfwidthTable(Halfwidth_Table, Korean_Halfwidth_Fullwidth_Table);
    if(other)    InitHalfwidthTable(Halfwidth_Table, Other_Halfwidth_Fullwidth_Table);

    return Halfwidth_Table;
}

ucs2_t *GetFullwidthTable(bool ascii, bool japanese, bool korean, bool other)
{
    static ucs2_t *Fullwidth_Table=nullptr; // fullwidth-char to halfwidth-char table

    if(Fullwidth_Table==nullptr)
    {
        Fullwidth_Table=new ucs2_t[65536];
    }
    memset(Fullwidth_Table, 0, sizeof(ucs2_t)*65536);

    if(ascii)    InitFullwidthTable(Fullwidth_Table, ASCII_Halfwidth_Fullwidth_Table);
    if(japanese) InitFullwidthTable(Fullwidth_Table, Japanese_Halfwidth_Fullwidth_Table);
    if(korean)   InitFullwidthTable(Fullwidth_Table, Korean_Halfwidth_Fullwidth_Table);
    if(other)    InitFullwidthTable(Fullwidth_Table, Other_Halfwidth_Fullwidth_Table);

    return Fullwidth_Table;
}

inline ucs4_t tohalfwidth(ucs4_t uc, ucs2_t *full)
{
    if(uc<=0xFFFF)
    {
        ucs2_t hw=full[uc];
        if(hw!=0) return hw;
    }
    return uc;
}
inline ucs4_t tofullwidth(ucs4_t uc, ucs2_t *half)
{
    if(uc<=0xFFFF)
    {
        ucs2_t fw=half[uc];
        if(fw!=0) return fw;
    }
    return uc;
}

/// Convert full-width chars of the selection to half width (ASCII, Japanese kana, Korean, other).
/// 將選取範圍中的全形字元轉成半形（ASCII、日文假名、韓文、其他）。
void MadEdit::ToHalfWidth(bool ascii, bool japanese, bool korean, bool other)
{
    if(IsReadOnly() || !m_Selection)
        return;

    wxString text;
    GetSelText(text);
    bool modified=false;
    ucs2_t *full_table=GetFullwidthTable(ascii, japanese, korean, other);

    size_t i=0, count=text.Len();
    while(i<count)
    {
        ucs4_t c=text[i];
        ucs4_t nc=tohalfwidth(c, full_table);
        if(nc != c)
        {
            text.SetChar(i, nc);
            modified=true;
        }
        ++i;
    }

    if(modified)
    {
        vector<ucs4_t> ucs;
        TranslateText(text.c_str(), text.Len(), ucs, true);

        if(m_EditMode==emColumnMode)
        {
            int colcount = m_SelectionEnd->rowid - m_SelectionBegin->rowid + 1;
            InsertColumnString(&ucs[0], ucs.size(), colcount, false, true);
        }
        else
        {
            InsertString(&ucs[0], ucs.size(), false, false, true);
        }
    }
}

void MadEdit::ToFullWidth(bool ascii, bool japanese, bool korean, bool other)
{
    if(IsReadOnly() || !m_Selection)
        return;

    wxString text;
    GetSelText(text);
    bool modified=false;
    ucs2_t *half_table = GetHalfwidthTable(ascii, japanese, korean, other);

    size_t i=0, count=text.Len();
    while(i<count)
    {
        ucs4_t c=text[i];
        ucs4_t nc=tofullwidth(c, half_table);
        if(nc != c)
        {
            text.SetChar(i, nc);
            modified=true;
        }
        ++i;
    }

    if(modified)
    {
        vector<ucs4_t> ucs;
        TranslateText(text.c_str(), text.Len(), ucs, true);

        if(m_EditMode==emColumnMode)
        {
            int colcount = m_SelectionEnd->rowid - m_SelectionBegin->rowid + 1;
            InsertColumnString(&ucs[0], ucs.size(), colcount, false, true);
        }
        else
        {
            InsertString(&ucs[0], ucs.size(), false, false, true);
        }
    }
}


/// Tools > Word Count: bytes, words, chars, spaces, controls, full / ambiguous width, lines,
/// and the count per Unicode block.
/// 工具 > 字數統計：位元組、單字、字元、空白、控制字元、全形／寬度不定字元、行數，
/// 以及各 Unicode 區塊的字數。
void MadEdit::WordCount(bool selection, wxm::WordCountData& data)
{
    xm::UnicodeBlockSet& ublock_set = xm::UnicodeBlockSet::GetInstance();
    xm::UnicodeBlockCharCounter ublock_counter;

    MadLineIterator lit;
    wxFileOffset linepos, nowpos, endpos;
    if (selection && m_Selection)
    {
        data.lines=m_SelectionEnd->lineid - m_SelectionBegin->lineid +1;
        lit=m_SelectionBegin->iter;
        linepos=m_SelectionBegin->linepos;
        nowpos=m_SelectionBegin->pos;
        endpos=m_SelectionEnd->pos;
    }
    else
    {
        data.lines=(int)m_Lines->m_LineCount;
        lit=m_Lines->m_LineList.begin();
        linepos=0;
        nowpos=0;
        endpos=m_Lines->m_Size;
    }
    data.bytes = int(endpos - nowpos);

    // begin counting
    // 開始統計
    xm::UCQueue ucqueue;
    m_Lines->InitNextUChar(lit, linepos);
    int idx=0, count=0;
    boost::scoped_ptr<xm::WordCounter> word_counter(new xm::AccumulativeWordCounter(m_word_bi, 0x4000));

    while (nowpos < endpos)
    {
        if (++count >= 1024)
        {
            ucqueue.clear();
            count=0;
        }

        if (!m_Lines->NextUChar(ucqueue))
        {
            ++lit;
            m_Lines->InitNextUChar(lit, 0);
            m_Lines->NextUChar(ucqueue);
        }
        xm::CharUnit& cu=ucqueue.back();
        nowpos+=cu.nbytes();
        ucs4_t uc=cu.ucs4();

        idx = ublock_set.FindBlockIndex(uc);
        ublock_counter.Count(idx);
        (*word_counter) += (UChar32)uc;

        ++data.chars;
        if (u_iscntrl(uc))
            ++data.controls;
        else if (u_isspace(uc))
            ++data.spaces;

        if (xm::IsWideWidthEverywhere(uc))
            ++data.fullwidths;
        if (xm::IsAmbiguousWidth(uc))
            ++data.ambws;
    }
    data.words = word_counter->GetWordCountNoCtrlNoSP();

    for (idx=ublock_counter.BlockIndexBegin(); ublock_counter.IsValidBlock(idx); idx=ublock_counter.NextBlock())
    {
        int cnt = ublock_counter.GetBlockCharCount(idx);
        wxString block_begin = wxString::Format(wxT("U+%04X"), ublock_set.Begin(idx));
        wxString block_end = wxString::Format(wxT("U+%04X"), ublock_set.End(idx));
        data.detail.Add(wxString::Format(wxT("%10d    %8s - %8s: %s"), cnt,
            block_begin.c_str(), block_end.c_str(), wxGetTranslation(ublock_set.Description(idx))));
    }
    if (ublock_counter.GetInvalidBlockCharCount() > 0)
    {
        int cnt = ublock_counter.GetInvalidBlockCharCount();
        data.detail.Add(wxString::Format(wxT("%10d           ? -        ? %s"), cnt, _("Invalid Unicode Characters")));
    }
}


//==============================================================================
/// One line to sort, with its number part for numeric sorting. 一行待排序的資料，以及數值排序用的數字部分。
struct SortLineData
{
    static bool s_casesensitive;
    static bool s_numeric;
    static MadLines *s_lines;

    MadLineIterator lit;
    int lineid;
    vector<ucs4_t> ucdata;
    // for numeric sorting. int_begin=-1 indicates invalid number
    // 數值排序用；int_begin = -1 表示不是有效的數字
    int int_begin, int_len, frac_begin, frac_len;
    bool negative;

    SortLineData(const MadLineIterator& l, int id);
    bool Equal(const SortLineData *data);
};
bool SortLineData::s_casesensitive=false;
bool SortLineData::s_numeric=false;
MadLines *SortLineData::s_lines=nullptr;

SortLineData::SortLineData(const MadLineIterator& l, int id)
    : lit(l), lineid(id), ucdata(), int_begin(-1), frac_begin(-1), negative(false)
{
    enum { NUM_SIGN, NUM_INT, NUM_FRAC ,NUM_END};
    int numstep=NUM_SIGN;
    int num_idx=0;

    static xm::UCQueue ucq;
    ucq.clear();

    s_lines->InitNextUChar(lit, lit->m_RowIndices[0].m_Start);
    ucs4_t uc;
    while(s_lines->NextUChar(ucq)) // get line content
    {
        if( (uc=ucq.back().ucs4())==0x0D || uc==0x0A)
        {
            ucq.pop_back();
            break;
        }

        if(!s_casesensitive) // ignore case
        {
            uc = u_tolower(uc);
        }

        //save every character
        ucdata.push_back(uc);

        if(s_numeric && numstep!=NUM_END)
        {
            if(numstep==NUM_SIGN)
            {
                switch(uc)
                {
                case ' ':
                case '\t':
                    break;
                case '-':
                    negative=true;
                    ++numstep;
                    break;
                case '+':
                    ++numstep;
                    break;
                case '.':
                    numstep=NUM_FRAC;
                    break;
                default:
                    if(uc>='0' && uc<='9')
                    {
                        int_begin=num_idx;
                        int_len=1;
                        ++numstep;
                    }
                    else
                    {
                        numstep=NUM_END; // invalid number format
                    }
                    break;
                }
            }
            else if(numstep==NUM_INT)
            {
                switch(uc)
                {
                case '.':
                    ++numstep;
                    break;
                default:
                    if(uc>='0' && uc<='9')
                    {
                        if(int_begin==-1)
                        {
                            int_begin=num_idx;
                            int_len=1;
                        }
                        else
                        {
                            ++int_len;
                        }
                    }
                    else
                    {
                        numstep=NUM_END; // invalid number format
                    }
                    break;
                }
            }
            else //if(numstep==NUM_FRAC)
            {
                if(uc>='0' && uc<='9')
                {
                    if(int_begin==-1)
                    {
                        int_begin=0;
                        int_len=0;
                    }
                    if(frac_begin==-1)
                    {
                        frac_begin=num_idx;
                        frac_len=1;
                    }
                    else
                    {
                        ++frac_len;
                    }
                }
                else
                {
                    numstep=NUM_END; // invalid number format
                }
            }
            ++num_idx;
        }
    }

    if(s_numeric) //post processing
    {
        if(int_begin>=0 && int_len>0) // trim leading '0'
        {
            do
            {
                if(ucq[int_begin].ucs4()!='0')
                {
                    break;
                }
                ++int_begin;
            }
            while(--int_len > 0);
        }
        if(frac_begin>=0) // trim trailing '0'
        {
            do
            {
                if(ucq[frac_begin+frac_len-1].ucs4()!='0')
                {
                    break;
                }
            }
            while(--frac_len > 0);
            if(frac_len==0)
            {
                frac_begin=-1;
            }
        }
    }
}

bool SortLineData::Equal(const SortLineData *data)
{
    size_t count = ucdata.size();
    const vector<ucs4_t> &ucdata2 = data->ucdata;
    if(count != ucdata2.size()) return false;
    if(count == 0) return true;

    size_t i=0;
    do
    {
        if(ucdata[i] != ucdata2[i]) return false;
    }
    while(++i < count);
    return true;
}


// it's LessThan Comparable. For std::sort().
// 符合 LessThan Comparable，供 std::sort() 使用
struct SortLineComp
{
    static bool s_numeric;
    SortLineData *data;

    SortLineComp() :data(nullptr) {}
    SortLineComp(SortLineData *d) :data(d) {}

    bool operator<(const SortLineComp& it) const
    {
        if(s_numeric) // compare number
        {
            if(data->int_begin>=0)
            {
                if(it.data->int_begin < 0) return true;

                if(data->negative && !it.data->negative) return true;
                if(!data->negative && it.data->negative) return false;

                const SortLineData *data1, *data2;
                if(data->negative)
                {
                    data1 = it.data;
                    data2 = this->data;
                }
                else
                {
                    data1 = this->data;
                    data2 = it.data;
                }

                // compare integer
                // 比較整數部分
                if(data1->int_len < data2->int_len) return true;
                if(data1->int_len > data2->int_len) return false;

                //int_len == it.int_len
                const vector<ucs4_t> &it1ucdata = data1->ucdata;
                const vector<ucs4_t> &it2ucdata = data2->ucdata;
                if(data1->int_len > 0)
                {
                    const int it1beg=data1->int_begin;
                    const int it2beg=data2->int_begin;
                    int i=0;
                    do
                    {
                        const ucs4_t uc1 = it1ucdata[it1beg+i];
                        const ucs4_t uc2 = it2ucdata[it2beg+i];
                        if(uc1 < uc2) return true;
                        if(uc1 > uc2) return false;
                    }
                    while(++i < data1->int_len);
                }

                // compare fraction
                // 比較小數部分
                const int it1beg=data1->frac_begin;
                const int it2beg=data2->frac_begin;
                if(it2beg < 0) return false;
                if(it1beg < 0) return true;

                const int it1len=data1->frac_len;
                const int it2len=data2->frac_len;
                int i=0;
                do
                {
                    const ucs4_t uc1 = it1ucdata[it1beg+i];
                    const ucs4_t uc2 = it2ucdata[it2beg+i];
                    if(uc1 < uc2) return true;
                    if(uc1 > uc2) return false;
                    ++i;
                }
                while(i<it1len && i<it2len);

                if(it1len < it2len) return true;
            }
        }
        else // compare string
        {
            const vector<ucs4_t> &ucdata1 = data->ucdata;
            const vector<ucs4_t> &ucdata2 = it.data->ucdata;
            const size_t len1 = ucdata1.size();
            const size_t len2 = ucdata2.size();

            if(len1==0) return true;
            if(len2==0) return false;

            size_t i = 0;
            do
            {
                if(ucdata1[i] < ucdata2[i]) return true;
                if(ucdata1[i] > ucdata2[i]) return false;
                ++i;
            }
            while(i<len1 && i<len2);

            if(len1 < len2) return true;
        }
        return false;
    }
};
bool SortLineComp::s_numeric=false;

/// Sort lines (ascending / descending, case, numeric, remove duplicates); one Undo step.
/// 排序各行（遞增／遞減、大小寫、數值、移除重複）；一個復原步驟。
void MadEdit::SortLines(MadSortFlags flags, int beginline, int endline)
{
    if(IsReadOnly() || m_EditMode==emHexMode)
        return;

    int maxline=int(m_Lines->m_LineCount) - 1;
    MadLineIterator lit = m_Lines->m_LineList.end();
    --lit;
    if(lit->m_Size == 0) --maxline; // the last line is empty

    if(beginline<0) // sort all lines
    {
        beginline=0;
        endline=maxline;
    }
    else
    {
        if(beginline>maxline) beginline=maxline;
        if(endline>maxline) endline=maxline;
    }
    if(endline-beginline <= 0) return; // it's unneeded to sort

    bool oldModified = m_Modified;

    bool bDescending = (flags&sfDescending)!=0;
    bool bRemoveDup = (flags&sfRemoveDuplicate)!=0;
    SortLineData::s_casesensitive = (flags&sfCaseSensitive)!=0;
    SortLineData::s_numeric = (flags&sfNumericSort)!=0;
    SortLineComp::s_numeric = SortLineData::s_numeric;

    SortLineData::s_lines=m_Lines;

    std::list<SortLineData*> datalist;
    std::vector<SortLineComp> lines;

    wxFileOffset pos=0, delsize=0, lastNewLineSize;

    lit = m_Lines->m_LineList.begin();
    int i=0;
    while(i<beginline) // ignore preceding lines
    {
        pos += lit->m_Size;
        ++lit;
        ++i;
    }

    if(i==0) // ignore BOM
    {
        pos = lit->m_RowIndices[0].m_Start;
        delsize = -pos;
    }

    for(;;) // prepare for data & calc delsize
    {
        SortLineData *d = new SortLineData(lit, i);
        datalist.push_back(d);
        lines.push_back(SortLineComp(d));
        delsize += lit->m_Size;
        if(++i > endline)
        {
            lastNewLineSize = lit->m_NewLineSize;
            delsize -= lastNewLineSize; // ignore newline char of last line
            break;
        }

        ++lit;
    }

    // sort lines
    // 排序各行
    std::stable_sort(lines.begin(), lines.end());

    // put the sorted lines to MemData
    // 將排序後的各行放入 MemData
    MadBlock blk(m_Lines->m_MemData, m_Lines->m_MemData->m_Size, 0);

    vector<wxByte> buffervector;
    wxByte *buf=nullptr;

    std::vector<SortLineComp>::iterator slit = lines.begin();
    std::vector<SortLineComp>::iterator slitend = lines.end();
    std::vector<SortLineComp>::reverse_iterator slrit = lines.rbegin();
    //std::vector<SortLineComp>::reverse_iterator slritend = lines.rend();
    SortLineData *dupdata=nullptr;
    do
    {
        SortLineData *data=nullptr;
        if(bDescending)
        {
            data = (*slrit).data;
        }
        else
        {
            data = slit->data;
        }
        ++slrit;
        ++slit;

        if(bRemoveDup)
        {
            if(dupdata!=nullptr && dupdata->Equal(data))
            {
                dupdata = data;
                data = nullptr;
                if(slit == slitend)
                {
                    delsize += lastNewLineSize; // delete last newner char
                }
            }
            else
            {
                dupdata = data;
            }
        }

        if(data != nullptr)
        {
            lit = data->lit;
            wxFileOffset spos = lit->m_RowIndices[0].m_Start;
            size_t size= size_t(lit->m_Size - spos);

            if(slit == slitend) // ignore newline char of last line
            {
                size -= lit->m_NewLineSize;
            }

            if(size>0)
            {
                if(buffervector.size()<size)
                {
                    buffervector.resize(size);
                    buf=&buffervector[0];
                }
                lit->Get(spos, buf, size);
                m_Lines->m_MemData->Put(buf, size); // put line text (include newline char)
                blk.m_Size+=size;
            }

            if(lit->m_NewLineSize == 0 && slit != slitend) //append a newline char
                NewLineToBlock(blk);
        }

    }
    while(slit != slitend);

    // free all data in datalist
    // 釋放 datalist 中的所有資料
    std::list<SortLineData*>::iterator dit=datalist.begin();
    do
    {
        delete (*dit);
    }
    while(++dit != datalist.end());

    //
    MadOverwriteUndoData *oudata = new MadOverwriteUndoData();
    oudata->m_Pos = pos;
    oudata->m_DelSize = delsize;
    oudata->m_InsSize = blk.m_Size;
    oudata->m_InsData.push_back(blk);

    lit = DeleteInsertData( oudata->m_Pos,
                            oudata->m_DelSize, &oudata->m_DelData,
                            oudata->m_InsSize, &oudata->m_InsData);

    MadUndo *undo = m_UndoBuffer->Add();

    if(m_CaretPos.pos > m_Lines->m_Size) m_CaretPos.pos = m_Lines->m_Size;
    undo->m_CaretPosBefore=m_CaretPos.pos;
    undo->m_CaretPosAfter=m_CaretPos.pos;

    undo->m_Undos.push_back(oudata);

    bool sc= (oldModified==false);
    m_Modified = true;
    m_Selection = false;
    m_RepaintAll = true;
    Refresh(false);

    if(IsTextFile())
    {
        m_Lines->Reformat(lit, lit);

        //m_CaretPos.pos = undo->m_CaretPosAfter;
        UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);

        AppearCaret();
        UpdateScrollBarPos();

        if(m_EditMode == emHexMode)
        {
            if(!m_CaretAtHexArea)
            {
                UpdateTextAreaXPos();
                m_LastTextAreaXPos = m_TextAreaXPos;
            }
        }
    }
    else
    {
        //m_CaretPos.pos = undo->m_CaretPosAfter;
        m_CaretPos.linepos = m_CaretPos.pos;

        AppearCaret();
        UpdateScrollBarPos();

        if(!m_CaretAtHexArea)
        {
            UpdateTextAreaXPos();
            m_LastTextAreaXPos = m_TextAreaXPos;
        }
    }

    m_LastCaretXPos = m_CaretPos.xpos;

    DoSelectionChanged();
    if(sc) DoStatusChanged();
}

/// Insert a newline at every wrap point of the selection (or the file). 在選取範圍（或整個檔案）的每個自動換行處插入換行字元。
void MadEdit::ConvertWordWrapToNewLine()
{
    if(IsReadOnly() || GetEditMode()==emHexMode || m_Lines->m_LineCount==m_Lines->m_RowCount)
        return;

    wxFileOffset begpos = 0, endpos = GetFileSize();
    if(IsSelected())
    {
        begpos = m_SelectionBegin->pos;
        endpos = m_SelectionEnd->pos;
    }
    wxFileOffset pos = begpos;
    MadLineIterator lit;
    int rowid;
    GetLineByPos(lit, pos, rowid); // get first line we want to process

    vector<wxFileOffset> del_pos;
    do
    {
        if(lit->RowCount() > 1) // there are wrapped-lines
        {
            MadRowIndexIterator rit = lit->m_RowIndices.begin();
            ++rit;
            MadRowIndexIterator ritend = lit->m_RowIndices.end();
            --ritend;
            wxFileOffset p;
            while(rit!=ritend && (p=pos+rit->m_Start) <= endpos)
            {
                if(p >= begpos) del_pos.push_back(p);
                ++rit;
            }
        }
        pos += lit->m_Size;
        ++lit;
    }
    while(pos < endpos);

    if(del_pos.size()==0) return; // there is no wrapped-line

    MadBlock blk(m_Lines->m_MemData, -1, 0);
    NewLineToBlock(blk);

    vector<wxByte> newlinedata;
    newlinedata.resize(size_t(blk.m_Size));
    wxByte *buf = &newlinedata[0];
    blk.Get(0, buf, size_t(blk.m_Size));

    vector<wxByte*> ins_data;
    vector<wxFileOffset> ins_len;
    size_t count = del_pos.size();
    do
    {
        ins_data.push_back(buf);
        ins_len.push_back(blk.m_Size);
    }
    while(--count > 0);

    wxFileOffset size=del_pos.back() - del_pos.front();
    if((size <= 2*1024*1024) || (del_pos.size()>=40 && size<= 10*1024*1024))
    {
        OverwriteDataSingle(del_pos, del_pos, nullptr, &ins_data, ins_len);
    }
    else
    {
        OverwriteDataMultiple(del_pos, del_pos, nullptr, &ins_data, ins_len);
    }
}

/// Remove the newlines of the selection, joining its lines. 移除選取範圍中的換行字元，將各行合併。
void MadEdit::ConvertNewLineToWordWrap()
{
    if(IsReadOnly() || GetEditMode()==emHexMode || !IsSelected())
        return;

    wxFileOffset begpos = m_SelectionBegin->pos, endpos = m_SelectionEnd->pos;
    wxFileOffset pos = begpos, pos1;
    MadLineIterator lit, lit1;
    int rowid;
    GetLineByPos(lit, pos, rowid); // get first line we want to process

    lit1 = lit;
    if(++lit1 == m_Lines->m_LineList.end()) return;
    pos1 = pos+lit->m_Size;

    vector<wxFileOffset> del_bpos, del_epos;
    while(pos1 <= endpos && lit1 != m_Lines->m_LineList.end())
    {
        if(lit->m_Size!=lit->m_NewLineSize && lit1->m_Size!=lit1->m_NewLineSize)
        {
            del_bpos.push_back(pos1-lit->m_NewLineSize);
            del_epos.push_back(pos1);
        }

        //pos = pos1;
        pos1 += lit1->m_Size;
        ++lit;
        ++lit1;
    }

    if(del_bpos.size()==0) return;

    vector<wxByte*> ins_data;
    vector<wxFileOffset> ins_len;
    size_t count = del_bpos.size();
    do
    {
        ins_data.push_back(0);
        ins_len.push_back(0);
    }
    while(--count > 0);

    wxFileOffset size=del_epos.back() - del_bpos.front();
    if((size <= 2*1024*1024) || (del_bpos.size()>=40 && size<= 10*1024*1024))
    {
        OverwriteDataSingle(del_bpos, del_epos, nullptr, &ins_data, ins_len);
    }
    else
    {
        OverwriteDataMultiple(del_bpos, del_epos, nullptr, &ins_data, ins_len);
    }
}

/// Append the rows [firstrow, lastrow] of a line to @p newtext with newlines between them.
/// 將一行中 [firstrow, lastrow] 的各列附加到 @p newtext，列與列之間加上換行字元。
void MadEdit::AppendNewLine(vector<ucs4_t>& newtext, const MadLineIterator& lit, size_t firstrow, size_t lastrow, size_t subrowid)
{
    if(GetEditMode() == emColumnMode)
    {
        wxm::g_nl_default.ValueAppendTo(newtext);
    }
    else
    {
        if((firstrow != lastrow) && (subrowid+1 == lit->RowCount()))
            lit->m_nl->ValueAppendTo(newtext);
    }
}

// Convert the indentation (leading spaces and tabs) of the selected lines, or of all
// lines, to tabs of `spaces` columns; columns left over stay spaces (alignment).
// Lines with only blanks are not changed. Returns the number of changed lines, -1 if
// the text can't be changed. One undo step.
// 將選取行（或所有行）的縮排（行首的空白與 Tab）轉成每 `spaces` 欄一個 Tab；
// 剩下不足一個 Tab 的欄保持為空白（用於對齊）。只有空白的行不變。
// 傳回變更的行數；文字無法修改時傳回 -1。一個復原步驟。
int MadEdit::ConvertIndentSpacesToTabs(int spaces)
{
    if(IsReadOnly() || GetEditMode() == emHexMode || spaces < 1)
        return -1;

    int firstline = 0, lastline = INT_MAX;
    if(IsSelected())
        GetSelectionLineId(firstline, lastline);

    int caretline, caretsubrow;
    wxFileOffset caretcol;
    GetCaretPosition(caretline, caretsubrow, caretcol);

    wxString text;
    GetText(text, false);
    const size_t len = text.Len();
    const int tabw = m_TabColumns > 0 ? int(m_TabColumns) : 4;

    wxString out;
    out.reserve(len);
    int changed = 0;
    size_t i = 0;
    for(int line = 0; i < len; ++line)
    {
        // [i, eol) is the text of the line, [eol, next) its end of line
        size_t eol = i;
        while(eol < len && text[eol] != wxT('\n') && text[eol] != wxT('\r'))
            ++eol;
        size_t next = eol;
        if(next < len && text[next] == wxT('\r')) ++next;
        if(next < len && text[next] == wxT('\n') && (next == eol || text[eol] == wxT('\r'))) ++next;
        if(next == eol && eol < len) ++next;

        size_t j = i;
        int col = 0;
        while(j < eol && (text[j] == wxT(' ') || text[j] == wxT('\t')))
        {
            col = text[j] == wxT('\t') ? (col / tabw + 1) * tabw : col + 1;
            ++j;
        }

        if(line >= firstline && line <= lastline && j > i && j < eol)
        {
            wxString indent(wxT('\t'), col / spaces);
            indent.Append(wxT(' '), col % spaces);
            if(indent != text.Mid(i, j - i))
                ++changed;
            out += indent;
        }
        else
        {
            out += text.Mid(i, j - i);
        }
        out += text.Mid(j, next - j);
        i = next;
    }

    if(changed > 0)
    {
        SetText(out);
        GoToLine(caretline + 1);
    }
    return changed;
}

/// Replace runs of spaces that reach a tab stop by tabs (selection). 將選取範圍中延伸到定位點的連續空白取代為 Tab。
void MadEdit::ConvertSpaceToTab()
{
    if(IsReadOnly() || GetEditMode()==emHexMode || !IsSelected())
        return;

    vector < ucs4_t > newtext;
    bool modified = false;

    size_t firstrow = m_SelectionBegin->rowid;
    size_t subrowid = m_SelectionBegin->subrowid;
    MadLineIterator lit = m_SelectionBegin->iter;
    wxFileOffset pos = m_SelectionBegin->pos - m_SelectionBegin->linepos;

    const size_t lastrow = m_SelectionEnd->rowid;
    const int RowCount = int(lastrow - firstrow + 1);

    xm::UCQueue ucqueue;
    for(;;)
    {
        int rowwidth = lit->m_RowIndices[subrowid].m_Width;
        int nowxpos = 0;
        int xpos1, xpos2;

        if(GetEditMode() == emColumnMode)
        {
            xpos1 = m_SelLeftXPos;
            xpos2 = m_SelRightXPos;
        }
        else
        {
            if(RowCount == 1) // one row only
            {
                xpos1 = m_SelectionBegin->xpos;
                xpos2 = m_SelectionEnd->xpos;
            }
            else
            {
                if((int /*FIXME later*/)firstrow == m_SelectionBegin->rowid) // first row
                {
                    xpos1 = m_SelectionBegin->xpos;
                    xpos2 = rowwidth;
                }
                else if(firstrow == lastrow) // last line
                {
                    xpos1 = 0;
                    xpos2 = m_SelectionEnd->xpos;
                }
                else // middle line
                {
                    xpos1 = 0;
                    xpos2 = rowwidth;
                }
            }
        }

        if(xpos1 < rowwidth)
        {
            int space_count = 0;
            wxFileOffset rowpos = lit->m_RowIndices[subrowid].m_Start;
            wxFileOffset rowendpos = lit->m_RowIndices[subrowid + 1].m_Start;

            m_Lines->InitNextUChar(lit, rowpos);
            do
            {
                int uc = 0x0D;
                if(m_Lines->NextUChar(ucqueue))
                    uc = ucqueue.back().ucs4();

                if(uc == 0x0D || uc == 0x0A)    // EOL
                {
                    break;
                }

                int ucwidth = GetUCharTextFontWidth(uc, rowwidth, nowxpos);
                nowxpos += ucwidth;

                int uchw = ucwidth >> 1;
                if(xpos1 > uchw)
                {
                    rowpos += ucqueue.back().nbytes();
                    xpos1 -= ucwidth;
                    xpos2 -= ucwidth;
                }
                else
                {
                    xpos1 = 0;
                    if(xpos2 > uchw)
                    {
                        if(uc == 0x20)
                        {
                            ++space_count;
                            int w = nowxpos % (m_TabColumns * ucwidth);
                            if(w < ucwidth)
                            {
                                newtext.push_back(0x09);
                                modified = true;
                                space_count = 0;
                                nowxpos -= w;
                                ucwidth -= w;
                            }
                        }
                        else if(uc == 0x09)
                        {
                            newtext.push_back(0x09);
                            if(space_count > 0)
                            {
                                modified = true;
                                space_count = 0;
                            }
                        }
                        else
                        {
                            if(space_count > 0)
                            {
                                do
                                {
                                    newtext.push_back(0x20);
                                }
                                while(--space_count > 0);
                            }
                            newtext.push_back(uc);
                        }

                        xpos2 -= ucwidth;
                    }
                    else
                        xpos2 = 0;
                }

            }
            while(xpos2 > 0 && rowpos < rowendpos);

            if(space_count > 0)
            {
                do
                {
                    newtext.push_back(0x20);
                }
                while(--space_count > 0);
            }
        }

        AppendNewLine(newtext, lit, firstrow, lastrow, subrowid);

        if(firstrow == lastrow)
            break;

        ++firstrow;
        ucqueue.clear();

        // to next row, line
        if(++subrowid == lit->RowCount())
        {
            pos += lit->m_Size;
            ++lit;
            subrowid = 0;
        }
    }

    if(modified)
    {
        if(GetEditMode()==emColumnMode)
            InsertColumnString(&newtext[0], newtext.size(), RowCount, false, true);
        else
            InsertString(&newtext[0], newtext.size(), false, false, true);
    }
}

/// Replace tabs by spaces up to the next tab stop (selection). 將選取範圍中的 Tab 取代為到下一個定位點的空白。
void MadEdit::ConvertTabToSpace()
{
    if(IsReadOnly() || GetEditMode()==emHexMode || !IsSelected())
        return;

    vector < ucs4_t > newtext;
    bool modified = false;

    size_t firstrow = m_SelectionBegin->rowid;
    size_t subrowid = m_SelectionBegin->subrowid;
    MadLineIterator lit = m_SelectionBegin->iter;
    wxFileOffset pos = m_SelectionBegin->pos - m_SelectionBegin->linepos;

    const size_t lastrow = m_SelectionEnd->rowid;
    const int RowCount = int(lastrow - firstrow + 1);

    xm::UCQueue ucqueue;
    for(;;)
    {
        int rowwidth = lit->m_RowIndices[subrowid].m_Width;
        int nowxpos = 0;
        int xpos1, xpos2;

        if(GetEditMode() == emColumnMode)
        {
            xpos1 = m_SelLeftXPos;
            xpos2 = m_SelRightXPos;
        }
        else
        {
            if(RowCount == 1) // one row only
            {
                xpos1 = m_SelectionBegin->xpos;
                xpos2 = m_SelectionEnd->xpos;
            }
            else
            {
                if((int /*FIXME later*/)firstrow == m_SelectionBegin->rowid) // first row
                {
                    xpos1 = m_SelectionBegin->xpos;
                    xpos2 = rowwidth;
                }
                else if(firstrow == lastrow) // last line
                {
                    xpos1 = 0;
                    xpos2 = m_SelectionEnd->xpos;
                }
                else // middle line
                {
                    xpos1 = 0;
                    xpos2 = rowwidth;
                }
            }
        }

        if(xpos1 < rowwidth)
        {
            wxFileOffset rowpos = lit->m_RowIndices[subrowid].m_Start;
            wxFileOffset rowendpos = lit->m_RowIndices[subrowid + 1].m_Start;

            m_Lines->InitNextUChar(lit, rowpos);
            do
            {
                int uc = 0x0D;
                if(m_Lines->NextUChar(ucqueue))
                    uc = ucqueue.back().ucs4();

                if(uc == 0x0D || uc == 0x0A)    // EOL
                {
                    break;
                }

                int ucwidth = GetUCharTextFontWidth(uc, rowwidth, nowxpos);
                nowxpos += ucwidth;

                int uchw = ucwidth >> 1;
                if(xpos1 > uchw)
                {
                    rowpos += ucqueue.back().nbytes();
                    xpos1 -= ucwidth;
                    xpos2 -= ucwidth;
                }
                else
                {
                    xpos1 = 0;
                    if(xpos2 > uchw)
                    {
                        if(uc == 0x09)
                        {
                            int sw = GetSpaceCharFontWidth();
                            int space_count = ucwidth / sw;
                            if(space_count*sw < ucwidth) ++space_count;
                            ucwidth = space_count * sw;

                            do
                            {
                                newtext.push_back(0x20);
                            }
                            while(--space_count > 0);
                            modified = true;
                        }
                        else
                        {
                            newtext.push_back(uc);
                        }

                        xpos2 -= ucwidth;
                    }
                    else
                        xpos2 = 0;
                }
            }
            while(xpos2 > 0 && rowpos < rowendpos);
        }

        AppendNewLine(newtext, lit, firstrow, lastrow, subrowid);

        if(firstrow == lastrow)
            break;

        ++firstrow;
        ucqueue.clear();

        // to next row, line
        if(++subrowid == lit->RowCount())
        {
            pos += lit->m_Size;
            ++lit;
            subrowid = 0;
        }
    }

    if(modified)
    {
        if(GetEditMode()==emColumnMode)
            InsertColumnString(&newtext[0], newtext.size(), RowCount, false, true);
        else
            InsertString(&newtext[0], newtext.size(), false, false, true);
    }
}


//----------------------------------------------------------------------------
// multiple insertion points (Ctrl+click in text mode)
// 多重插入點（文字模式下 Ctrl+點擊）

/// Back to a single caret. 回到單一插入點。
void MadEdit::ClearExtraCarets()
{
    m_CtrlClickPending = false;
    if(m_ExtraCarets.empty())
        return;
    m_ExtraCarets.clear();
    m_RepaintAll = true;
    Refresh(false);
    DoSelectionChanged(); // status bar: caret count
}

/// See the declaration. 說明見宣告處。
void MadEdit::CtrlClickCaret(wxFileOffset oldpos)
{
    wxFileOffset newpos = m_CaretPos.pos;
    std::vector<wxFileOffset>::iterator it = std::find(m_ExtraCarets.begin(), m_ExtraCarets.end(), newpos);

    if(newpos == oldpos)
    {
        // Ctrl+click on the main caret: remove it, the last added caret becomes the main one
        // 在主插入點上 Ctrl+點擊：移除它，最後加入的插入點成為主插入點
        if(m_ExtraCarets.empty())
            return;
        wxFileOffset pos = m_ExtraCarets.back();
        m_ExtraCarets.pop_back();
        SetCaretPosition(pos);
    }
    else if(it != m_ExtraCarets.end())
    {
        // Ctrl+click on an extra caret: remove it, the main caret stays where it was
        // 在額外插入點上 Ctrl+點擊：移除它，主插入點留在原處
        m_ExtraCarets.erase(it);
        SetCaretPosition(oldpos);
    }
    else
    {
        m_ExtraCarets.push_back(oldpos); // the old main caret becomes an extra one
    }

    m_RepaintAll = true;
    Refresh(false);
    DoSelectionChanged();
}

void MadEdit::PaintExtraCarets(wxDC *dc)
{
    if(m_EditMode != emTextMode)
        return;

    dc->SetPen(*wxTRANSPARENT_PEN);
    dc->SetBrush(wxBrush(m_Syntax->nw_Color));

    const int left = CachedLineNumberAreaWidth();
    for(size_t i = 0; i < m_ExtraCarets.size(); ++i)
    {
        wxFileOffset pos = m_ExtraCarets[i];
        if(pos < 0 || pos > m_Lines->m_Size)
            continue;

        if(m_HasFolds) // don't unfold while painting
        {
            MadLineIterator flit;
            wxFileOffset fpos = pos;
            int frow;
            GetLineByPos(flit, fpos, frow);
            if(flit->m_FoldHidden)
                continue;
        }

        MadCaretPos cp;
        cp.pos = pos;
        cp.extraspaces = 0;
        xm::UCQueue ucq;
        vector<int> widths;
        int ucpos = 0;
        UpdateCaretByPos(cp, ucq, widths, ucpos);

        const int xpos = left + m_LeftMarginWidth + cp.xpos - m_DrawingXPos;
        const int ypos = (int)(cp.rowid - m_TopRow) * m_RowHeight + ((m_RowHeight - m_TextFontHeight) >> 1);
        if(xpos >= left && xpos < m_ClientWidth && ypos >= 0 && ypos < m_ClientHeight)
            dc->DrawRectangle(xpos, ypos, 2, m_TextFontHeight);
    }
}

std::vector<wxFileOffset> MadEdit::MultiCaretSortedCarets(size_t &mainidx)
{
    std::vector<wxFileOffset> carets;
    carets.push_back(m_CaretPos.pos);
    for(size_t i = 0; i < m_ExtraCarets.size(); ++i)
        if(m_ExtraCarets[i] >= 0 && m_ExtraCarets[i] <= m_Lines->m_Size)
            carets.push_back(m_ExtraCarets[i]);

    std::sort(carets.begin(), carets.end());
    carets.erase(std::unique(carets.begin(), carets.end()), carets.end());
    mainidx = std::lower_bound(carets.begin(), carets.end(), m_CaretPos.pos) - carets.begin();
    return carets;
}

// ops[i] belongs to carets[i] (ascending); the edits are made from the end of
// the file backwards, so that the positions of the carets before stay valid,
// and all of them are one undo step
// ops[i] 屬於 carets[i]（遞增排序）；編輯從檔案結尾往前進行，讓前面插入點的
// 位置保持有效，且全部算作一個復原步驟
void MadEdit::MultiCaretApply(const std::vector<wxFileOffset> &carets,
                              const std::vector<MultiCaretOp> &ops, size_t mainidx)
{
    bool any = false;
    for(size_t i = 0; i < ops.size(); ++i)
        if(ops[i].delsize > 0 || !ops[i].ins.empty())
            any = true;
    if(!any)
        return;

    bool oldModified = m_Modified;
    size_t n = carets.size();
    std::vector<wxFileOffset> base(n), delta(n);

    MadUndo *undo = m_UndoBuffer->Add();
    undo->m_CaretPosBefore = m_CaretPos.pos;

    m_MultiCaretEditing = true;
    for(size_t k = n; k-- > 0; )
    {
        const MultiCaretOp &op = ops[k];
        wxFileOffset inssize = 0;

        if(op.delsize > 0)
        {
            MadDeleteUndoData *dud = new MadDeleteUndoData;
            dud->m_Pos = op.pos;
            dud->m_Size = op.delsize;
            MadLineIterator lit = DeleteInsertData(dud->m_Pos, dud->m_Size, &dud->m_Data, 0, nullptr);
            undo->m_Undos.push_back(dud);
            m_Lines->Reformat(lit, lit);
        }
        if(!op.ins.empty())
        {
            MadBlock blk(m_Lines->m_MemData, -1, 0);
            UCStoBlock(&op.ins[0], op.ins.size(), blk);
            MadInsertUndoData *iud = new MadInsertUndoData;
            iud->m_Pos = op.pos;
            iud->m_Size = blk.m_Size;
            iud->m_Data.push_back(blk);
            MadLineIterator lit = DeleteInsertData(iud->m_Pos, 0, nullptr, iud->m_Size, &iud->m_Data);
            undo->m_Undos.push_back(iud);
            m_Lines->Reformat(lit, lit);
            inssize = blk.m_Size;
        }

        base[k] = op.pos + inssize;
        delta[k] = inssize - op.delsize;
    }
    m_MultiCaretEditing = false;

    // new caret positions: shifted by the edits before them
    // 新的插入點位置：依前面各次編輯造成的位移調整
    std::vector<wxFileOffset> newpos(n);
    wxFileOffset shift = 0;
    for(size_t k = 0; k < n; ++k)
    {
        newpos[k] = base[k] + shift;
        shift += delta[k];
    }

    wxFileOffset mainpos = newpos[mainidx];
    m_ExtraCarets.clear();
    for(size_t k = 0; k < n; ++k)
        if(newpos[k] != mainpos && std::find(m_ExtraCarets.begin(), m_ExtraCarets.end(), newpos[k]) == m_ExtraCarets.end())
            m_ExtraCarets.push_back(newpos[k]);

    undo->m_CaretPosAfter = mainpos;

    m_Modified = true;
    m_Selection = false;
    m_RepaintAll = true;

    m_CaretPos.pos = mainpos;
    UpdateCaretByPos(m_CaretPos, m_ActiveRowUChars, m_ActiveRowWidths, m_CaretRowUCharPos);
    AppearCaret();
    UpdateScrollBarPos();
    m_LastCaretXPos = m_CaretPos.xpos;
    Refresh(false);

    DoSelectionChanged();
    if(!oldModified)
        DoStatusChanged();
}

// texts: one text for all carets, or one per caret (ascending order)
// texts：所有插入點使用同一段文字，或每個插入點一段（依遞增順序）
void MadEdit::MultiCaretInsert(const std::vector< std::vector<ucs4_t> > &texts)
{
    size_t mainidx;
    std::vector<wxFileOffset> carets = MultiCaretSortedCarets(mainidx);
    std::vector<MultiCaretOp> ops(carets.size());
    for(size_t k = 0; k < carets.size(); ++k)
    {
        ops[k].pos = carets[k];
        ops[k].ins = (texts.size() == carets.size())? texts[k]: texts[0];
    }
    MultiCaretApply(carets, ops, mainidx);
}

/// Backspace / Delete at every caret (at a line start / end the lines are joined).
/// 在每個插入點執行 Backspace／Delete（在行首／行尾時會合併兩行）。
void MadEdit::MultiCaretDelete(bool backspace)
{
    size_t mainidx;
    std::vector<wxFileOffset> carets = MultiCaretSortedCarets(mainidx);
    std::vector<MultiCaretOp> ops(carets.size());

    for(size_t k = 0; k < carets.size(); ++k)
    {
        wxFileOffset pos = carets[k];
        ops[k].pos = pos;

        MadLineIterator lit;
        wxFileOffset linestart = pos;
        int rowid;
        GetLineByPos(lit, linestart, rowid);
        wxFileOffset linepos = pos - linestart;
        wxFileOffset textbeg = lit->m_RowIndices.front().m_Start; // after a BOM
        wxFileOffset textend = lit->m_Size - lit->m_NewLineSize;

        if(backspace)
        {
            if(linepos <= textbeg)
            {
                // at the beginning of a line: join it with the previous one
                // 位於行首：與前一行合併
                if(lit == m_Lines->m_LineList.begin())
                    continue;
                --lit;
                ops[k].delsize = lit->m_NewLineSize;
                ops[k].pos = pos - linepos - lit->m_NewLineSize;
            }
            else
            {
                xm::UCQueue ucq;
                m_Lines->InitNextUChar(lit, textbeg);
                wxFileOffset p = textbeg, last = 0;
                while(p < linepos && m_Lines->NextUChar(ucq))
                {
                    last = ucq.back().nbytes();
                    p += last;
                }
                ops[k].delsize = last;
                ops[k].pos = pos - last;
            }
        }
        else
        {
            if(linepos >= textend)
            {
                ops[k].delsize = lit->m_NewLineSize; // 0 at the end of the file
            }
            else
            {
                xm::UCQueue ucq;
                m_Lines->InitNextUChar(lit, linepos);
                if(m_Lines->NextUChar(ucq))
                    ops[k].delsize = ucq.back().nbytes();
            }
        }
    }

    MultiCaretApply(carets, ops, mainidx);
}

/// Typing, Backspace, Delete, Enter, Tab and Paste at all carets; other commands return false.
/// 在所有插入點執行輸入、Backspace、Delete、Enter、Tab 與貼上；其他命令傳回 false。
bool MadEdit::MultiCaretProcessCommand(MadEditCommand command)
{
    if(m_EditMode != emTextMode)
        return false;

    bool ischar = (command >= ecCharFirst && command <= ecCharLast);
    if(!ischar && command != ecBackSpace && command != ecDelete && command != ecReturn &&
       command != ecReturnNoIndent && command != ecTab && command != ecInsertTabChar && command != ecPaste)
        return false;

    if(IsReadOnly())
        return true;

    std::vector< std::vector<ucs4_t> > texts(1);

    if(ischar)
    {
        texts[0].push_back(ucs4_t(command));
        MultiCaretInsert(texts);
    }
    else if(command == ecBackSpace || command == ecDelete)
    {
        MultiCaretDelete(command == ecBackSpace);
    }
    else if(command == ecReturn || command == ecReturnNoIndent)
    {
        m_newline_for_insert->ValueAppendTo(texts[0]);
        if(texts[0].empty())
            texts[0].push_back(0x0A);
        MultiCaretInsert(texts);
    }
    else if(command == ecTab || command == ecInsertTabChar)
    {
        if(command == ecTab && m_InsertSpacesInsteadOfTab)
        {
            // spaces up to the next tab stop of each caret
            // 各插入點補空白到下一個定位點
            size_t mainidx;
            std::vector<wxFileOffset> carets = MultiCaretSortedCarets(mainidx);
            texts.assign(carets.size(), std::vector<ucs4_t>());
            int tabwidth = GetTabMaxCharFontWidth();
            int spacewidth = GetSpaceCharFontWidth();
            for(size_t k = 0; k < carets.size(); ++k)
            {
                MadCaretPos cp;
                cp.pos = carets[k];
                cp.extraspaces = 0;
                xm::UCQueue ucq;
                vector<int> widths;
                int ucpos = 0;
                UpdateCaretByPos(cp, ucq, widths, ucpos);
                int spaces = (spacewidth > 0)? (tabwidth - cp.xpos % tabwidth) / spacewidth: 0;
                if(spaces <= 0)
                    spaces = m_TabColumns;
                texts[k].assign(spaces, ucs4_t(0x20));
            }
            if(carets.size() == 1)
                texts.resize(1);
        }
        else
        {
            texts[0].push_back(ucs4_t(0x09));
        }
        MultiCaretInsert(texts);
    }
    else if(command == ecPaste)
    {
        std::vector<ucs4_t> ucs;
        GetTextFromClipboard(ucs);
        if(ucs.empty())
            return true;

        // as many lines as carets: one line for each caret, else the whole text at each
        // 剪貼簿行數與插入點數相同時，每個插入點各貼一行；否則每個插入點貼上全部文字
        std::vector< std::vector<ucs4_t> > lines(1);
        for(size_t i = 0; i < ucs.size(); ++i)
        {
            if(ucs[i] == 0x0D)
            {
                if(i + 1 < ucs.size() && ucs[i + 1] == 0x0A)
                    ++i;
                lines.push_back(std::vector<ucs4_t>());
            }
            else if(ucs[i] == 0x0A)
                lines.push_back(std::vector<ucs4_t>());
            else
                lines.back().push_back(ucs[i]);
        }
        if(lines.size() > 1 && lines.back().empty())
            lines.pop_back(); // text ending with a newline

        if(lines.size() > 1 && lines.size() == GetCaretCount())
        {
            // empty lines: nothing to insert at that caret
            // 空行：該插入點不插入任何內容
            for(size_t k = 0; k < lines.size(); ++k)
                if(lines[k].empty())
                    lines[k].push_back(0); // marker, removed below
            size_t mainidx;
            std::vector<wxFileOffset> carets = MultiCaretSortedCarets(mainidx);
            std::vector<MultiCaretOp> ops(carets.size());
            for(size_t k = 0; k < carets.size(); ++k)
            {
                ops[k].pos = carets[k];
                if(!(lines[k].size() == 1 && lines[k][0] == 0))
                    ops[k].ins = lines[k];
            }
            MultiCaretApply(carets, ops, mainidx);
        }
        else
        {
            texts[0] = ucs;
            MultiCaretInsert(texts);
        }
    }

    return true;
}

