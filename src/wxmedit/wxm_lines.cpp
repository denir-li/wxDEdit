///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4 expandtab
// Name:        wxmedit/wxm_lines.cpp
// Description: The Text/Data Buffer of wxMEdit
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_lines.cpp
 * @brief Implementation of the text buffer: file and memory storage,
 *        decoding, line reformatting (word wrap, syntax state, folding),
 *        loading and saving.
 *        文字緩衝區的實作：檔案與記憶體儲存、解碼、行的重新排版
 *        （自動換行、語法狀態、摺疊），以及載入與儲存。
 */
#include "wxm_lines.h"
#include "../xm/cxx11.h"
#include "../xm/encoding/encoding.h"
#include "../xm/encdet.h"
#include "../wxm/def.h"
#include "../xm/mad_encdet.h"
#include "../wxm/utils.h"
#include "wxm_syntax.h"
#include "wxmedit.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/filename.h>
#include <algorithm>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <boost/scoped_ptr.hpp>

#include <algorithm>

#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif

namespace wxm
{
	const wxString NewLineChar::MACDescription(_("CR/0D (Classic Mac OS)"));
	const wxString NewLineChar::UNIXDescription(_("LF/0A (UNIX/macOS)"));
	const wxString NewLineChar::DOSDescription(_("CRLF/0D0A (Windows/DOS)"));
	const wxString NewLineChar::NoneDescription(_("No EOL"));

	const ucs4string NewLineChar::MACValue(1, ucs4_t(0x0D));
	const ucs4string NewLineChar::UNIXValue(1, ucs4_t(0x0A));
	const ucs4string NewLineChar::DOSValue = MACValue + UNIXValue;
	const ucs4string NewLineChar::NoneValue;

	const NewLineDefault g_nl_default;
	const NewLineDOS     g_nl_dos;
	const NewLineUNIX    g_nl_unix;
	const NewLineMAC     g_nl_mac;
	const NewLineNone    g_nl_none;

	std::vector<wxPoint>& NewLineDOS::PatternPoints(MadEdit* edit) const
	{
		return edit->m_crlf_points;
	}

	std::vector<wxPoint>& NewLineUNIX::PatternPoints(MadEdit* edit) const
	{
		return edit->m_lf_points;
	}

	std::vector<wxPoint>& NewLineMAC::PatternPoints(MadEdit* edit) const
	{
		return edit->m_cr_points;
	}

	std::vector<wxPoint>& NewLineNone::PatternPoints(MadEdit* edit) const
	{
		return edit->m_eof_points;
	}
} // namespace wxm

// Size of the MadMemData / MadFileData buffers (BUFFER_BITS = log2 of it).
// MadMemData／MadFileData 緩衝區的大小（BUFFER_BITS 為其以 2 為底的對數）。
const int BUFFER_SIZE = 1024 * 256;     // 256KB
const int BUFFER_BITS = 18;
const int BUFFER_MASK = BUFFER_SIZE - 1;
const wxFileOffset BUFFER_BASE_MASK = wxFileOffset(-1) - BUFFER_MASK;

#define NEXTUCHAR_BUFFER_SIZE (1024 * 10)

//===========================================================================
// MadFileNameIsUTF8, MadDirExists, MadConvFileName_WC2MB_UseLibc
// for Testing/Converting of FileName Encoding under Linux
//===========================================================================

bool g_WC2MB_2_utf8=true;
bool g_MB2WC_is_utf8=false;
bool g_MB2WC_check_dir_filename=false;//check dir, filename separately

// return 0: filename not found, 1:yes, -1:no
/// On Linux, test whether a file name exists as UTF-8 (1) or in the libc locale (-1).
/// 在 Linux 上測試檔名是以 UTF-8（1）還是以 libc 語系編碼（-1）存在。
int MadFileNameIsUTF8(const wxString& filename)
{
    g_WC2MB_2_utf8=false;
    wxLogNull nolog;
    if(wxFileModificationTime(filename)!=0)
    {
        return -1;//libc or under win32
    }

#ifndef __WXMSW__
    // retry by using utf8 filename
    g_WC2MB_2_utf8=true;
    if(wxFileModificationTime(filename)!=0)
    {
        return 1;//utf8
    }
#endif

    return 0;//not found
}

// return 0: name is not a dir or not found, 1:yes(utf8), -1:yes(libc)
int MadDirExists(const wxString& name)
{
#ifdef __WXMSW__
    if(wxDirExists(name))
        return -1;
#else
    int test=MadFileNameIsUTF8(name);

    g_WC2MB_2_utf8 = (test>0);

    if(test==0)
    {
        if(wxDirExists(name))
            return -1;

        return 0;
    }

    if(wxDirExists(name))
        return test;
#endif

    return 0;
}

#ifndef __WXMSW__
size_t MadConvFileName::MB2WC(wchar_t *outputBuf, const char *psz, size_t outputSize) const
{
    size_t len=strlen(psz);

    if(g_MB2WC_check_dir_filename==false)
    {
        g_MB2WC_is_utf8=xm::IsUTF8((ubyte *)psz, int(len));

        if(g_MB2WC_is_utf8)
        {
            return wxConvUTF8.MB2WC(outputBuf, psz, outputSize);
        }

        return wxConvLibc.MB2WC(outputBuf, psz, outputSize);
    }

    //check dir, filename separately
    size_t dirlen=0, fnlen=0;
    if(len>0)
    {
        for(int i=int(len-1);i>=0;i--, fnlen++)
        {
            if(psz[i]=='/')
                break;
        }
        dirlen=len-fnlen;
    }

    size_t dirret=0;
    if(dirlen!=0)
    {
        vector<char> cbuf;
        cbuf.resize(dirlen+1);
        char *pbuf = (char *) &cbuf[0];
        memcpy(pbuf, psz, dirlen);
        cbuf[dirlen]=0;

        bool is_utf8=xm::IsUTF8((ubyte *)pbuf, int(dirlen));
        if(is_utf8)
        {
            dirret=wxConvUTF8.MB2WC(outputBuf, pbuf, outputSize);
        }
        else
        {
            dirret=wxConvLibc.MB2WC(outputBuf, pbuf, outputSize);
        }
    }

    if(dirret==size_t(-1))
        return size_t(-1);

    size_t fnret=0;
    if(fnlen!=0)
    {
        bool is_utf8=xm::IsUTF8((ubyte *)psz+dirlen, int(fnlen));
        wchar_t *obuf=outputBuf;
        if(outputBuf!=nullptr)
            obuf+=dirret;

        if(is_utf8)
        {
            fnret=wxConvUTF8.MB2WC(obuf, psz+dirlen, outputSize-dirret);
        }
        else
        {
            fnret=wxConvLibc.MB2WC(obuf, psz+dirlen, outputSize-dirret);
        }
    }

    if(fnret==size_t(-1))
        return size_t(-1);

    return dirret+fnret;
}

size_t MadConvFileName::WC2MB(char *outputBuf, const wchar_t *psz, size_t outputSize) const
{
    if(g_WC2MB_2_utf8)
        return wxConvUTF8.WC2MB(outputBuf, psz, outputSize);

    return wxConvLibc.WC2MB(outputBuf, psz, outputSize);
}
#endif

//===========================================================================
// MadMemData
//===========================================================================

MadMemData::MadMemData()
{
    m_Size = 0;
}

MadMemData::~MadMemData()
{
    size_t i, count;
    for(i = 0, count = m_Buffers.size(); i < count; ++i)
    {
        delete []m_Buffers[i];
    }
    m_Buffers.clear();
}

/// Byte at @p pos: buffer pos>>18, offset pos&0x3FFFF. 位於 @p pos 的位元組：緩衝區 pos>>18、位移 pos&0x3FFFF。
wxByte MadMemData::Get(const wxFileOffset &pos)
{
    wxASSERT((pos >= 0) && (pos < m_Size));

    int buf = int(pos >> BUFFER_BITS);    //pos / BUFFER_SIZE;
    int idx = int(pos & BUFFER_MASK);    //pos % BUFFER_SIZE;

    return m_Buffers[buf][idx];
}

void MadMemData::Get(const wxFileOffset &pos, wxByte *buffer, size_t size)
{
    wxASSERT((pos >= 0) && (size > 0) && ((wxFileOffset)(pos + size) <= m_Size));

    int buf = int(pos >> BUFFER_BITS);    //pos / BUFFER_SIZE;
    int idx = int(pos & BUFFER_MASK);    //pos % BUFFER_SIZE;

    size_t buf_size = BUFFER_SIZE - idx;

    while(true)
    {
        if(buf_size > size) buf_size = size;

        /***
        if(buf_size <= sizeof(int)*40) buggy!!!
        {
            int *src=(int*)buffer;
            int *des=(int*)(m_Buffers[buf] + idx);
            size_t s=buf_size;

            if(s >= sizeof(int)*20)     //max:40
            {
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                s-=sizeof(int)*20;
            }
            if(s >= sizeof(int)*10)     //max:20
            {
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                s-=sizeof(int)*10;
            }
            if(s >= sizeof(int)*10)     //max:10
            {
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                *src++ = *des++; *src++ = *des++;
                s-=sizeof(int)*10;
            }
            if(s >= sizeof(int)*5)      //max:9
            {
                *src++ = *des++;
                *src++ = *des++;
                *src++ = *des++;
                *src++ = *des++;
                *src++ = *des++;
                s-=sizeof(int)*5;
            }
            if(s >= sizeof(int))        //max:4
            {
                *src++ = *des++;
                s-=sizeof(int);
                if(s >= sizeof(int))        //max:3
                {
                    *src++ = *des++;
                    s-=sizeof(int);
                    if(s >= sizeof(int))        //max:2
                    {
                        *src++ = *des++;
                        s-=sizeof(int);
                        if(s >= sizeof(int))        //max:1
                        {
                            *src++ = *des++;
                            s-=sizeof(int);
                        }
                    }
                }
            }
            if(s)       //max:3byte
            {
                buffer=(wxByte*)src;
                wxByte *bdes=(wxByte*)des;

                *buffer++=*bdes++;
                s--;
                if(s)   //max:2b
                {
                    *buffer++=*bdes++;
                    s--;
                    if(s)   //max:1byte
                    {
                        *buffer=*bdes;
                        s--;            //over
                    }
                }
            }

            wxASSERT(s==0);
        }
        else
            ***/
        {
            memcpy(buffer, m_Buffers[buf] + idx, buf_size);
        }

        if((size -= buf_size) ==0) break;

        ++buf;
        idx = 0;
        buffer += buf_size;
        buf_size = BUFFER_SIZE;
    }
}

/// Append data; @return its position. 附加資料；傳回其位置。
wxFileOffset MadMemData::Put(wxByte * buffer, size_t size)
{
    wxASSERT(size > 0);

    size_t buf = size_t(m_Size >> BUFFER_BITS);        //m_Size / BUFFER_SIZE;
    int idx = int(m_Size & BUFFER_MASK);            //m_Size % BUFFER_SIZE;
    size_t buf_size = BUFFER_SIZE - idx;
    wxByte *tmp = idx!=0 ? m_Buffers[buf] : 0;

    wxFileOffset pos = m_Size;
    m_Size += size;
    do
    {
        if(idx == 0)
        {
            if(buf < m_Buffers.size())
            {
                tmp = m_Buffers[buf];
            }
            else
            {
                tmp = new wxByte[BUFFER_SIZE];
                m_Buffers.push_back(tmp);                // add a new buffer
            }
            buf_size = BUFFER_SIZE;
        }

        if(size < buf_size) buf_size = size;

        memcpy(tmp + idx, buffer, buf_size);
        buffer += buf_size;
        size -= buf_size;
        idx = 0;
        ++buf;
    }
    while(size > 0);

    return pos;
}


//===========================================================================
// MadFileData
//===========================================================================

/// Open the file and read its first 256 KB. A missing file gives size 0.
/// 開啟檔案並讀入前 256 KB；檔案不存在時大小為 0。
MadFileData::MadFileData(const wxString &name)
{
    m_Name = name;
    m_Size = 0;
    m_OpenSuccess = true;
    m_ReadOnly = false;
    m_Buffer1 = nullptr;
    m_Buffer2 = nullptr;

    int utf8test=MadFileNameIsUTF8(name);

    if(utf8test==0)// this file/dir is not exist
    {
        return;
    }

    MadConvFileName_WC2MB_UseLibc uselibc(utf8test<0);

    if(wxDirExists(name))// test this name is a dir or not
    {
        m_OpenSuccess = false;
        return;
    }

    if(OpenFile())
    {
        m_Size = m_File.SeekEnd();    // get size
        m_File.Seek(0);                // move to begin

        m_Buffer1 = new wxByte[BUFFER_SIZE];
        m_Buf1Pos = 0;
        m_Buffer2 = new wxByte[BUFFER_SIZE];
        m_Buf2Pos = -1;

        // read first data-block to buffer1
        size_t size = BUFFER_SIZE;
        if(BUFFER_SIZE > m_Size) size = size_t(m_Size);
        m_File.Read(m_Buffer1, size);
    }
}

