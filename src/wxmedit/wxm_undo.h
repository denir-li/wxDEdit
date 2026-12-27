///////////////////////////////////////////////////////////////////////////////
// Name:        wxmedit/wxm_undo.h
// Description: Undo/Redo Buffer
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_undo.h
 * @brief Undo / redo history of the editor.
 *        編輯器的復原／重做紀錄。
 *
 * Every user action is one MadUndo, made of one or more MadUndoData steps.
 * A step keeps the deleted and inserted text as block lists (MadBlock), so
 * no text is copied: the blocks still point into the file or MadMemData.
 * 每個使用者動作是一個 MadUndo，由一或多個 MadUndoData 步驟組成。
 * 每個步驟以區塊清單（MadBlock）保存被刪除與被插入的文字，因此不必複製
 * 文字內容：這些區塊仍指向原始檔案或 MadMemData。
 */
#ifndef _WXM_UNDO_H_
#define _WXM_UNDO_H_

#include "../xm/cxx11.h"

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
#include <wx/wx.h>
#endif
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <vector>
#include <list>
using std::vector;
using std::list;

#include "wxm_lines.h"

/**
 * @brief One edit step at byte position m_Pos: some bytes deleted, some inserted.
 *        在位元組位置 m_Pos 的一個編輯步驟：刪除若干位元組、插入若干位元組。
 *
 * Undo deletes InsSize() bytes and inserts DelData(); redo does the opposite.
 * 復原時刪除 InsSize() 個位元組並插回 DelData()；重做則相反。
 */
struct MadUndoData
{
    wxFileOffset     m_Pos;

    virtual wxFileOffset DelSize() = 0;
    virtual wxFileOffset InsSize() = 0;
    virtual xm::BlockVector* DelData() = 0;
    virtual xm::BlockVector* InsData() = 0;
    virtual void SetInsBlock(const MadBlock& blk) = 0;
    virtual void SetDelSize(wxFileOffset size) = 0;
    virtual ~MadUndoData(){}
};

/// Insertion only. 只有插入。
struct MadInsertUndoData:MadUndoData
{
    wxFileOffset m_Size;
    xm::BlockVector m_Data;

    virtual wxFileOffset DelSize() override { return 0; }
    virtual wxFileOffset InsSize() override { return m_Size; }
    virtual xm::BlockVector* DelData() override { return nullptr; }
    virtual xm::BlockVector* InsData() override { return &m_Data; }
    virtual void SetDelSize(wxFileOffset size) override { wxASSERT(size == 0); }
    virtual void SetInsBlock(const MadBlock& blk) override
    {
        m_Size = blk.m_Size;
        m_Data.push_back(blk);
    }
};

/// Deletion only. 只有刪除。
struct MadDeleteUndoData:MadUndoData
{
    wxFileOffset m_Size;
    xm::BlockVector m_Data;

    virtual wxFileOffset DelSize() override { return m_Size; }
    virtual wxFileOffset InsSize() override { return 0; }
    virtual xm::BlockVector* DelData() override { return &m_Data; }
    virtual xm::BlockVector* InsData() override { return nullptr; }
    virtual void SetDelSize(wxFileOffset size) override { m_Size = size; }
    virtual void SetInsBlock(const MadBlock& blk) override { wxASSERT(blk.m_Size == 0); }
};

/// Deletion and insertion at the same position (overwrite mode, replace).
/// 在同一位置先刪除再插入（覆寫模式、取代）。
struct MadOverwriteUndoData:MadUndoData
{
    wxFileOffset m_DelSize, m_InsSize;
    xm::BlockVector m_DelData, m_InsData;

    virtual wxFileOffset DelSize() override { return m_DelSize; }
    virtual wxFileOffset InsSize() override { return m_InsSize; }
    virtual xm::BlockVector* DelData() override { return &m_DelData; }
    virtual xm::BlockVector* InsData() override { return &m_InsData; }
    virtual void SetDelSize(wxFileOffset size) override { m_DelSize = size; }
    virtual void SetInsBlock(const MadBlock& blk) override
    {
        m_InsSize = blk.m_Size;
        m_InsData.push_back(blk);
    }
};


typedef vector < MadUndoData * >::iterator MadUndoDataIterator;
typedef vector < MadUndoData * >::reverse_iterator MadUndoDataRvsIterator;


/**
 * @brief One undoable user action and the caret positions before and after it.
 *        一個可復原的使用者動作，以及動作前後的插入點位置。
 *
 * An entry with no steps only records a caret movement (used to return to
 * an earlier caret position with undo).
 * 沒有任何步驟的項目只記錄插入點的移動（讓復原時能回到先前的插入點位置）。
 */
struct MadUndo
{
    vector < MadUndoData* > m_Undos;
    wxFileOffset m_CaretPosBefore, m_CaretPosAfter;

    MadUndo() {}
    MadUndo(wxFileOffset caretPosBefore, wxFileOffset caretPosAfter)
        :m_CaretPosBefore(caretPosBefore), m_CaretPosAfter(caretPosAfter)
    {}

    ~MadUndo();
};

typedef list < MadUndo > MadUndoList;
typedef list < MadUndo >::iterator MadUndoIterator;

/**
 * @brief The undo list and the current position in it.
 *        復原清單以及目前在清單中的位置。
 *
 * Entries before m_CurrentUndo can be undone, entries from it on can be
 * redone. Adding a new entry removes all redo entries.
 * m_CurrentUndo 之前的項目可以復原，從它開始的項目可以重做。
 * 加入新項目時會清除所有可重做的項目。
 *
 * @p noCaretMovement: skip entries that only moved the caret.
 * @p noCaretMovement：略過只移動插入點的項目。
 */
class MadUndoBuffer
{
private:
    friend class MadLines;

    MadUndoList m_UndoList;
    MadUndoIterator m_CurrentUndo;   // iterator of list is constant, even if add/del new element

    void ClearTillEnd();       // clear current undo till end

public:
    MadUndoBuffer();
    ~MadUndoBuffer();

    void Clear();      // clear all

    /// Add an empty entry at the end (clears the redo entries). 在最後加入空項目（清除可重做的項目）。
    MadUndo *Add();
    /// Insert a caret-movement-only entry before the current position. 在目前位置之前插入只記錄插入點移動的項目。
    void Add(wxFileOffset caretPosBefore, wxFileOffset caretPosAfter);

    /// Last entry with edits, used to remember the save point. 最後一個含有編輯內容的項目，用來記錄存檔點。
    MadUndo *GetPrevUndo();      // just for savepoint

    /// Move back one entry and return it (nullptr if none). 往回移動一個項目並傳回它（沒有時傳回 nullptr）。
    MadUndo *Undo(bool noCaretMovement);
    /// Return the current entry and move forward. 傳回目前的項目並往前移動。
    MadUndo *Redo(bool noCaretMovement);

    bool CanUndo(bool noCaretMovement);
    bool CanRedo(bool noCaretMovement);

};

#endif