MadFileData::~MadFileData()
{
    if(m_File.IsOpened())   m_File.Close();
    if(m_Buffer1)       delete []m_Buffer1;
    if(m_Buffer2)       delete []m_Buffer2;
}

/// Read through the two caches; the older cache is replaced on a miss.
/// 透過兩個快取讀取；未命中時取代較舊的快取。
wxByte MadFileData::Get(const wxFileOffset &pos)
{
    wxASSERT((pos >= 0) && (pos < m_Size));

    wxFileOffset idx;
    if(m_Buf1Pos>=0)
    {
        idx = pos - m_Buf1Pos;
        if(idx >= 0 && idx < BUFFER_SIZE)       // wanted byte in buffer1
        {
            return m_Buffer1[(size_t)idx];
        }
    }

    if(m_Buf2Pos>=0)
    {
        idx = pos - m_Buf2Pos;
        if(idx >= 0 && idx < BUFFER_SIZE)       // wanted byte in buffer2
        {
            return m_Buffer2[(size_t)idx];
        }
    }

    if(m_Buf1Pos>=0)
    {
        // swap buffer1 buffer2
        wxByte *tmp=m_Buffer2;
        m_Buffer2=m_Buffer1;
        m_Buffer1=tmp;

        m_Buf2Pos=m_Buf1Pos;
    }

    // read data-block to buffer1
    m_Buf1Pos = pos & BUFFER_BASE_MASK; //(pos >> BUFFER_BITS) << BUFFER_BITS;    //(pos / BUFFER_SIZE) * BUFFER_SIZE;
    m_File.Seek(m_Buf1Pos);

    wxFileOffset size = m_Size - m_Buf1Pos;
    if(size > BUFFER_SIZE)    size = BUFFER_SIZE;

    m_File.Read(m_Buffer1, size_t(size));

    idx = pos - m_Buf1Pos;
    return m_Buffer1[(size_t)idx];
}

void MadFileData::Get(const wxFileOffset &pos, wxByte * buffer, size_t size)
{
    wxASSERT((pos >= 0) && (size > 0) && ((wxFileOffset)(pos + size) <= m_Size));

    wxFileOffset idx;
    if(m_Buf1Pos>=0)
    {
        idx = pos - m_Buf1Pos;
        if(idx >= 0 && wxFileOffset(idx+size)<=BUFFER_SIZE )        // wanted bytes in buffer1
        {
            memcpy(buffer, m_Buffer1+idx, size);
            return;
        }
    }

    if(m_Buf2Pos>=0)
    {
        idx = pos - m_Buf2Pos;
        if(idx >= 0 && wxFileOffset(idx+size)<=BUFFER_SIZE )    // wanted bytes in buffer2
        {
            memcpy(buffer, m_Buffer2+idx, size);
            return;
        }
    }

    idx = pos & BUFFER_BASE_MASK; //(pos >> BUFFER_BITS) << BUFFER_BITS;        //(pos / BUFFER_SIZE) * BUFFER_SIZE;
    if(wxFileOffset(pos+size) <= idx+BUFFER_SIZE)   // wanted bytes in one block
    {
        if(m_Buf1Pos>=0)
        {
            // swap buffer1 buffer2
            wxByte *tmp=m_Buffer2;
            m_Buffer2=m_Buffer1;
            m_Buffer1=tmp;

            m_Buf2Pos=m_Buf1Pos;
        }

        // read data-block to buffer1
        m_Buf1Pos = idx;
        m_File.Seek(m_Buf1Pos);

        wxFileOffset bufsize = m_Size - m_Buf1Pos;
        if(bufsize > BUFFER_SIZE)    bufsize = BUFFER_SIZE;

        m_File.Read(m_Buffer1, size_t(bufsize));

        idx = pos - m_Buf1Pos;
        memcpy(buffer, m_Buffer1+idx, size);
        return;
    }

    // wanted bytes cross more than one block
    m_File.Seek(pos);
    m_File.Read(buffer, size);
}

/// Write at m_SavePos (used while saving) and invalidate the caches.
/// 在 m_SavePos 寫入（儲存時使用），並使快取失效。
wxFileOffset MadFileData::Put(wxByte *buffer, size_t size)
{
    wxFileOffset pos=m_SavePos;

    m_File.Seek(m_SavePos);
    m_File.Write(buffer, size);
    m_SavePos+=size;

    if(m_Size < m_SavePos)
    {
        m_Size = m_SavePos;
    }

    m_Buf1Pos=m_Buf2Pos=-1;

    return pos;
}

bool MadFileData::OpenFile()
{
    wxLogNull nolog;// disable error message of file.Open()

    m_ReadOnly = false;
    m_OpenSuccess = m_File.Open(m_Name.c_str(), wxFile::read_write);    // read&write
    if(m_OpenSuccess == false)
    {
        m_OpenSuccess = m_File.Open(m_Name.c_str(), wxFile::read);    // read only
        if(m_OpenSuccess == false)
        {
            return false;
        }

        m_ReadOnly = true;
    }

    return true;
}

/// Rename the file and reopen it. 重新命名檔案並重新開啟。
bool MadFileData::Rename(const wxString &name)
{
    //wxASSERT(handle_ != INVALID_HANDLE_VALUE);

    m_File.Close();

    MadConvFileName_WC2MB_UseLibc uselibc(MadFileNameIsUTF8(m_Name)<0);

    if(wxRenameFile(m_Name, name))
    {
        m_Name = name;
        OpenFile();
        return true;
    }

    // can't rename the file, reopen the file
    OpenFile();
    return false;
}


//===========================================================================
// MadLine
//===========================================================================

void MadLine::Reset(void)
{
    m_FoldNet = m_FoldMin = 0;
    m_FoldIndent = -1;
    m_FoldCNet = m_FoldCMin = 0;
    m_FoldHidden = m_Folded = false;
    m_FoldCount = 0;
    m_Blocks.clear();
    m_RowIndices.clear();
    m_BracePairIndices.clear();
}

void MadLine::Empty(void)
{
    m_FoldNet = m_FoldMin = 0;
    m_FoldIndent = -1;
    m_FoldCNet = m_FoldCMin = 0;
    m_FoldHidden = m_Folded = false;
    m_FoldCount = 0;
    m_Size = 0;
    m_NewLineSize = 0;
    m_nl = &wxm::g_nl_none;
    m_Blocks.resize(1);
    m_Blocks[0].Reset();
    m_RowIndices.resize(2);
    m_RowIndices[0].Reset();
    m_RowIndices[1].Reset();
    m_BracePairIndices.clear();
}

/// Check the last code unit of the line in the given encoding. 以指定編碼檢查該行最後一個字元。
ucs4_t MadLine::LastUCharIsNewLine(xm::Encoding *encoding)
{
    if(m_Size == 0)
        return 0;

    xm::BlockIterator bit = m_Blocks.end();
    --bit;

    xm::BackwardBlockDumper dumper(bit);

    return encoding->PeekUChar32_Newline(dumper, size_t(m_Size));
}

bool MadLine::FirstUCharIs0x0A(xm::Encoding *encoding)
{
    if(m_Size == 0) return false;

    xm::BlockIterator bit = m_Blocks.begin();

    xm::ForwardBlockDumper dumper(bit);

    return encoding->IsUChar32_LineFeed(dumper, size_t(m_Size));
}


//===========================================================================
// MadLines
//===========================================================================

MadLines::MadLines(MadEdit *madedit)
    : m_manual(false), m_line_bi_status(U_ZERO_ERROR)
{
    m_MadEdit = madedit;
    m_Syntax = madedit->m_Syntax;
    SetEncoding(madedit->m_Encoding);

    // reserve one empty line
    Empty(false);

    //m_Name="";
    m_ReadOnly = false;
    m_MaxLineWidth = 0;

    m_FileData = nullptr;
    m_TmpFileData = nullptr;

    m_MemData = new MadMemData();

    m_WriteBuffer=nullptr;

    m_NextUChar_Buffer = new wxByte[NEXTUCHAR_BUFFER_SIZE+10];
    m_NextUChar_BufferLoadNew=true;
    m_NextUChar_BufferStart=0;
    m_NextUChar_BufferSize=0;

    m_line_bi.reset(BreakIterator::createLineInstance(Locale::getDefault(), m_line_bi_status));
}

MadLines::~MadLines(void)
{
    // clear all lines
    Empty(true);

    if(m_FileData)
        delete m_FileData;

    if(m_TmpFileData)
    {
        wxString tmpfile = m_TmpFileData->m_Name;
        delete m_TmpFileData;
        wxRemoveFile(tmpfile);
    }

    if(m_MemData)
        delete m_MemData;

    delete []m_NextUChar_Buffer;
}


/// Remove all lines but one empty line. 移除所有行，只留下一個空行。
void MadLines::Empty(bool freeAll)
{
    m_Size = 0;
    m_LineCount = 0;
    m_RowCount = 0;

    MadLineIterator iter, end;
    iter = m_LineList.begin();
    end = m_LineList.end();

    if(!freeAll)
    {
        if(m_LineList.empty())
        {
            iter = m_LineList.insert(end, MadLine());
        }

        // reserve one empty line
        iter->Empty();
        // to second line
        ++iter;

        ++m_LineCount;
        ++m_RowCount;
    }

    if(iter != end)
        do
        {
            iter->m_Blocks.clear();
            iter->m_RowIndices.clear();
            iter = m_LineList.erase(iter);
        }
        while(iter != end);

}

void MadLines::Clear(bool freeAll)
{
    Empty(freeAll);

    m_Name = wxT("");
    m_ReadOnly = false;
    m_MaxLineWidth = 0;

    if(m_FileData)
    {
        delete m_FileData;
        m_FileData = nullptr;
    }

    if(m_TmpFileData)
    {
        wxString tmpfile = m_TmpFileData->m_Name;
        delete m_TmpFileData;
        wxRemoveFile(tmpfile);
        m_TmpFileData = nullptr;
    }

    m_MemData->Reset();
}

void MadLines::SetEncoding(xm::Encoding *encoding)
{
    m_Encoding=encoding;
}

/// Fill the NextUChar buffer from the current line's blocks. 從目前行的區塊填滿 NextUChar 緩衝區。
void MadLines::LoadNewBuffer()
{
    if(m_NextUChar_BufferSize!=0) // move rest data to begin of buffer
    {
        if(m_NextUChar_BufferSize<=sizeof(int))
        {
            int tmp=*((int*)(m_NextUChar_Buffer+m_NextUChar_BufferStart));
            *((int*)m_NextUChar_Buffer)=tmp;
        }
        else
        {
            memcpy(m_NextUChar_Buffer, m_NextUChar_Buffer+m_NextUChar_BufferStart, m_NextUChar_BufferSize);
        }
    }

    m_NextUChar_BufferStart=0;
    wxFileOffset size=m_NextUChar_LineSize-m_NextUChar_BufferNextPos;

    if(size>NEXTUCHAR_BUFFER_SIZE)
        size=NEXTUCHAR_BUFFER_SIZE;

    wxASSERT(size>0);

    m_NextUChar_LineIter->Get(m_NextUChar_BufferNextPos,
                              m_NextUChar_Buffer + m_NextUChar_BufferSize,
                              size_t(size));

    m_NextUChar_BufferSize += size_t(size);
    m_NextUChar_BufferNextPos += size_t(size);
}

void MadLines::InitNextUChar(const MadLineIterator &iter, const wxFileOffset pos)
{
    m_NextUChar_LineIter = iter;
    m_NextUChar_Pos = pos;
    m_NextUChar_LineSize = iter->m_Size;


    // LoadNewBuffer()
    if(m_NextUChar_BufferLoadNew || m_NextUChar_BufferSize==0)
    {
        m_NextUChar_BufferStart=0;
        wxFileOffset size=m_NextUChar_LineSize-pos;

        if(size>NEXTUCHAR_BUFFER_SIZE)
            size=NEXTUCHAR_BUFFER_SIZE;

        if(size>0)
        {
            m_NextUChar_LineIter->Get(pos, m_NextUChar_Buffer, size_t(size));
        }
        m_NextUChar_BufferSize = size_t(size);
    }

    m_NextUChar_BufferNextPos=pos+m_NextUChar_BufferSize;

}

/// Called by the decoder for each decoded char: push it with its byte length.
/// 解碼器每解出一個字元就呼叫一次：將它連同位元組長度放入佇列。
void MadLines::MoveUChar32Bytes(xm::UCQueue &ucqueue, ucs4_t uc, size_t len)
{
    ucqueue.push_back(xm::CharUnit(uc, (int)len));
    m_NextUChar_Pos += len;
    m_NextUChar_BufferStart += len;
    m_NextUChar_BufferSize -= len;
}

ubyte* MadLines::BufferLoadBytes(int64_t& rest, size_t buf_len)
{
    rest = m_NextUChar_LineSize - m_NextUChar_Pos;
    if (rest <= 0)
        return nullptr;

    //check buffersize
    if (m_NextUChar_BufferNextPos!=m_NextUChar_LineSize && m_NextUChar_BufferSize<buf_len)
    {
        LoadNewBuffer();
    }

    return m_NextUChar_Buffer+m_NextUChar_BufferStart;
}

bool MadLines::NextUChar(xm::UCQueue &ucqueue)
{
    return m_Encoding->NextUChar32(ucqueue, *this);
}

bool MadLines::NextUCharIs0x0A(void)
{
    int64_t rest;
    ubyte* buf = BufferLoadBytes(rest, 4);
    if (buf == nullptr)
        return false;

    return m_Encoding->IsUChar32_LineFeed(buf, size_t(rest));
}

/**
 * @brief Decode the char before @p linepos (may move to the previous line).
 *        Slow for multi-byte encodings: it decodes from the line start.
 *        解碼 @p linepos 前面的字元（可能移到上一行）。
 *        對多位元組編碼而言較慢，因為要從行首開始解碼。
 */
xm::CharUnit MadLines::PreviousUChar(/*IN_OUT*/MadLineIterator &lit, /*IN_OUT*/wxFileOffset &linepos)
{
    wxASSERT(linepos>=0);

    xm::UCQueue ucq;

    if(linepos==0)
    {
        if(lit==m_LineList.begin())
            return xm::CharUnit(0, 0);

        --lit;
        linepos=lit->m_Size-lit->m_NewLineSize;

        InitNextUChar(lit, linepos);

        NextUChar(ucq);     // OD or OA

        if(NextUChar(ucq))  // 0D -> 0A
        {
            linepos+=ucq.front().nbytes();
        }

        return ucq.back();
    }

    wxFileOffset lpos=linepos-4;    // max size of ucs4-char == 4 (utf-8,16,32)
    if(lpos<0) lpos=0;

    do
    {
        InitNextUChar(lit, lpos);
        NextUChar(ucq);

        if(lpos+ucq.back().nbytes() == linepos)
        {
            break; //found
        }
    }
    while(++lpos<linepos);

    if(lpos==linepos)
    {
        return xm::CharUnit(0, 0);
    }

    linepos=lpos;

    return ucq.back();
}


/// Like MadSyntax::FindStringCase, used while reformatting. 與 MadSyntax::FindStringCase 相同，供重新排版時使用。
int MadLines::FindStringCase(wxm::ExtUCQueue &ucqueue, MadStringIterator begin,
                            const MadStringIterator &end, size_t &len)
// 0: none, 1: first, 2:...
{
    wxASSERT(!ucqueue.empty());

    int idx = 1;
    ucs4_t firstuc = ucqueue.front().ucs4();
    size_t ucsize = ucqueue.size();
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
        len = begin->Length();

        if(firstuc == (ucs4_t)cstr[0])
        {
            if(len == 1) return idx;

            if(ucsize < len && noNewLine)
            {
                while( NextUChar(ucqueue) )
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
                ++it;
                while(*(++cstr) != 0)
                {
                    if((ucs4_t)*cstr != it->ucs4()) break;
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

int MadLines::FindStringNoCase(wxm::ExtUCQueue &ucqueue, MadStringIterator begin,
                            const MadStringIterator &end, size_t &len)
// 0: none, 1: first, 2:...
{
    wxASSERT(!ucqueue.empty());

    int idx = 1;
    ucs4_t uc, firstuc = ucqueue.front().ucs4();

    if(firstuc>='A' && firstuc<='Z')
    {
        firstuc |= 0x20; // to lower case
    }

    size_t ucsize = ucqueue.size();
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
        len = begin->Length();

        if(firstuc == (ucs4_t)cstr[0])
        {
            if(len == 1) return idx;

            if(ucsize < len && noNewLine)
            {
                while( NextUChar(ucqueue) )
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
                ++it;
                while(*(++cstr) != 0)
                {
                    uc=it->ucs4();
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
 * @brief Syntax state machine used by Reformat(), one char at a time.
 *        Reformat() 使用的語法狀態機，每次處理一個字元。
 *
 * It mirrors MadSyntax::NextWord(): braces, escape char, string / block
 * comment / range end, directive, block comment / line comment / string /
 * range start. The result is the state at the end of the line, which is
 * the start state of the next line.
 * 其邏輯與 MadSyntax::NextWord() 對應：括號、跳脫字元、字串／區塊註解／
 * 範圍結束、前置處理指令、區塊註解／行註解／字串／範圍開始。
 * 結果為該行結尾的狀態，也就是下一行的起始狀態。
 */
void MadLines::DoCheckState(MadLineIterator iter, wxm::ExtUCQueue& ucqueue, xm::CharUnit& cu, ucs4_t prevuc, ucs4_t& lastuc, int& notSpaceCount, size_t& eatUCharCount, int& index, size_t& length, size_t bracepos, int*& bracexpos, int& bracexpos_count, MadLineState& state, MadStringIterator& sit, MadStringIterator& sitend, bool BeginOfLine, MadSyntaxRange*& srange)
{
    ucs4_t uc = cu.ucs4();
    if (uc >= 0x100 || uc == 0x20 || uc == 0x09)
        return;

    notSpaceCount++;

    // check left/right brace
    if (//state.CommentId==0 && state.StringId==0 &&
        !m_Syntax->m_LeftBrace.empty())
    {
        bool ok = false;
        index = (this->*FindString)(ucqueue, m_Syntax->m_LeftBrace.begin(), m_Syntax->m_LeftBrace.end(), length);
        if (index != 0)
        {
            ok = true;
            ucs4_t uc = ucqueue[length - 1].ucs4();
            if (!m_Syntax->IsDelimiter(uc) && uc>0x20 && // check last char for wholeword
                (ucqueue.size() > length || NextUChar(ucqueue)) )
            {
                uc = ucqueue[length].ucs4();
                if (!m_Syntax->IsDelimiter(uc) && uc > 0x20)
                    ok = false;
            }
            if (ok && // check first char for wholeword
                !m_Syntax->IsDelimiter(uc) && uc > 0x20 &&
                !m_Syntax->IsDelimiter(prevuc) && prevuc > 0x20)
            {
                ok = false;
            }
        }

        if (ok)
        {
            //eatUCharCount = length;
            wxUint16 len = wxUint16(cu.nbytes());
            wxUint16 width = m_MadEdit->GetUCharWidth(uc);
            if (length > 1)
            {
                size_t idx = 1;
                do
                {
                    len += ucqueue[idx].nbytes();
                    width += m_MadEdit->GetUCharWidth(ucqueue[idx].ucs4());
                } while (++idx < length);
            }
            iter->m_BracePairIndices.push_back(BracePairIndex(0, width, bracepos, len, 1, index - 1));
            bracexpos = &iter->m_BracePairIndices.back().XPos;
            bracexpos_count++;
        }
        else // check right brace
        if ((index = (this->*FindString)(ucqueue, m_Syntax->m_RightBrace.begin(), m_Syntax->m_RightBrace.end(), length)) != 0)
        {
            ok = true;
            ucs4_t uc = ucqueue[length - 1].ucs4();
            if (!m_Syntax->IsDelimiter(uc) && uc>0x20 && // check last char for wholeword
                (ucqueue.size() > length || NextUChar(ucqueue)))
            {
                uc = ucqueue[length].ucs4();
                if (!m_Syntax->IsDelimiter(uc) && uc > 0x20)
                    ok = false;
            }
            if (ok && // check first char for wholeword
                !m_Syntax->IsDelimiter(uc) && uc > 0x20 && 
                !m_Syntax->IsDelimiter(prevuc) && prevuc > 0x20)
            {
                ok = false;
            }

            if (ok)
            {
                //eatUCharCount = length;
                wxUint16 len = wxUint16(cu.nbytes());
                wxUint16 width = m_MadEdit->GetUCharWidth(uc);
                if (length > 1)
                {
                    size_t idx = 1;
                    do
                    {
                        len += ucqueue[idx].nbytes();
                        width += m_MadEdit->GetUCharWidth(ucqueue[idx].ucs4());
                    } while (++idx < length);
                }
                iter->m_BracePairIndices.push_back(BracePairIndex(0, width, bracepos, len, 0, index - 1));
                bracexpos = &iter->m_BracePairIndices.back().XPos;
                bracexpos_count++;
            }
        }
    }

    if (state.LineComment == 0)
    {
        // check EscapeChar
        if (uc == m_Syntax->nw_EscapeChar && (m_Syntax->m_EscapeInString || state.StringId == 0))
        {
            if (ucqueue.size() == 1)
                NextUChar(ucqueue);

            if (ucqueue.size() != 1)
            {
                lastuc = ucqueue[1].ucs4();
                if (lastuc != 0x0D && lastuc != 0x0A)
                    ++eatUCharCount;//=2
            }
            return;
        }

        // check block comment off
        if (state.CommentId != 0)
        {
            sit = m_Syntax->m_BlockCommentOff.begin();
            std::advance(sit, state.CommentId - 1);
            sitend = sit;
            ++sitend;
            index = (this->*FindString)(ucqueue, sit, sitend, length);
            if (index != 0)
            {
                state.CommentId = 0;
                eatUCharCount = length;

                iter->m_State.CommentOff = true;
            }
            return;
        }

        // check string off
        if (state.StringId != 0)
        {
            //if(firstuc == m_Syntax->nw_EscapeChar)
            //{
            //    if(ucqueue.size() == 1)
            //        NextUChar(ucqueue);

            //    if(ucqueue.size() != 1)
            //    {
            //        lastuc = ucqueue[1].first;

            //        if(lastuc == m_Syntax->nw_EscapeChar
            //            || m_Syntax->m_StringChar.Find(lastuc)+1 == state.StringId)
            //        {
            //            ++eatUCharCount;//=2
            //        }
            //    }
            //    return;
            //}

            if (m_Syntax->m_StringChar.Find(wxChar(uc)) + 1 == state.StringId)
            {
                state.StringId = 0;
                //eatUCharCount=1;
            }
            return;
        }

        // check block comment on (before strings, like the highlighter: Python """)
        if (!m_Syntax->m_BlockCommentOn.empty())
        {
            index = (this->*FindString)(ucqueue, m_Syntax->m_BlockCommentOn.begin(), m_Syntax->m_BlockCommentOn.end(), length);
            if (index != 0 &&    // got
                // check InRange
                m_Syntax->IsInRange(state.RangeId, m_Syntax->m_BlockCommentInRange[index - 1]))
            {
                state.CommentId = index;
                //state.CommentOff = false;
                eatUCharCount = length;
                return;
            }
        }

        // check string on
        if (!m_Syntax->m_StringChar.IsEmpty() && m_Syntax->IsInRange(state.RangeId, m_Syntax->m_StringInRange) &&
            (index = m_Syntax->m_StringChar.Find(wxChar(uc)) + 1) != 0)
        {
            state.StringId = index;
            //eatUCharCount=1;
            return;
        }

        // check directive on
        if ((!m_Syntax->m_DirectiveLeadingAtBOL || BeginOfLine) &&
            notSpaceCount == 1 && !m_Syntax->m_DirectiveLeading.IsEmpty() &&
            (index = m_Syntax->m_DirectiveLeading.Find(wxChar(uc)) + 1) != 0)
        {
            state.Directive = index;
            //eatUCharCount=1;
            return;
        }

        // check line comment
        if ((!m_Syntax->m_LineCommentAtBOL || BeginOfLine) &&
            !m_Syntax->m_LineComment.empty())
        {
            index = (this->*FindString)(ucqueue, m_Syntax->m_LineComment.begin(), m_Syntax->m_LineComment.end(), length);
            if (index != 0 &&    // got
                // check InRange
                m_Syntax->IsInRange(state.RangeId, m_Syntax->m_LineCommentInRange))
            {
                if (state.RangeId == 0)
                    eatUCharCount = INT_MAX; // eat all line
                else
                    eatUCharCount = length; // range-off mark may be beyond linecomment (ex: javascript)

                state.LineComment = index;
                state.Directive = 0;
                return;
            }
        }
    }

    // check range off
    if (state.RangeId != 0 && srange!=nullptr)
    {
        vector <wxString> strvec;
        strvec.push_back(srange->end);
        if ((this->*FindString)(ucqueue, strvec.begin(), strvec.end(), length) != 0)
        {
            eatUCharCount = length;
            state.RangeId = 0;
            return;
        }
    }

    // check range on
    if (state.LineComment == 0 && state.RangeId == 0 && !m_Syntax->m_RangeBeginString.empty())
    {
        index = (this->*FindString)(ucqueue, m_Syntax->m_RangeBeginString.begin(), m_Syntax->m_RangeBeginString.end(), length);
        if (index != 0)
        {
            eatUCharCount = length;
            state.RangeId = wxByte(m_Syntax->m_CustomRange[index - 1].id);
            // by reference: the range may also end in this line (e.g. <tag> in XML)
            srange = m_Syntax->GetSyntaxRange(state.RangeId);
            //return;
        }
    }
}

namespace wxm
{

/// When a row is wrapped, brace x positions are made relative to the new row.
/// 一列被自動換行時，把括號的 x 位置改為相對於新的一列。
struct BraceXPosAdjustor
{
	virtual void OnWordwrap(const MadRowIndex& rowidx) = 0;
	virtual void Reset() = 0;
	virtual ~BraceXPosAdjustor() {}
};

struct BraceXPosAdjustor4Reformat: public BraceXPosAdjustor
{
	BraceXPosAdjustor4Reformat(MadLineIterator& iter, int& count): m_iter(iter), m_count(count) {}
	virtual void OnWordwrap(const MadRowIndex& rowidx) override;
	virtual void Reset() override;
private:
	MadLineIterator& m_iter;
	int& m_count;
};

struct BraceXPosAdjustor4RecountLineWidth : public BraceXPosAdjustor
{
	BraceXPosAdjustor4RecountLineWidth(vector<int*>& vec) : m_bracexpos_thisrow(vec) {}
	virtual void OnWordwrap(const MadRowIndex& rowidx) override;
	virtual void Reset() override;
private:
	vector<int*>& m_bracexpos_thisrow;
};

void BraceXPosAdjustor4Reformat::Reset()
{
	m_count = 0;
}

void BraceXPosAdjustor4RecountLineWidth::Reset()
{
	m_bracexpos_thisrow.clear();
}

void BraceXPosAdjustor4Reformat::OnWordwrap(const MadRowIndex& rowidx)
{
	if (m_count <= 0)
		return;

	vector<BracePairIndex>::iterator it = m_iter->m_BracePairIndices.end();
	do
	{
		--it;
		if (it->XPos >= rowidx.m_Width)
			it->XPos -= rowidx.m_Width;
	} while (--m_count > 0);
}

void BraceXPosAdjustor4RecountLineWidth::OnWordwrap(const MadRowIndex& rowidx)
{
	if (m_bracexpos_thisrow.empty())
		return;

	vector<int*>::iterator it = m_bracexpos_thisrow.begin();
	do
	{
		if (*(*it) >= rowidx.m_Width)
			*(*it) -= rowidx.m_Width;
	} while (++it != m_bracexpos_thisrow.end());
}

/// Bytes and width after the last break point (they move to the next row).
/// 上一個可斷行處之後的位元組數與寬度（換行時會移到下一列）。
struct NoWrapData
{
	size_t nbytes;
	int width;

	NoWrapData(): nbytes(0), width(0) {}
};

} // namespace wxm

/// Close the current row and start a new one (see the declaration).
/// 結束目前的列並開始新的一列（說明見宣告處）。
void MadLines::DoWordWrap(MadLineIterator iter, wxm::BraceXPosAdjustor& brxpos_adj, bool text_canmove, bool canbreak, MadRowIndex& rowidx, size_t& rowlen, size_t& rowidx_idx, wxm::NoWrapData& nowrap)
{
    bool move_text_to_next_line = (text_canmove && !canbreak);

    if (move_text_to_next_line)
    {
        rowidx.m_Width -= nowrap.width;

        brxpos_adj.OnWordwrap(rowidx);
    }
    brxpos_adj.Reset();

    iter->m_RowIndices[rowidx_idx++] = rowidx;
    iter->m_RowIndices.push_back(MadRowIndex());
    m_RowCount++;

    if (rowidx.m_Width > m_MaxLineWidth)
        m_MaxLineWidth = rowidx.m_Width;

    if (move_text_to_next_line)
    {
        rowidx.m_Start += rowlen - nowrap.nbytes;
        rowidx.m_Width = nowrap.width;
        rowlen = nowrap.nbytes;
    }
    else
    {
        rowidx.m_Start += rowlen;
        rowidx.m_Width = 0;
        rowlen = 0;

        nowrap.nbytes = 0;
        nowrap.width = 0;
    }
}

void MadLines::NoWrapAccumulate(wxm::NoWrapData& nowrap, int ucwidth, size_t uclen, bool canbreak)
{
    if (canbreak)
    {
        nowrap.nbytes = uclen;
        nowrap.width = ucwidth;
        return;
    }

    nowrap.nbytes += uclen;
    nowrap.width += ucwidth;
}

/// Decode the whole line (up to the max line length) as UTF-16; the decoding position is kept.
/// 將整行（最多到行長上限）解碼成 UTF-16；不會改變目前的解碼位置。
UnicodeString MadLines::DumpUTF16String(MadLineIterator iter)
{
    wxFileOffset pos_bak = m_NextUChar_Pos;

    xm::UCQueue ucq;
    InitNextUChar(iter, 0);
    UnicodeString ustr;
    int ulen = 0;
    while (NextUChar(ucq))
    {
        UChar32 ch = (UChar32)ucq.back().ucs4();
        ustr += ch;
        ++ulen;
        if (ch==0x0D || ch==0x0A || ulen>m_MadEdit->MaxLineLength())
            break;
    }

    m_NextUChar_BufferLoadNew = true;
    InitNextUChar(iter, pos_bak);
    return ustr;
}

/**
 * Steps 步驟:
 *  1. Skip a BOM on the first line. 略過第一行的 BOM。
 *  2. Decode every char: measure its width, update the syntax state
 *     (DoCheckState), and start a new row when the wrap width is reached
 *     (by char, or at ICU line break positions when wrapping by words).
 *     解碼每個字元：計算寬度、更新語法狀態（DoCheckState），到達換行寬度時
 *     開始新的一列（以字元為單位，或以字為單位時依 ICU 斷行位置）。
 *  3. A line longer than the max line length is split into several lines.
 *     超過行長上限的行會被切成多行。
 *  4. Compute the fold values (ComputeFold / FoldIndentOf).
 *     計算摺疊值（ComputeFold／FoldIndentOf）。
 * A hidden (folded) line is counted as visible while working and hidden again at the end.
 * 被摺疊隱藏的行在處理期間暫時視為可見，結束時再重新隱藏。
 */
MadLineState MadLines::Reformat(MadLineIterator iter)
{
    ReformatCount = 1;

    iter->m_BracePairIndices.clear();

    if(iter->m_Size == 0)                    // is a empty line
    {
        iter->m_FoldNet = iter->m_FoldMin = 0;
        iter->m_FoldIndent = -1;
        iter->m_FoldCNet = iter->m_FoldCMin = 0;
        return iter->m_State;
    }

    // a hidden (folded) line keeps being hidden; count its rows normally while reformatting
    const bool fold_hidden = iter->m_FoldHidden;
    if(fold_hidden)
    {
        iter->m_FoldHidden = false;
        m_RowCount += iter->RowCount();
    }
    MadLineIterator fold_first = iter;

    m_NextUChar_BufferLoadNew=false;
    m_NextUChar_BufferStart=0;
    m_NextUChar_BufferSize=0;

    MadLineIterator nextline = iter;
    ++nextline;

    iter->m_State.CommentOff = false;
    MadLineState state = iter->m_State;

    InitNextUChar(iter, 0);
    iter->m_NewLineSize = 0;
    iter->m_nl = &wxm::g_nl_none;

    // every line must be one row at first
    m_RowCount -= (iter->RowCount() - 1);
    iter->m_RowIndices.resize(2);

    MadRowIndex rowidx;

    wxm::ExtUCQueue ucqueue;
    size_t bomlen=0;

    NextUChar(ucqueue);

    // ignore BOM in first line
    if (m_Encoding->IsUnicodeEncoding() &&
        ucqueue.front().ucs4() == 0xFEFF && iter == m_LineList.begin())
    {
        rowidx.m_Start = ucqueue.front().nbytes();
        bomlen = size_t(rowidx.m_Start);
        ucqueue.pop_front();
        NextUChar(ucqueue);
    }

    if(ucqueue.empty())
    {
        iter->m_RowIndices[0] = rowidx;
        iter->m_RowIndices[1] = rowidx;
    }
    else
    {
        size_t rowidx_idx = 0;
        int ucwidth;
        size_t rowlen; // byte-length

        const size_t maxlinelength = m_MadEdit->m_MaxLineLength;
        int maxwidth = m_MadEdit->GetMaxWordWrapWidth();

        ucs4_t firstuc, lastuc, prevuc;
        int index, notSpaceCount;
        size_t firstuclen, length, eatUCharCount, bracepos;

        int *bracexpos;
        int bracexpos_count;
        wxm::BraceXPosAdjustor4Reformat brxpos_adj(iter, bracexpos_count);

        MadStringIterator sit, sitend;
        MadSyntaxRange *srange = nullptr;
        if (state.RangeId)
            srange = m_Syntax->GetSyntaxRange(state.RangeId);

        int CheckState = m_Syntax->m_CheckState;

        if (m_Syntax->m_CaseSensitive)
            FindString = &MadLines::FindStringCase;
        else
            FindString = &MadLines::FindStringNoCase;

        while(true)
        {
            firstuc = 0;
            wxm::NoWrapData nowrap;
            rowlen = 0;
            eatUCharCount = 0;

            notSpaceCount=0;
            bracepos=bomlen;    // first line only
            bracexpos=nullptr;
            bracexpos_count=0;
            bomlen=0;

            bool BeginOfLine=true;

            m_NextUChar_BufferStart = 0;
            UnicodeString ustr = DumpUTF16String(iter);

            if(m_Syntax->HasFolding())
            {
                int fnet, fmin;
                m_Syntax->ComputeFold(ustr, state, fnet, fmin);
                iter->m_FoldNet = wxInt16(fnet);
                iter->m_FoldMin = wxInt16(fmin);
                if(m_Syntax->m_FoldIndent)
                {
                    // the final values are set by ComputeIndentFolds()
                    iter->m_FoldCNet = wxInt8(fnet);
                    iter->m_FoldCMin = wxInt8(fmin);
                    iter->m_FoldIndent = wxInt16(FoldIndentOf(ustr, state));
                }
            }
            else
            {
                iter->m_FoldNet = iter->m_FoldMin = 0;
                iter->m_FoldIndent = -1;
                iter->m_FoldCNet = iter->m_FoldCMin = 0;
            }

            m_line_bi->setText(ustr);

            do
            {
                prevuc = firstuc;

                xm::CharUnit& cu = ucqueue.front();
                firstuc = cu.ucs4();
                firstuclen = cu.nbytes();
                if(firstuc == 0x0D)
                {
                    wxASSERT(ucqueue.size() == 1);

                    if(prevuc != m_Syntax->nw_EscapeChar)
                    {
                        state.LineComment = 0;
                        state.Directive = 0;
                    }
                    if(srange != nullptr && state.RangeId != 0 && srange->end == wxT("\n"))
                    {
                        state.RangeId = 0; // CustomRange ending at the end of the line
                        srange = nullptr;
                    }

                    if(NextUCharIs0x0A()) // DOS newline chars
                    {
                        NextUChar(ucqueue);
                        m_MadEdit->m_newline = &wxm::g_nl_dos;
                        iter->m_NewLineSize = ucqueue.back().nbytes();
                        iter->m_nl = &wxm::g_nl_dos;
                    }
                    else
                    {
                        iter->m_nl = &wxm::g_nl_mac;

                        if (m_MadEdit->m_newline->IsDefault())
                            m_MadEdit->m_newline = &wxm::g_nl_mac;
                    }

                    iter->m_NewLineSize += (wxByte)firstuclen;
                    ucqueue.clear();

                    break;
                }
                if(firstuc == 0x0A)
                {
                    wxASSERT(ucqueue.size() == 1);

                    if(prevuc != m_Syntax->nw_EscapeChar)
                    {
                        state.LineComment = 0;
                        state.Directive = 0;
                    }
                    if(srange != nullptr && state.RangeId != 0 && srange->end == wxT("\n"))
                    {
                        state.RangeId = 0; // CustomRange ending at the end of the line
                        srange = nullptr;
                    }

                    if (m_MadEdit->m_newline->IsDefault())
                        m_MadEdit->m_newline = &wxm::g_nl_unix;

                    iter->m_NewLineSize = (wxByte)firstuclen;
                    iter->m_nl = &wxm::g_nl_unix;
                    ucqueue.clear();

                    break;
                }

                if(eatUCharCount == 0)
                {
                    ++eatUCharCount; // = 1;

                    if(CheckState)
                        DoCheckState(iter, ucqueue, cu, prevuc, lastuc, notSpaceCount, eatUCharCount, index, length, bracepos, bracexpos, bracexpos_count, state, sit, sitend, BeginOfLine, srange);
                }

                // eat one front uchar
                --eatUCharCount;

                ucqueue.pop_front();

                bracepos+=firstuclen;

                bool canbreak = (m_line_bi->isBoundary(ucqueue.U16Index()-1) == TRUE);
                bool text_canmove = (nowrap.nbytes != maxlinelength);
                if(rowlen + int (firstuclen) > maxlinelength)     // wordwrap by line length
                    DoWordWrap(iter, brxpos_adj, text_canmove, !m_Syntax->IsNotDelimiter(firstuc), rowidx, rowlen, rowidx_idx, nowrap);

                ucwidth = m_MadEdit->GetUCharWidth(firstuc);
                if (firstuc == 0x09)         // Tab char
                {
                    m_MadEdit->m_HasTab = true;

                    ucwidth = m_MadEdit->CalcTabWidth(maxwidth, rowidx.m_Width);
                }

                text_canmove = (nowrap.width!=rowidx.m_Width && !m_MadEdit->HexPrinting());
                // wordwrap by width
                if (rowidx.m_Width + ucwidth > maxwidth)
                {
                    DoWordWrap(iter, brxpos_adj, text_canmove, canbreak, rowidx, rowlen, rowidx_idx, nowrap);
                    if (firstuc == 0x09)
                        ucwidth = m_MadEdit->CalcTabWidth(maxwidth, rowidx.m_Width);
                }

                NoWrapAccumulate(nowrap, ucwidth, firstuclen, canbreak);

                if(bracexpos!=nullptr)
                {
                    *bracexpos = rowidx.m_Width;
                    bracexpos=nullptr;
                }

                rowidx.m_Width += ucwidth;
                rowlen += firstuclen;

                BeginOfLine=false;
            }
            while(!ucqueue.empty() || NextUChar(ucqueue));

            wxASSERT(ucqueue.empty());

            if(rowidx.m_Width > m_MaxLineWidth)
                m_MaxLineWidth = rowidx.m_Width;

            // set rowindex
            iter->m_RowIndices[rowidx_idx] = rowidx;
            rowidx.m_Start += rowlen;
            rowidx.m_Width = 0;
            iter->m_RowIndices[++rowidx_idx] = rowidx;

            if(m_NextUChar_Pos >= m_NextUChar_LineSize)
            {
                break;
            }

            iter->m_Size = m_NextUChar_Pos;

            // add a new line
            MadLineIterator nline = m_LineList.insert(nextline, MadLine());
            ++ReformatCount;

            //*** get corresponding block ***//
            xm::BlockIterator blockiter = iter->m_Blocks.begin();
            wxFileOffset blockpos = m_NextUChar_Pos;
            if (blockpos >= blockiter->m_Size)
            {
                do
                {
                    blockpos -= blockiter->m_Size;
                    ++blockiter;
                } while (blockpos >= blockiter->m_Size);
            }

            if(blockpos != 0) //seperate block
            {
                // prev block
                MadBlock block_tmp = *blockiter;
                blockiter = iter->m_Blocks.insert(blockiter, block_tmp);
                blockiter->m_Size = blockpos;

                // this block
                ++blockiter;
                blockiter->m_Pos += blockpos;
                blockiter->m_Size -= blockpos;
            }
            //********************************

            //size_t nn = iter->m_Blocks.size();

            // insert blocks to new line
            nline->m_Blocks.insert(nline->m_Blocks.begin(), blockiter,
                                                        iter->m_Blocks.end());

            // erase blocks from old line
            iter->m_Blocks.erase(blockiter, iter->m_Blocks.end());

            nline->m_RowIndices.resize(2);
            nline->m_Size = m_NextUChar_LineSize - m_NextUChar_Pos;
            //state.CommentOff = false;
            nline->m_State = state;
            m_LineCount++;
            m_RowCount++;

            rowidx_idx = 0;
            rowidx.m_Start = 0;

            iter = nline;
            InitNextUChar(iter, 0);
            NextUChar(ucqueue);
        }
    }

    m_NextUChar_BufferLoadNew=true;

    if(fold_hidden)
    {
        for(MadLineIterator it = fold_first; ; ++it)
        {
            m_RowCount -= it->RowCount();
            it->m_FoldHidden = true;
            if(it == iter) break;
        }
    }

    return state;
}

// reformat lines [first,last].
// if State isn't OK , may format all rest of lines [first, end)
// return reformated line count
size_t MadLines::Reformat(MadLineIterator first, MadLineIterator last)
{
    MadLineState state;
    MadLineIterator next = first, end = m_LineList.end();
    bool bContinue = true, bIsNotEnd = true, bStateIsNotOkay;
    size_t count = 0;
    do
    {
        if(bContinue && first == last)
            bContinue = false;

        // concatenate the lines that without newline-char or (lastwc=0x0D && firstuc==0x0A)
        if(++next != end)
        {
            ucs4_t uc = first->LastUCharIsNewLine(m_Encoding);
            if(uc == 0 || (uc == 0x0D && next->FirstUCharIs0x0A(m_Encoding)))
                do
                {
                    if(bContinue && next == last)
                    {
                        bContinue = false;
                    }

                    Append(first, next);

                    m_LineCount--;
                    m_RowCount -= next->RowCount();
                    next->Reset();

                    if((next = m_LineList.erase(next)) == end)
                    {
                        bIsNotEnd = false;
                        break;
                    }
                }
                while((uc = first->LastUCharIsNewLine(m_Encoding)) == 0
                            || (uc == 0x0D && next->FirstUCharIs0x0A(m_Encoding)));
        }
        else
            bIsNotEnd = false;

        // reformat this line
        state = Reformat(first);
        count += ReformatCount;

        if(bIsNotEnd)
        {
            // to next line
            first = next;

            if(first->m_State == state)
                bStateIsNotOkay = false;
            else
            {
                first->m_State = state;
                bStateIsNotOkay = true;
            }
        }
        else
        {
            first = next;
            --first;
            if(first->LastUCharIsNewLine(m_Encoding) != 0)
            {
                // add a empty line to end
                first = m_LineList.insert(next, MadLine());
                first->Empty();
                ++m_LineCount;
                ++m_RowCount;
                first->m_State = state;
            }

            m_EndState = state;
            break;
        }
    }
    while(bContinue | bStateIsNotOkay);

    if(m_Syntax->m_FoldIndent)
        ComputeIndentFolds();

    return count;
}

/**
 * @brief FoldIndent=Yes: indentation width of a line in columns.
 *        FoldIndent=Yes 時：計算一行的縮排寬度（以欄為單位）。
 * @return -1 for blank and comment lines, -2 inside a block comment or string
 *         空白行與註解行傳回 -1，在區塊註解或字串中傳回 -2
 */
int MadLines::FoldIndentOf(const UnicodeString &ustr, const MadLineState &state)
{
    if(state.CommentId != 0 || state.StringId != 0)
        return -2;                          // continues a block comment or string

    const int tab = std::max(1, int(m_MadEdit->GetTabColumns()));
    int indent = 0;
    int32_t i = 0;
    const int32_t len = ustr.length();
    for(; i < len; ++i)
    {
        UChar c = ustr.charAt(i);
        if(c == 0x20)
            ++indent;
        else if(c == 0x09)
            indent = (indent / tab + 1) * tab;
        else
            break;
    }
    if(i >= len || ustr.charAt(i) == 0x0D || ustr.charAt(i) == 0x0A)
        return -1;                          // blank line

    for(size_t k = 0; k < m_Syntax->m_LineComment.size(); ++k)
    {
        const wxString &lc = m_Syntax->m_LineComment[k];
        if(lc.IsEmpty() || i + int32_t(lc.Len()) > len)
            continue;
        bool match = true;
        for(size_t j = 0; j < lc.Len() && match; ++j)
            match = (ustr.charAt(i + int32_t(j)) == UChar(wxUniChar(lc[j]).GetValue()));
        if(match)
            return -1;                      // comment lines don't affect the blocks
    }
    return std::min(indent, 32000);
}

// A line opens a block when the next code line is indented deeper; the blocks are
// closed at the end of the last code line before a line that is indented less or
// equally, so blank lines and comments after a block stay visible.
void MadLines::ComputeIndentFolds()
{
    struct Adder
    {
        static void Add(MadLineIterator l, int d)
        {
            l->m_FoldNet = wxInt16(l->m_FoldNet + d);
            if(l->m_FoldNet < l->m_FoldMin)
                l->m_FoldMin = l->m_FoldNet;
        }
    };

    std::vector<int> headers;               // indentation of the open blocks
    const MadLineIterator end = m_LineList.end();
    MadLineIterator code = end;             // last code line
    MadLineIterator carrier = end;          // last code line or block comment line
    for(MadLineIterator L = m_LineList.begin(); L != end; ++L)
    {
        L->m_FoldNet = L->m_FoldCNet;
        L->m_FoldMin = L->m_FoldCMin;

        const int ind = L->m_FoldIndent;
        if(ind == -1)
            continue;
        if(ind == -2)
        {
            if(carrier != end)
                carrier = L;
            continue;
        }

        if(code != end)
        {
            if(ind > code->m_FoldIndent)
            {
                Adder::Add(code, 1);
                headers.push_back(code->m_FoldIndent);
            }
            else
            {
                int closed = 0;
                while(!headers.empty() && headers.back() >= ind)
                {
                    headers.pop_back();
                    ++closed;
                }
                if(closed > 0)
                    Adder::Add(carrier, -closed);
            }
        }
        code = carrier = L;
    }
    if(carrier != end && !headers.empty())
        Adder::Add(carrier, -int(headers.size()));
}

/// Recompute the display rows of all lines without changing the syntax state.
/// 重新計算所有行的顯示列，但不改變語法狀態。
void MadLines::RecountLineWidth(void)
{
    MadLineIterator iter = m_LineList.begin();
    MadLineIterator iterend = m_LineList.end();

    m_RowCount = 0;
    m_MaxLineWidth = 0;

    size_t rowidx_idx;
    MadRowIndex rowidx;
    wxm::ExtUCQueue ucqueue;
    int ucwidth;
    size_t rowlen;                                     // byte-length

    ucs4_t firstuc;
    size_t firstuclen;

    const size_t maxlinelength = m_MadEdit->m_MaxLineLength;
    const int maxwidth = m_MadEdit->GetMaxWordWrapWidth();

    BracePairIndex *bpi;
    vector <BracePairIndex>::iterator bpit, bpitend;
    size_t bracepos, bracelen=0, bracemaxlen=0;
    wxUint16 *bracewidth=nullptr;
    vector<int*> bracexpos_thisrow;
    wxm::BraceXPosAdjustor4RecountLineWidth brxpos_adj(bracexpos_thisrow);

    do
    {
        rowidx_idx = 0;

        rowidx = iter->m_RowIndices.front();
        rowidx.m_Width = 0;
        InitNextUChar(iter, rowidx.m_Start);

        if(iter->m_RowIndices.size() != 2)
        {
            iter->m_RowIndices.resize(2);
        }

        // correct BracePairIndex
        if(iter->m_BracePairIndices.size() != 0)
        {
            bpit = iter->m_BracePairIndices.begin();
            bpitend = iter->m_BracePairIndices.end();
            bpi = &(*bpit);
        }
        else
        {
            bpi=nullptr;
        }
        bracexpos_thisrow.clear();

        ++m_RowCount;

        NextUChar(ucqueue);
        if(ucqueue.empty())
        {
            iter->m_RowIndices.back() = rowidx;
        }
        else
        {
            wxm::NoWrapData nowrap;

            UnicodeString ustr = DumpUTF16String(iter);
            m_line_bi->setText(ustr);

            rowlen = 0;
            bracepos=0;

            do
            {
                xm::CharUnit& cu = ucqueue.front();
                firstuc = cu.ucs4();
                firstuclen = cu.nbytes();
                if(firstuc == 0x0D)
                {
                    wxASSERT(ucqueue.size() == 1);

                    if(NextUCharIs0x0A()) // DOS newline chars
                    {
                        NextUChar(ucqueue);
                    }
                    ucqueue.clear();

                    break;
                }
                if(firstuc == 0x0A)
                {
                    wxASSERT(ucqueue.size() == 1);

                    ucqueue.clear();
                    break;
                }

                ucqueue.pop_front();

                bool canbreak = (m_line_bi->isBoundary(ucqueue.U16Index()-1) == TRUE);
                bool text_canmove = (nowrap.nbytes != maxlinelength);
                if(rowlen + int (firstuclen) > maxlinelength)     // wordwrap by line length
                    DoWordWrap(iter, brxpos_adj, text_canmove, !m_Syntax->IsNotDelimiter(firstuc), rowidx, rowlen, rowidx_idx, nowrap);

                ucwidth = m_MadEdit->GetUCharWidth(firstuc);
                if(firstuc == 0x09)
                    ucwidth = m_MadEdit->CalcTabWidth(maxwidth, rowidx.m_Width);

                text_canmove = (nowrap.width != rowidx.m_Width);
                // wordwrap by width
                if (rowidx.m_Width + ucwidth > maxwidth)
                {
                    DoWordWrap(iter, brxpos_adj, text_canmove, canbreak, rowidx, rowlen, rowidx_idx, nowrap);
                    if (firstuc == 0x09)
                        ucwidth = m_MadEdit->CalcTabWidth(maxwidth, rowidx.m_Width);
                }

                NoWrapAccumulate(nowrap, ucwidth, firstuclen, canbreak);

                if(bpi!=nullptr)
                {
                    wxASSERT((wxFileOffset)bracepos<=bpi->LinePos);

                    if(bpi->LinePos==(wxFileOffset)bracepos)
                    {
                        bpi->XPos = rowidx.m_Width;

                        bracexpos_thisrow.push_back(&bpi->XPos);

                        bracemaxlen=bpi->Length;
                        bracelen=0;
                        bracewidth=&bpi->Width;
                        *bracewidth=0;

                        if((++bpit)==bpitend)
                        {
                            bpi=nullptr;
                        }
                        else
                        {
                            bpi=&(*bpit);
                        }
                    }
                }
                bracepos+=firstuclen;

                if(bracewidth!=nullptr)
                {
                    *bracewidth+=ucwidth;
                    if((bracelen+=firstuclen)>=bracemaxlen)
                    {
                        bracewidth=nullptr;
                    }
                }

                rowidx.m_Width += ucwidth;
                rowlen += firstuclen;
            }
            while(!ucqueue.empty() || NextUChar(ucqueue));

            if(rowidx.m_Width > m_MaxLineWidth)
                m_MaxLineWidth = rowidx.m_Width;

            // set MadRowIndex
            iter->m_RowIndices[rowidx_idx] = rowidx;
            rowidx.m_Start += rowlen;
            rowidx.m_Width = 0;
            iter->m_RowIndices[++rowidx_idx] = rowidx;
        }

        wxASSERT(bpi==nullptr);

        if(iter->m_FoldHidden)
            m_RowCount -= iter->RealRowCount();
    }
    while(++iter != iterend);

}

/// Join two lines by appending the blocks of @p lit2 to @p lit1 (adjacent blocks are merged).
/// 將 @p lit2 的區塊附加到 @p lit1 以合併兩行（相鄰的區塊會合併成一塊）。
void MadLines::Append(const MadLineIterator &lit1, const MadLineIterator &lit2)
{
    if(lit2->m_Size == 0)                    // is a empty line
        return;

    lit1->m_Size += lit2->m_Size;

    xm::BlockVector &blks1 = lit1->m_Blocks;
    xm::BlockVector &blks2 = lit2->m_Blocks;

    MadBlock &blk1 = blks1.back();
    xm::BlockIterator bit2 = blks2.begin();

    if(blk1.m_Data == bit2->m_Data && (blk1.m_Pos + blk1.m_Size) == bit2->m_Pos)
    {
        blk1.m_Size += bit2->m_Size;
        ++bit2;
    }

    blks1.insert(blks1.end(), bit2, blks2.end());
}

//===========================================================================

/// Choose a syntax by extension, then first line, then file name, else Plain Text.
/// 依序以副檔名、第一行、檔名選擇語法，都不符合時使用純文字。
MadSyntax* GetFileSyntax(const wxString& filename, const wxByte* buf, int sz)
{
    wxFileName fn(filename);
    MadSyntax* syntax = MadSyntax::GetSyntaxByExt(fn.GetExt());
    if (syntax != nullptr)
        return syntax;

    syntax = MadSyntax::GetSyntaxByFirstLine(buf, sz);
    if (syntax != nullptr)
        return syntax;

    syntax = MadSyntax::GetSyntaxByFileName(fn.GetName());
    if (syntax != nullptr)
        return syntax;

    return MadSyntax::GetSyntaxByTitle(MadPlainTextTitle);
}

void MadLines::InitFileSyntax()
{
    wxFont *font=m_MadEdit->m_TextFont;
    m_Syntax->InitNextWord1(m_MadEdit->m_Lines, m_MadEdit->m_WordBuffer, m_MadEdit->m_WidthBuffer, font->GetFaceName(), font->GetPointSize(), font->GetFamily());
    m_MadEdit->m_Syntax = m_Syntax;
}

/// See the declaration. 說明見宣告處。
bool MadLines::LoadFromFile(const wxString& filename, const std::wstring& encoding, bool hexmode)
{
    MadFileData *fd = new MadFileData(filename);

    if(!fd->OpenSuccess())
    {
        delete fd;
        return false;
    }

    if(m_FileData)
        delete m_FileData;
    m_FileData = fd;

    if(m_TmpFileData)
    {
        wxString tmpfile = m_TmpFileData->m_Name;
        delete m_TmpFileData;
        wxRemoveFile(tmpfile);
        m_TmpFileData = nullptr;
    }

    m_MemData->Reset();

    // reserve one empty line
    Empty(false);

    m_Name = filename;
    m_ReadOnly = fd->IsReadOnly();
    m_MaxLineWidth = 0;

    m_MadEdit->m_HasTab = false;
    m_MadEdit->m_newline = &wxm::g_nl_default;

    m_MadEdit->m_LoadingFile = true;

    if(m_MadEdit->m_EditMode == emHexMode)
        m_MadEdit->SetEditMode(emTextMode);

    const size_t max_detecting_size = 4096;
	size_t sz;
    if(m_FileData->m_Size > (wxFileOffset)max_detecting_size)
        sz = max_detecting_size;
    else
        sz = size_t(m_FileData->m_Size);

    wxString defaultenc = encoding.empty()? wxm::GetDefaultOrForceEncoding(m_MadEdit->m_Config): wxString(encoding.c_str());

    if(sz == 0)
    {
        delete m_FileData;
        m_FileData = nullptr;

        // reload syntax
        delete m_Syntax;

        m_Syntax = GetFileSyntax(filename, nullptr, 0);

        InitFileSyntax();

        m_MadEdit->m_LoadingFile = false;

        if(m_Syntax->m_Encoding.empty())
            m_MadEdit->SetEncoding(defaultenc.wc_str());
        else
            m_MadEdit->SetEncoding(m_Syntax->m_Encoding);

        return true;
    }

    // set size
    m_Size = m_FileData->m_Size;
    MadLineIterator iter = m_LineList.begin();
    iter->m_Size = m_Size;

    // set line's blocks
    iter->m_Blocks[0].m_Size = m_Size;

    // set line's row indices
    iter->m_RowIndices[1].m_Start = m_Size;

    long MaxSizeToLoad;
    m_MadEdit->m_Config->Read(wxT("/wxMEdit/MaxSizeToLoad"), &MaxSizeToLoad, 20*1000*1000);

    wxMemorySize memsize=wxGetFreeMemory();

    wxByte *buf;
    if(m_Size<=wxFileOffset(MaxSizeToLoad) && memsize>0 && wxMemorySize(m_Size * 2 + 15 * 1024 * 1024)<memsize)    // load filedata to MemData
    {
        buf = m_FileData->m_Buffer1;
        int ss = 0;
        int bs = BUFFER_SIZE;
        if(BUFFER_SIZE > m_Size)
        {
            bs = int(m_Size);
        }
        m_MemData->Put(buf, bs);
        ss += bs;

        while(ss < m_Size)
        {
        // now bs == BUFFER_SIZE;
        if(BUFFER_SIZE > (m_Size - ss))
        {
            bs = int(m_Size - ss);
        }

        m_FileData->Get(ss, buf, bs);
        m_MemData->Put(buf, bs);

        ss += bs;
        }

        delete m_FileData;
        m_FileData = nullptr;

        iter->m_Blocks[0].m_Data = m_MemData;
        buf = m_MemData->m_Buffers.front();
    }
    else
    {
        iter->m_Blocks[0].m_Data = m_FileData;
        buf = m_FileData->m_Buffer1;
    }


    // reload syntax
    delete m_Syntax;

    if(m_MadEdit->m_UseDefaultSyntax)
    {
        m_Syntax = new MadSyntax(false);
        if(m_MadEdit->m_SearchWholeWord==false)
        {
            m_Syntax->m_Delimiter.Empty();
        }
        m_Syntax->m_CaseSensitive = true;
    }
    else
    {
        m_Syntax = GetFileSyntax(filename, buf, (int)sz);
    }

    InitFileSyntax();

    long maxtextfilesize;
    wxString oldpath=m_MadEdit->m_Config->GetPath();
    m_MadEdit->m_Config->Read(wxT("/wxMEdit/MaxTextFileSize"), &maxtextfilesize, 10*1000*1000);
    m_MadEdit->m_Config->SetPath(oldpath);

    bool preset = false;
    bool skip_utf8 = false;

    if(m_Size>=maxtextfilesize)
    {
        hexmode = true;
    }
    else
    {
        preset = PresetFileEncoding(encoding, buf, sz);
        skip_utf8 = !preset;
    }

    if(!preset)
    {
        SetFileEncoding(encoding, defaultenc.wc_str(), buf, sz, skip_utf8);

        if(!hexmode)
            hexmode = IsBinaryData(buf, sz);
    }

    if(hexmode)
    {
        m_MaxLineWidth = -1;       // indicate the data is not text data
        m_MadEdit->SetEditMode(emHexMode);
    }
    else
    {
        Reformat(iter, iter);
    }

    m_MadEdit->m_LoadingFile = false;

    return true;
}

inline bool EncodingAssigned(const std::wstring& encoding, const wxConfigBase* cfg)
{
    return !encoding.empty() || wxm::UseForceSystemEncoding(cfg);
}

bool MadLines::PresetFileEncoding(const std::wstring& encoding, const wxByte* buf, size_t sz)
{
    if (EncodingAssigned(encoding, m_MadEdit->m_Config))
    {
        m_MadEdit->SetEncoding(encoding);
        return true;
    }

    bool succ;
    std::string enc;
    boost::tie(succ, enc) = xm::MatchEncoding(buf, sz);
    if (succ)
    {
        m_MadEdit->SetEncoding(std::wstring(enc.begin(), enc.end()));
        return true;
    }

    return false;
}

void MadLines::SetFileEncoding(const std::wstring& encoding, const std::wstring& defaultenc,
                               const wxByte* buf, size_t sz, bool skip_utf8)
{
    if (EncodingAssigned(encoding, m_MadEdit->m_Config))
    {
        m_MadEdit->SetEncoding(encoding);
        return;
    }

    if (!m_Syntax->m_Encoding.empty())
    {
        m_MadEdit->SetEncoding(m_Syntax->m_Encoding);
        return;
    }

    xm::EncodingID enc=m_MadEdit->m_Encoding->GetEncoding();
    if (xm::EncodingManager::IsSimpleUnicodeEncoding(enc))
    {
        // use default encoding
        enc=xm::EncodingManager::Instance().NameToEncoding(defaultenc);
    }

    // use Encoding Detector
    enc = xm::DetectEncoding(buf, sz, enc, skip_utf8);

    m_MadEdit->SetEncoding(xm::EncodingManager::Instance().EncodingToName(enc));
}

//===========================================================================

/// Cut a file to @p size bytes (the file is created if it doesn't exist).
/// 將檔案截斷為 @p size 個位元組（檔案不存在時會建立）。
bool TruncateFile(const wxString &filename, wxFileOffset size)
{
#ifdef __WXMSW__

    HANDLE handle = CreateFile(filename.c_str(),      // file to open
                               GENERIC_WRITE,         // open for writing
                               0,                     // do not share
                               nullptr,               // default security
                               OPEN_ALWAYS,           // open the file, if not exist then create it
                               FILE_ATTRIBUTE_NORMAL, // normal file
                               NULL);

    if(handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    LARGE_INTEGER oldsize;
    //if(GetFileSizeEx(handle, &oldsize)==FALSE)

    oldsize.LowPart = GetFileSize(handle, (DWORD *) & oldsize.HighPart);
    if(oldsize.LowPart==INVALID_FILE_SIZE && GetLastError()!=NO_ERROR)
    {
        CloseHandle(handle);
        return false;
    }

    if(size==oldsize.QuadPart) // same size, do nothing
    {
        CloseHandle(handle);
        return true;
    }

    if(size>oldsize.QuadPart)
    {
        /**
        if(SetFileValidData(handle, size)==FALSE)
        {
            CloseHandle(handle);
            return false;
        }
        **/

        wxFileOffset s=size-oldsize.QuadPart;

        DWORD ret=SetFilePointer(handle, 0, nullptr, FILE_END);
        if(ret==INVALID_SET_FILE_POINTER && GetLastError()!=NO_ERROR)
        {
            CloseHandle(handle);
            return false;
        }

        static char *buf=nullptr;
        static vector<char> buffervector;
        if(buf==nullptr)
        {
            buffervector.resize(256*1024);
            buf=&buffervector[0];
            ZeroMemory(buf, 256*1024);
        }

        DWORD len=256*1024, wlen;

        do
        {
            if(len>s) len = DWORD(s);
            WriteFile(handle, buf, len, &wlen, nullptr);
        }
        while((s-=len)>0);

    }
    else    // less
    {
        oldsize.QuadPart=size;
        DWORD ret=SetFilePointer(handle, oldsize.LowPart, &oldsize.HighPart, FILE_BEGIN);
        if(ret==INVALID_SET_FILE_POINTER && GetLastError()!=NO_ERROR)
        {
            CloseHandle(handle);
            return false;
        }
    }

    bool ok= (SetEndOfFile(handle)!=FALSE);
    CloseHandle(handle);
    return ok;

#else

    int utf8test=MadFileNameIsUTF8(filename);
    MadConvFileName_WC2MB_UseLibc uselibc(utf8test<0);
    if(utf8test==0)
    {
        // create a new file
        wxFile f(filename, wxFile::write);
    }

    return 0==truncate( wxConvFile.cWX2MB(filename.c_str()), size );

#endif
}

/// Copy one block to @p data in 256 KB chunks. 以 256 KB 為單位把一個區塊複製到 @p data。
void MadLines::WriteBlockToData(MadOutData *data, const xm::BlockIterator &bit)
{
    wxASSERT(data!=nullptr);

    size_t bs = BUFFER_SIZE;
    wxFileOffset size = bit->m_Size;
    wxFileOffset pos = bit->m_Pos;

    do
    {
        if(BUFFER_SIZE > size)
            bs = size_t(size);

        bit->m_Data->Get(pos, m_WriteBuffer, bs);
        pos += bs;

        data->Put(m_WriteBuffer, bs);
    }
    while((size -= bs) > 0);
}

void MadLines::WriteToFile(wxFile &file, MadFileData *oldfd, MadFileData *newfd)
{
    if(m_Size > 0)
    {
        if(m_WriteBuffer == nullptr)
        {
            m_WriteBufferVector.resize(BUFFER_SIZE);
            m_WriteBuffer = &m_WriteBufferVector[0];
        }

        MadLineIterator lit = m_LineList.begin();
        wxFileOffset filepos=0;

        do
        {
            if(lit->m_Size != 0)
            {
                xm::BlockIterator bit=lit->m_Blocks.begin();
                size_t count=lit->m_Blocks.size();
                do
                {
                    size_t bs = BUFFER_SIZE;
                    wxFileOffset size = bit->m_Size;
                    wxFileOffset pos = bit->m_Pos;

                    do
                    {
                        if(BUFFER_SIZE > size)
                            bs = size_t(size);

                        bit->m_Data->Get(pos, m_WriteBuffer, bs);
                        pos += bs;

                        file.Write(m_WriteBuffer, bs);
                    }
                    while((size -= bs) > 0);

                    if(bit->m_Data == oldfd)
                    {
                        bit->m_Data = newfd;
                        bit->m_Pos = filepos;
                    }
                    filepos+=bit->m_Size;

                    ++bit;
                }
                while(--count != 0);
            }
        }
        while(++lit != m_LineList.end());
    }
}

/**
 * Walk the blocks in file order. A block already at its final position in
 * the file needs no writing. Otherwise the data of the file between the
 * write position and the block's source may be overwritten before it is
 * read, so it must fit into a temporary file; the largest such amount is
 * returned. The caller checks that the temp directory has this much space.
 * 依檔案順序走訪各區塊。已經位於檔案最終位置的區塊不需寫入；否則，寫入位置
 * 與區塊來源之間的檔案資料可能在被讀取之前就被覆寫，因此必須先放進暫存檔。
 * 傳回所需的最大量，由呼叫端檢查暫存目錄是否有足夠空間。
 */
wxFileOffset MadLines::GetMaxTempSize(const wxString &filename)
{
    if(m_FileData==nullptr || filename!=m_Name || m_Size==0)
        return 0;

    wxFileOffset maxsize=0, temppos=0, tempsize=0, filepos=0;
    wxFileOffset writable_size=0, writepos=0;

    MadLineIterator write_lit;
    xm::BlockIterator write_bit, write_bitend;

    MadLineIterator file_lit;
    xm::BlockIterator file_bit, file_bitend;

    bool file_lit_not_set=true, ignore_overlap=false;

    write_lit=m_LineList.begin();
    write_bit=write_lit->m_Blocks.begin();
    write_bitend=write_lit->m_Blocks.end();

    do  // per block
    {
        // find the block that must write back to file
        while(writable_size==0 && write_bit->m_Data == m_FileData &&
              write_bit->m_Pos  == writepos )
        {
            // this block is not necessary to write back
            writepos+=write_bit->m_Size;
            file_lit_not_set=true;

            if(++write_bit == write_bitend)
            {
                if(writepos==m_Size) // end of file
                    break;

                wxASSERT(writepos<m_Size);

                ++write_lit;
                write_bit=write_lit->m_Blocks.begin();
                write_bitend=write_lit->m_Blocks.end();
            }
        }

        if(writepos==m_Size) // end of file
            break;

        // make sure that writable_size >= write_bit->m_Size
        if(writable_size < write_bit->m_Size)
        {
            if(file_lit_not_set)
            {
                file_lit=write_lit;
                file_bit=write_bit;
                file_bitend=write_bitend;
                file_lit_not_set=false;
                ignore_overlap=false;
            }

            do
            {
                if(file_bit->m_Data==m_FileData)
                {
                    filepos=file_bit->m_Pos;

                    if(ignore_overlap==false)
                    {
                        ignore_overlap=true;

                        wxFileOffset overlap_size= file_bit->m_Pos - (writepos+writable_size);
                        if( (writable_size+=overlap_size) >= write_bit->m_Size )
                        {
                            break;
                        }
                    }

                    // move the block to tempdata

                    file_bit->m_Data=nullptr; // temp data

                    tempsize+=file_bit->m_Size;
                    writable_size+=file_bit->m_Size;

                    if(tempsize>maxsize)
                    {
                        maxsize=tempsize;
                    }

                }

                ignore_overlap=false;

                // to next block
                if(++file_bit==file_bitend)
                {
                    if(++file_lit != m_LineList.end() && file_lit->m_Size!=0)
                    {
                        file_bit=file_lit->m_Blocks.begin();
                        file_bitend=file_lit->m_Blocks.end();
                    }
                    else // at end of file
                    {
                        writable_size+=m_Size-(writepos+writable_size);
                        wxASSERT(writable_size >= write_bit->m_Size);
                    }

                }

            }
            while(writable_size < write_bit->m_Size);
        }

        // write the block to file

        if(write_bit->m_Data==m_FileData)
        {
            if(file_lit_not_set==false && write_bit->m_Pos >= filepos)
            {
                file_lit_not_set=true;
            }
        }
        else if(write_bit->m_Data==nullptr)  // this block is in the tempdata
        {
            write_bit->m_Data=m_FileData;

            temppos+=write_bit->m_Size;
            tempsize-=write_bit->m_Size;

            wxASSERT(tempsize>=0);

            if(tempsize==0)
            {
                temppos=0;
            }
        }

        writepos+=write_bit->m_Size;
        writable_size-=write_bit->m_Size;

        if(file_lit_not_set==false && writable_size==0 && tempsize==0)
        {
            file_lit_not_set=true;
        }

        // to next block
        if(++write_bit == write_bitend)
        {
            if(writepos==m_Size) // end of file
                break;

            wxASSERT(writepos<m_Size);

            ++write_lit;
            write_bit=write_lit->m_Blocks.begin();
            write_bitend=write_lit->m_Blocks.end();
        }

    }
    while(writepos<m_Size);

    wxASSERT(tempsize==0 && writable_size>=0);

    return maxsize;
}

void MadLines::DetectSyntax(const wxString &filename)
{
    size_t sz = 0;
    wxByte buf[wxm::FIRSTLINE_SYNTAXPATTEN_MAXLEN] = {'\0'};
    if (!m_LineList.empty())
    {
        MadLine& line = m_LineList.front();
        sz = std::min(wxm::FIRSTLINE_SYNTAXPATTEN_MAXLEN, (size_t)line.m_Size);
        line.Get(0, buf, sz);
    }

    boost::scoped_ptr<MadSyntax> tmp_Syntax(GetFileSyntax(filename, buf, (int)sz));
    if(tmp_Syntax->GetTitle() != m_Syntax->GetTitle())
        m_MadEdit->SetSyntax(tmp_Syntax->GetTitle());
}

/**
 * Three cases 三種情況:
 *  - new file: write all lines 新檔案：寫入所有行;
 *  - another file: write all lines to it, then use it as the file data
 *    另一個檔案：寫入所有行後，改用它作為檔案資料;
 *  - the same file: write the changed blocks back in place, using a temp
 *    file for data that would be overwritten, then truncate
 *    同一個檔案：原地寫回有變動的區塊，會被覆寫的資料先移到暫存檔，最後截斷檔案。
 */
bool MadLines::SaveToFile(const wxString& filename, const wxString& tempdir)
{
    if (!m_manual)
        DetectSyntax(filename);

    if(m_FileData == nullptr)
    {
        int utf8test=MadFileNameIsUTF8(filename);
#ifndef __WXMSW__
        if(utf8test==0) // not found
        {
            // test parent dir
            wxFileName fn(filename);
            utf8test=MadDirExists(fn.GetPath(wxPATH_GET_VOLUME));
        }
#endif
        MadConvFileName_WC2MB_UseLibc uselibc(utf8test<0);

        wxFile file(filename, wxFile::write);
        if(!file.IsOpened())
        {
            return false;   // open error;
        }

        wxFileOffset filesize=file.SeekEnd(0);

        file.Seek(0);
        WriteToFile(file, nullptr, nullptr);
        file.Close();

        if(filesize>m_Size)
        {
            TruncateFile(filename, m_Size);
        }

        if(filename != m_Name)
        {
            m_Name = filename;
            m_ReadOnly = false;
        }

        return true;
    }

    if(filename != m_Name) // save to another file
    {
        int utf8test=MadFileNameIsUTF8(filename);
        bool createnew=false;
        if(utf8test==0) // not found
        {
#ifndef __WXMSW__
            // test parent dir
            wxFileName fn(filename);
            utf8test=MadDirExists(fn.GetPath(wxPATH_GET_VOLUME));
#endif
            createnew=true;
        }
        MadConvFileName_WC2MB_UseLibc uselibc(utf8test<0);

        if(createnew)
        {
            // create it
            wxFile file(filename, wxFile::write);
        }

        MadFileData *fd = new MadFileData(filename);

        if(!fd->OpenSuccess() || fd->IsReadOnly())
        {
            delete fd;
            return false;
        }

        wxFileOffset filesize=fd->m_File.SeekEnd(0);

        fd->m_File.Seek(0);
        WriteToFile(fd->m_File, m_FileData, fd);    // replace old fd by new fd

        if(filesize>m_Size)
        {
            fd->m_File.Close();
            TruncateFile(filename, m_Size); // truncate the file
            fd->OpenFile();                 // reopen the file
        }

        fd->m_Size=m_Size;
        fd->m_Buf1Pos = -1;
        fd->m_Buf2Pos = -1;

        delete m_FileData;
        m_FileData=fd;

        m_Name=filename;
        m_ReadOnly=false;

        return true;
    }


    // write back to the same file

    if(m_ReadOnly) return false;

    if(m_Size==0)
    {
        if(m_FileData->m_File.SeekEnd(0)!=0)
        {
            m_FileData->m_File.Close();
            TruncateFile(filename, m_Size); // truncate the file
            m_FileData->OpenFile();         // reopen the file
            m_FileData->m_Buf1Pos = -1;
            m_FileData->m_Buf2Pos = -1;
        }
        return true;
    }

    if(m_WriteBuffer == nullptr)
    {
        m_WriteBufferVector.resize(BUFFER_SIZE);
        m_WriteBuffer = &m_WriteBufferVector[0];
    }

    MadConvFileName_WC2MB_UseLibc uselibc(MadFileNameIsUTF8(filename)<0);

    wxString tempfilename;

    if(!tempdir.IsEmpty())
    {
        wxFileName fn(filename);
        tempfilename=tempdir+fn.GetFullName()+wxT(".wxDEdit.tmp");

        int id=0;
        while(wxFileExists(tempfilename + wxString::Format(wxT("%d"), id))) ++id;
        tempfilename<<id;   // append "id"
    }

    MadFileData *tempfiledata=nullptr;
    MadMemData *tempmemdata=nullptr;
    MadInData *tempindata=nullptr;
    MadOutData *tempoutdata=nullptr;

#ifdef _DEBUG
    wxFileOffset maxsize=0;
#endif

    wxFileOffset temppos=0, tempsize=0, filepos=0;
    wxFileOffset writable_size=0, writepos=0;

    MadLineIterator write_lit;
    xm::BlockIterator write_bit, write_bitend;

    MadLineIterator file_lit;
    xm::BlockIterator file_bit, file_bitend;

    bool file_lit_not_set=true, ignore_overlap=false;

    write_lit=m_LineList.begin();
    write_bit=write_lit->m_Blocks.begin();
    write_bitend=write_lit->m_Blocks.end();

    do  // per block
    {
        // find the block that must write back to file
        while(writable_size==0 && write_bit->m_Data == m_FileData &&
              write_bit->m_Pos  == writepos )
        {
            // this block is not necessary for writing back
            writepos+=write_bit->m_Size;
            file_lit_not_set=true;

            if(++write_bit == write_bitend)
            {
                if(writepos==m_Size) // end of file
                    break;

                wxASSERT(writepos<m_Size);

                ++write_lit;
                write_bit=write_lit->m_Blocks.begin();
                write_bitend=write_lit->m_Blocks.end();
            }
        }

        if(writepos==m_Size) // end of file
            break;

        // make sure that writable_size >= write_bit->m_Size
        if(writable_size < write_bit->m_Size)
        {
            if(file_lit_not_set)
            {
                file_lit=write_lit;
                file_bit=write_bit;
                file_bitend=write_bitend;
                file_lit_not_set=false;
                ignore_overlap=false;
            }

            do
            {
                if(file_bit->m_Data==m_FileData)
                {
                    filepos=file_bit->m_Pos;

                    if(ignore_overlap==false)
                    {
                        ignore_overlap=true;

                        wxFileOffset overlap_size= file_bit->m_Pos - (writepos+writable_size);
                        if( (writable_size+=overlap_size) >= write_bit->m_Size )
                        {
                            break;
                        }
                    }

                    // move the block to tempdata
                    if(tempoutdata==nullptr)
                    {
                        if(tempfilename.IsEmpty())
                        {
                            tempmemdata=new MadMemData();

                            tempoutdata=tempmemdata;
                            tempindata=tempmemdata;
                        }
                        else
                        {
                            wxFile tf(tempfilename, wxFile::write);
                            tf.Close();
                            tempfiledata=new MadFileData(tempfilename);

                            tempoutdata=tempfiledata;
                            tempindata=tempfiledata;
                        }
                    }

                    wxFileOffset pos0=temppos+tempsize;

                    if(tempfiledata!=nullptr)
                    {
                        tempfiledata->m_SavePos=pos0;
                    }
                    else
                    {
                        wxASSERT(pos0 <= wxFileOffset(tempmemdata->m_Buffers.size() * BUFFER_SIZE));
                        tempmemdata->m_Size=pos0;
                    }
                    WriteBlockToData(tempoutdata, file_bit);

                    file_bit->m_Data=tempindata;
                    file_bit->m_Pos=pos0;


                    tempsize+=file_bit->m_Size;
                    writable_size+=file_bit->m_Size;

#ifdef _DEBUG
                    if(tempsize>maxsize)
                    {
                        maxsize=tempsize;
                    }
#endif
                }

                ignore_overlap=false;

                // to next block
                if(++file_bit==file_bitend)
                {
                    if(++file_lit != m_LineList.end() && file_lit->m_Size!=0)
                    {
                        file_bit=file_lit->m_Blocks.begin();
                        file_bitend=file_lit->m_Blocks.end();
                    }
                    else // at end of file
                    {
                        writable_size+=m_Size-(writepos+writable_size);
                        wxASSERT(writable_size >= write_bit->m_Size);
                    }

                }

            }
            while(writable_size < write_bit->m_Size);
        }

        // write the block to file
        m_FileData->m_SavePos=writepos;
        WriteBlockToData(m_FileData, write_bit);

        if(write_bit->m_Data==m_FileData)
        {
            if(file_lit_not_set==false && write_bit->m_Pos >= filepos)
            {
                file_lit_not_set=true;
            }

            write_bit->m_Pos=writepos;
        }
        else if(write_bit->m_Data==tempindata) // this block is in the tempdata
        {
            write_bit->m_Data=m_FileData;
            write_bit->m_Pos=writepos;


            temppos+=write_bit->m_Size;
            tempsize-=write_bit->m_Size;

            wxASSERT(tempsize>=0);

            if(tempsize==0)
            {
                temppos=0;

                if(tempmemdata!=nullptr)
                {
                    tempmemdata->Reset();
                }
            }
        }

        writepos+=write_bit->m_Size;
        writable_size-=write_bit->m_Size;

        if(file_lit_not_set==false && writable_size==0 && tempsize==0)
        {
            file_lit_not_set=true;
        }

        // to next block
        if(++write_bit == write_bitend)
        {
            if(writepos==m_Size) // end of file
                break;

            wxASSERT(writepos<m_Size);

            ++write_lit;
            write_bit=write_lit->m_Blocks.begin();
            write_bitend=write_lit->m_Blocks.end();
        }

    }
    while(writepos<m_Size);

    wxASSERT(tempsize==0 && writable_size>=0);

//#ifdef _DEBUG
//    maxsize += 0;
//#endif

    if(m_FileData->m_Size > m_Size)
    {
        m_FileData->m_File.Close();
        TruncateFile(filename, m_Size);     // truncate the file
        m_FileData->OpenFile();             // reopen the file
    }

    m_FileData->m_Size=m_Size;
    m_FileData->m_Buf1Pos=-1;
    m_FileData->m_Buf2Pos=-1;

    if(tempmemdata!=nullptr)
    {
        delete tempmemdata;
    }
    else if(tempfiledata!=nullptr)
    {
        delete tempfiledata;
        wxRemoveFile(tempfilename);
    }

    return true;
}

MadLineList::MadLineList()
{
}

// Toggle bookmark from given position.
// If there is a bookmark on the given position, remove it. If there is not, add it.
/// (The bookmark list is kept sorted by line order.) （書籤清單依行的順序排序。）
void MadLineList::ToggleBookmark(MadLineIterator position)
{
    if ( m_BookmarkList.empty() )
    {
        m_BookmarkList.push_front( position );
        return;
    }

    MadBookmarkIterator bmkIter = find( m_BookmarkList.begin(), m_BookmarkList.end(), position );
    if ( bmkIter != m_BookmarkList.end() )
    {
        m_BookmarkList.erase( bmkIter );   // we remove this bookmark
        return;
    }

    // we keep the bookmarks sorted, we have to find out where to insert the new one

    bmkIter = m_BookmarkList.begin();
    MadLineIterator bookmark = *bmkIter;
    MadLineIterator iter;

    for ( iter = begin(); iter != end(); iter++ )
    {
        if ( iter == position )
            break;

        if ( iter == bookmark )
        {
            if ( ++bmkIter == m_BookmarkList.end() )
                break;
            bookmark = *bmkIter;
        }
    }

    wxASSERT( iter != end() );
    m_BookmarkList.insert( bmkIter, position );
}

void MadLineList::ClearAllBookmarks()
{
    m_BookmarkList.clear();
}

// Return line number, or -1 if there are no bookmars.
//
int MadLineList::GetNextBookmark( MadLineIterator position )
{
    if ( m_BookmarkList.empty() )
        return -1;

    int lineNumFirstBmk = -1;
    int lineNum = 1;
    bool positionFound = false;

    MadBookmarkIterator bmkIter = m_BookmarkList.begin();
    MadLineIterator bookmark = *bmkIter;

    MadLineIterator iter;
    for ( iter = begin(); iter != end(); ++lineNum, ++iter )
    {
        if ( iter == bookmark )
        {
            if ( positionFound )
                break;   // we found the next bookmark

            if ( lineNumFirstBmk < 0 )
                lineNumFirstBmk = lineNum;

            if ( ++bmkIter == m_BookmarkList.end() )
                return lineNumFirstBmk; // no more bookmarks, we return the position of the first one

            bookmark = *bmkIter;
        }
        if ( iter == position )
            positionFound = true;
    }

    wxASSERT( iter != end() );  // this can be triggered if bookmark list is not sorted
    return lineNum;
}


// Return opposite line number (from the end to the beginning, i.e. the last line as N= 1),
// or -1 if there are no bookmars.
//
int MadLineList::GetPreviousBookmark( MadLineIterator position )
{
    if ( m_BookmarkList.empty() )
        return -1;

    int lineNumFirstBmk = -1;
    int lineNum = 1;
    bool positionFound = false;

    list<MadLineIterator>::reverse_iterator bmkIter = m_BookmarkList.rbegin();
    MadLineIterator bookmark = *bmkIter;

    list<MadLine>::reverse_iterator iter;
    for ( iter = rbegin(); iter != rend(); ++lineNum, ++iter )
    {
        MadLineIterator frwiter = iter.base();
        --frwiter;

        if ( frwiter == bookmark )
        {
            if ( positionFound )
                break;   // we found the next bookmark

            if ( lineNumFirstBmk < 0 )
                lineNumFirstBmk = lineNum;

            if ( ++bmkIter == m_BookmarkList.rend() )
                return lineNumFirstBmk; // no more bookmarks, we return the position of the first one

            bookmark = *bmkIter;
        }
        if ( frwiter == position )
            positionFound = true;
    }

    wxASSERT( iter != rend() );  // this can be triggered if bookmark list is not sorted
    return lineNum;
}


MadLineIterator MadLineList::erase( MadLineIterator position )
{
    // using remove() is simpler, but we plan more sophisticated bookmars later
    MadBookmarkIterator found = find( m_BookmarkList.begin(), m_BookmarkList.end(), position );
    if ( found != m_BookmarkList.end() )
        m_BookmarkList.erase( found );

    return list<MadLine>::erase( position );
}


bool MadLineList::Bookmarked( MadLineIterator position )
{
    MadBookmarkIterator found = find( m_BookmarkList.begin(), m_BookmarkList.end(), position );
    return found != m_BookmarkList.end();
}

LineNumberList MadLineList::SaveBookmarkLineNumberList() const
{
    list<MadLineIterator>::const_iterator bmkIter = m_BookmarkList.begin();
    list<MadLineIterator>::const_iterator bmkEnd = m_BookmarkList.end();

    LineNumberList linenums;
    size_t linenum = 0;
    for(list<MadLine>::const_iterator iter = begin(); bmkIter!=bmkEnd && iter!=end(); ++iter)
    {
        ++linenum;

        if (*bmkIter != iter)
            continue;

        linenums.push_back(linenum);
        ++bmkIter;
    }

    return linenums;
}

void MadLineList::RestoreBookmarkByLineNumberList(const LineNumberList& linenums)
{
    if (linenums.empty())
        return;

    m_BookmarkList.clear();

    size_t max_bmklinenum = *(linenums.rbegin());
    size_t linenum = 0;
    size_t i = 0;
    for(MadLineIterator iter = begin(); linenum<max_bmklinenum && iter!=end(); ++iter)
    {
        ++linenum;
        if (linenum < linenums[i])
            continue;

        m_BookmarkList.push_back(iter);
        ++i;
    }
}
