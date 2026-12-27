///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4 expandtab
// Name:        wxmedit_app.cpp
// Description:
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxmedit_app.cpp
 * @brief Program start: command line, single instance, configuration,
 *        language, UI theme, fonts, the main window and reopening files.
 *        程式啟動：命令列、單一執行個體、設定檔、介面語言、佈景主題、字型、
 *        主視窗，以及重新開啟上次的檔案。
 */
#include "wxmedit_app.h"
#include <cstdio>
#include "xm/cxx11.h"
#include "wxmedit_frame.h"
#include "mad_utils.h"
#include "wxm/utils.h"
#include "wxm/update.h"
#include "xm/remote.h"
#include "dialog/wxmedit_options_dialog.h"

#include "wxmedit/wxmedit.h"
#include "wxm/edit/inframe.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/filename.h>
#include <wx/fileconf.h>
#include <wx/image.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#ifdef __WXGTK__
# include <wx/log.h>
# include <gio/gio.h>
# include <gtk/gtk.h>
#endif // __WXGTK__


IMPLEMENT_APP(MadEditApp)


#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif

#ifdef __WXMSW__
HANDLE g_Mutex=NULL;
#endif

/// The locale for the user interface language. 使用者介面語言所使用的 locale。
wxLocale* g_locale = new wxLocale();
extern wxm::InFrameWXMEdit* g_active_wxmedit;

bool g_DoNotSaveSettings = false;
bool g_regex_dot_match_newline = false;
bool g_ResetAllKeys = false;

const wxChar *g_LanguageString[]=
{
    wxT("System Default"),
    wxT("\u7B80\u4F53\u4E2D\u6587 (Chinese Simplified)"),
    wxT("\u6B63\u9AD4\u4E2D\u6587 (Chinese Traditional)"),
    wxT("English"),
    wxT("Fran\u00E7ais (French)"),
    wxT("Deutsch (German)"),
    wxT("Italiano (Italian)"),
    wxT("\u65E5\u672C\u8A9E (Japanese)"),
    wxT("polski (Polish)"),
    wxT("\u0420\u0443\u0441\u0441\u043a\u0438\u0439 (Russian)"),
    wxT("Espa\u00F1ol (Spanish)"),
    wxT("தமிழ் (Tamil)"),
};
int g_LanguageValue[]=
{
    wxLANGUAGE_DEFAULT,
    wxLANGUAGE_CHINESE_SIMPLIFIED,
    wxLANGUAGE_CHINESE_TRADITIONAL,
    wxLANGUAGE_ENGLISH_US,
    wxLANGUAGE_FRENCH,
    wxLANGUAGE_GERMAN,
    wxLANGUAGE_ITALIAN,
    wxLANGUAGE_JAPANESE,
    wxLANGUAGE_POLISH,
    wxLANGUAGE_RUSSIAN,
    wxLANGUAGE_SPANISH,
    wxLANGUAGE_TAMIL,
};
extern const size_t g_LanguageCount = sizeof(g_LanguageValue)/sizeof(int);

#ifdef __WXGTK__

// User interface theme: 0 = follow the system, 1 = light, 2 = dark (default, like the editor).
// Must be applied before any window is created.
// 介面佈景主題：0 = 跟隨系統，1 = 淺色，2 = 深色（預設，與編輯器一致）。
// 必須在建立任何視窗之前套用。
static void ApplyGtkUITheme(long theme)
{
    if (theme != 1 && theme != 2)
        return;

    GtkSettings* settings = gtk_settings_get_default();
    if (settings == nullptr)
        return;

    // use the base theme ("Yaru-dark" -> "Yaru") and choose its variant
    // 使用基本佈景主題（"Yaru-dark" → "Yaru"）並選擇其深淺變化
    gchar* name = nullptr;
    g_object_get(settings, "gtk-theme-name", &name, nullptr);
    if (name != nullptr)
    {
        wxString base = wxString::FromUTF8(name);
        g_free(name);
        static const wxChar* suffixes[] = { wxT("-dark"), wxT("-Dark"), wxT("_dark"), wxT(":dark") };
        for (size_t i = 0; i < WXSIZEOF(suffixes); ++i)
        {
            if (base.EndsWith(suffixes[i], &base))
            {
                g_object_set(settings, "gtk-theme-name", (const char*)base.utf8_str(), nullptr);
                break;
            }
        }
    }
    g_object_set(settings, "gtk-application-prefer-dark-theme", theme == 2 ? TRUE : FALSE, nullptr);
}

GApplication *g_app;

void on_activate(GApplication* application)
{
    wxLogTrace(wxT("wxDEdit activated%s\n"), wxT(""));
}

/// GTK single instance: files opened by a second start are sent here. GTK 單一執行個體：第二次啟動時要開啟的檔案會送到這裡。
void on_files_open(GApplication* application, GFile** files, gint n_files, const gchar *hint)
{
    wxString wxs;
    for (gint i = 0; i < n_files; i++)
    {
        gchar *path = g_file_get_path(files[i]);
        wxs += (const wxChar*) wxConvUTF8.cMB2WX(path);
        wxs += wxT('|');
        g_free (path);
    }

    wxLogTrace(wxT("wxDEdit receive open files: %s\n"), wxs);
    OnReceiveMessage(wxs.data(), wxs.length());
}

#endif // __WXGTK__


/// At exit: save the key bindings and the version, save and free the font width caches, delete the config.
/// 結束時：儲存快速鍵綁定與版本，儲存並釋放字型寬度快取，刪除設定物件。
void DeleteConfig()
{
    if(!g_DoNotSaveSettings)
    {
        wxFileConfig *cfg=(wxFileConfig *)wxFileConfig::Get(false);

        if(g_ResetAllKeys)
        {
            cfg->DeleteGroup(wxT("/KeyBindings"));
        }
        else
        {
            // save MadEdit::KeyBindings
            // 儲存 MadEdit 的快速鍵綁定
            cfg->SetPath(wxT("/KeyBindings"));
            MadEdit::ms_KeyBindings.SaveToConfig(cfg);
        }

        cfg->Write(wxT("/wxMEdit/LastRunVersion"), wxT(WXMEDIT_VERSION));

        delete cfg;
    }

    MadEdit::ms_KeyBindings.FreeCommandTextMap();

    FontWidthManager::Save();
    FontWidthManager::FreeMem();

    wxFileConfig::Set(nullptr);
}

/// Windows: send the file list to a running instance (WM_COPYDATA); true if sent.
/// Windows：將檔案清單送給已在執行的執行個體（WM_COPYDATA）；已送出時傳回 true。
bool OpenFilesInPrevInst(const wxString& flist, int argc, wxChar** argv)
{
#ifdef __WXMSW__
    g_Mutex = CreateMutex(NULL, true, wxT("wxDEdit_App"));
    if(GetLastError() != ERROR_ALREADY_EXISTS)
        return false;

// class name of MadEditFrame
#if wxMAJOR_VERSION == 2
# define WX_CANVAS_CLASS_NAME_NR wxT("wxWindowClassNR")
#else
# define WX_CANVAS_CLASS_NAME_NR wxT("wxWindowNR")
#endif

    wxChar title[256]={0};
    HWND prevapp = ::FindWindowEx(NULL, NULL, WX_CANVAS_CLASS_NAME_NR, nullptr);
    // find WX_CANVAS_CLASS_NAME_NR
    for(;;)
    {
        if(prevapp)
        {
            int len = ::GetWindowText(prevapp, title, 256);
            if(len>=8 && title[len-1]==wxT(' '))    // last wchar is space?
            {
                title[7]=0;
                if(lstrcmp(title, wxT("wxDEdit"))==0) // compare first 7 wchars
                    break;
            }
        }
        else
        {
            Sleep(50);
        }
        prevapp =::FindWindowEx(NULL, prevapp, WX_CANVAS_CLASS_NAME_NR, nullptr);
    }

    if(prevapp == NULL)
        return false;

   // send msg to the previous instance
   // 傳送訊息給先前的執行個體
    WINDOWPLACEMENT wp;
    wp.length=sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(prevapp, &wp);
    if(wp.showCmd!=SW_SHOWMINIMIZED)
    {
        ::SetForegroundWindow(prevapp);
    }

    COPYDATASTRUCT cds =
    {
        (ULONG_PTR)prevapp,
        DWORD((flist.length()+1)*sizeof(wxChar)),
        (PVOID)(const wxChar*)flist.c_str()
    };

    ::SendMessage(prevapp, WM_COPYDATA, 0, (LPARAM) &cds);

    g_DoNotSaveSettings = true;
    DeleteConfig();

    return true;
#elif defined(__WXGTK__)
    g_app = g_application_new("io.github.denir_li.wxdedit", G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(g_app, "activate", G_CALLBACK (on_activate), nullptr);
    g_signal_connect(g_app, "open", G_CALLBACK (on_files_open), nullptr);

    GError* error = nullptr;
    g_application_register(g_app, nullptr, &error);
    if (error != nullptr)
        g_printerr("g_application_register error: %s\n", error->message);
    gboolean r1 = g_application_get_is_remote(g_app);

    if (error == nullptr && r1 == FALSE)
        return false;

    std::vector<wxCharBuffer> buffers;
    std::vector<const char*> mb_argv;
    for (int i=0; i<argc; ++i)
    {
        buffers.push_back(wxConvUTF8.cWX2MB(argv[i]));
        mb_argv.push_back((const char*) buffers[i]);
    }
    g_application_run(g_app, argc, const_cast<char**>(mb_argv.data()));

    g_DoNotSaveSettings = true;
    DeleteConfig();
    return true;
#else // not supported
    return false;
#endif
}

#if wxDEBUG_LEVEL > 0 && !defined(_DEBUG)
/// (v2.0.1) wxWidgets assertions go to stderr instead of a dialog (see OnInit()).
/// （v2.0.1）wxWidgets 的 assert 訊息輸出到 stderr，而不是顯示對話盒（參見 OnInit()）。
static void WXMAssertToStderr(const wxString& file, int line, const wxString& func,
                              const wxString& cond, const wxString& msg)
{
    wxString s = wxString::Format(wxT("wxDEdit: assertion \"%s\" failed in %s() at %s:%d"),
                                  cond, func, file, line);
    if (!msg.IsEmpty())
        s << wxT(": ") << msg;
    fprintf(stderr, "%s\n", (const char*)s.utf8_str());
}
#endif

/// Program start (see the file description). 程式啟動（參見檔案說明）。
bool MadEditApp::OnInit()
{
    xm::EncodingManager::PreInit();

#if wxDEBUG_LEVEL > 0 && !defined(_DEBUG)
    // a failed assertion of wxWidgets must not show a dialog: inside the event
    // loop that waits for the clipboard (e.g. pasting from LibreOffice), only
    // clipboard events are processed, so the dialog could neither be drawn nor
    // closed and wxDEdit would hang; the message goes to the terminal instead
    // wxWidgets 的 assert 失敗不可顯示對話盒：在等待剪貼簿的事件迴圈中（例如從
    // LibreOffice 貼上時）只會處理剪貼簿事件，對話盒既無法繪製也無法關閉，
    // wxDEdit 會因此卡住；因此改把訊息輸出到終端機
    wxSetAssertHandler(WXMAssertToStderr);
#endif

    // the toolbar and menu icons are PNG data (wxm/toolbar_icons.h)
    // 工具列與選單圖示為 PNG 資料（wxm/toolbar_icons.h）
    if (wxImage::FindHandler(wxBITMAP_TYPE_PNG) == nullptr)
        wxImage::AddHandler(new wxPNGHandler);

    xm::RemoteAccessInit();

    // fixed application name: configuration in ~/.wxdedit (or %APPDATA%\wxdedit)
    // regardless of the executable file name, separated from wxMEdit
    // 固定的應用程式名稱：不論執行檔名稱為何，設定檔都在 ~/.wxdedit（或
    // %APPDATA%\wxdedit），與 wxMEdit 分開
    SetAppName(wxT("wxdedit"));
    wxm::AppPath::Instance().Init(GetAppName());

    // parse commandline to filelist
    // 將命令列解析成檔案清單
    wxm::FileList filelist;
    for(int i=1; i<argc; i++)
    {
        wxFileName filename(argv[i]);
        filename.MakeAbsolute();
        filelist.Append(filename.GetFullPath());
    }

    // init wxConfig
    // 初始化 wxConfig
    wxFileConfig *cfg=new wxFileConfig(wxEmptyString, wxEmptyString, wxm::AppPath::Instance().ConfigPath(), 
                                       wxEmptyString, wxCONFIG_USE_RELATIVE_PATH|wxCONFIG_USE_NO_ESCAPE_CHARACTERS);
    cfg->SetExpandEnvVars(false);
    cfg->SetRecordDefaults(true);
    wxFileConfig::Set(cfg);

    bool bSingleInstance=true;
    cfg->Read(wxT("/wxMEdit/SingleInstance"), &bSingleInstance, true);

    // check SingleInstance and send filelist to previous instance
    // 檢查單一執行個體設定，並把檔案清單送給先前的執行個體
    if(bSingleInstance && OpenFilesInPrevInst(filelist.String(), argc, argv))
        return false;

#ifdef __WXGTK__
    GtkSettings* gtk_settings = gtk_settings_get_default();
    g_object_set(gtk_settings, "gtk-menu-images", TRUE, nullptr);
    g_object_set(gtk_settings, "gtk-button-images", TRUE, nullptr);

    bool bDisableWarningMessage = true;
    cfg->Read(wxT("/wxMEdit/DisableWarningMessage"), &bDisableWarningMessage, true);
    if(bDisableWarningMessage)
    {
        // redirect "IPP request failed" message to /dev/null
        // 將 "IPP request failed" 訊息導向 /dev/null
        int fdnull = open ("/dev/null", O_WRONLY, 0);
        if(fdnull >= 0)
        {
            dup2(fdnull, STDERR_FILENO);
        }
    }
#endif


#if defined(__WXGTK__) || (defined(__WXMSW__) && wxCHECK_VERSION(3, 3, 0))
    // user interface theme: 0 = follow the system, 1 = light, 2 = dark (default)
    // 介面佈景主題：0 = 跟隨系統，1 = 淺色，2 = 深色（預設）
    long uitheme = 2;
    cfg->Read(wxT("/wxMEdit/UITheme"), &uitheme, 2);
# ifdef __WXGTK__
    ApplyGtkUITheme(uitheme);
# else
    // unofficial dark mode of wxWidgets 3.3 (Windows 10 or later); before any window is created
    // wxWidgets 3.3 的非正式深色模式（Windows 10 以上）；須在建立任何視窗之前設定
    if (uitheme == 2)
        MSWEnableDarkMode(DarkMode_Always);
    else if (uitheme == 0)
        MSWEnableDarkMode(DarkMode_Auto);
# endif
#endif

    // init locale
    // 初始化介面語言
    wxString strlang;
    cfg->Read(wxT("/wxMEdit/Language"), &strlang);
    int lang=g_LanguageValue[0];
    if(!strlang.IsEmpty())
    {
        strlang.MakeLower();
        for(size_t idx=1; idx<g_LanguageCount; idx++)
        {
            if(strlang == wxString(g_LanguageString[idx]).Lower())
            {
                lang=g_LanguageValue[idx];
                break;
            }
        }
    }

    wxm::AppPath& path = wxm::AppPath::Instance();
    g_locale->Init(lang);
    g_locale->AddCatalogLookupPathPrefix(wxT("./locale/"));
    g_locale->AddCatalogLookupPathPrefix(path.AppDir() + wxT("locale/"));
    if (path.AppDir() != path.HomeDir())
        g_locale->AddCatalogLookupPathPrefix(path.HomeDir() + wxT("locale/"));
#ifndef __WXMSW__
# ifdef DATA_DIR
    g_locale->AddCatalogLookupPathPrefix(wxT(DATA_DIR"/locale/"));
# endif
#endif

    g_locale->AddCatalog(wxT("wxdedit"));

    // set colors
    // 設定顏色
    wxm::SetL10nHtmlColors();

    wxm::UpdatePeriods::Instance().Initialize();

#if defined(__WXMSW__) || defined(__WXGTK__)
    bool maximize=false;
    cfg->Read(wxT("/wxMEdit/WindowMaximize"), &maximize, false);
#endif
    wxPoint pos=wxDefaultPosition;
    wxSize size;
    wxRect rect = wxGetClientDisplayRect(); // FIXME: multi-monitor
    size.x = std::min(rect.width, wxm::DEFAULT_WINDOW_WIDTH);
    size.y = std::min(rect.height, wxm::DEFAULT_WINDOW_HEIGHT);

    long x=0,y=0,w=0,h=0;
    cfg->Read(wxT("/wxMEdit/WindowLeft"), &x);
    cfg->Read(wxT("/wxMEdit/WindowTop"), &y);
    cfg->Read(wxT("/wxMEdit/WindowWidth"), &w);
    cfg->Read(wxT("/wxMEdit/WindowHeight"), &h);

    if(x+w>0 && y+h>0)
    //if(w>0 && h>0)
    {
        size.x=w;
        size.y=h;

        pos.x=x;
        pos.y=y;
    }

    // load FontWidth buffers
    // 載入字型寬度快取
    cfg->Read(wxT("/wxMEdit/FontWidthBufferMaxCount"), &FontWidthManager::MaxCount, 10);
    if(FontWidthManager::MaxCount < 4) FontWidthManager::MaxCount=4;
    else if(FontWidthManager::MaxCount>40) FontWidthManager::MaxCount=40;
    FontWidthManager::Init(wxm::AppPath::Instance().HomeDir());


    // create the main frame
    // 建立主視窗
    MadEditFrame *myFrame = new MadEditFrame(nullptr, 1 , wxEmptyString, pos, size);
    SetTopWindow(myFrame);

#if defined(__WXMSW__) || defined(__WXGTK__)
    if (maximize)
        myFrame->Maximize(true);
#endif

    myFrame->Show(true);

    wxm::AutoCheckUpdates(cfg);

    // reload files previously opened
    // 重新開啟上次開啟的檔案
    wxString files;
    cfg->Read(wxT("/wxMEdit/ReloadFilesList"), &files);
    files += filelist.String();

    if(!files.IsEmpty())
    {
        // use OnReceiveMessage() to open the files
        // 使用 OnReceiveMessage() 開啟這些檔案
        OnReceiveMessage(files.c_str(), (files.size()+1)*sizeof(wxChar));
    }

#ifdef __WXGTK__
# ifdef DATA_DIR
    wxString readmeDir = wxT(DATA_DIR "/doc/wxdedit/");
# else
    wxString readmeDir = wxT("/usr/share/doc/wxdedit/");
# endif
#else
    wxString readmeDir = wxm::AppPath::Instance().AppDir();
#endif
    // portable builds keep the README next to the executable
    // 免安裝版把 README 放在執行檔旁邊
    if (!wxFileExists(readmeDir + wxT("README.md")))
        readmeDir = wxm::AppPath::Instance().AppDir();
    // Show the Traditional Chinese README to zh_TW/zh_HK/zh_MO users when it exists.
    // 若存在正體中文 README，就顯示給 zh_TW／zh_HK／zh_MO 的使用者。
    wxString readmeFile = readmeDir + wxT("README.md");
    wxString localeName = g_locale->GetCanonicalName();
    if (localeName.StartsWith(wxT("zh_TW")) || localeName.StartsWith(wxT("zh_HK")) ||
        localeName.StartsWith(wxT("zh_MO")) || localeName.StartsWith(wxT("zh_Hant")))
    {
        wxString zhTW = readmeDir + wxT("README.zh-TW.md");
        if (wxFileExists(zhTW))
            readmeFile = zhTW;
    }

    wxString prevVersion;
    cfg->Read(wxT("/wxMEdit/LastRunVersion"), &prevVersion);
    std::string prevVerStr = (const char*)prevVersion.ToAscii();

    if (wxm::IsFirstNewer(WXMEDIT_VERSION, prevVerStr, true) && MadDirExists(readmeFile) == 0 && wxFileExists(readmeFile))
    {
        myFrame->OpenFile(readmeFile, true);

        // The README uses long lines (Markdown paragraphs): wrap it by the
        // window, but keep the user's default wrap mode for other files.
        // README 使用長行（Markdown 段落）：依視窗寬度換行，但其他檔案仍維持使用者
        // 預設的換行模式。
        if (g_active_wxmedit != nullptr)
        {
            wxString oldpath = cfg->GetPath();
            long wrapmode = wwmNoWrap;
            cfg->Read(wxT("/wxMEdit/WordWrapMode"), &wrapmode, (long)wwmNoWrap);
            g_active_wxmedit->SetWordWrapMode(wwmWrapByWindow);
            cfg->Write(wxT("/wxMEdit/WordWrapMode"), wrapmode);
            cfg->SetPath(oldpath);
        }
    }

    if(myFrame->OpenedFileCount()==0)
    {
        myFrame->OpenFile(wxEmptyString, false);
    }

    return true;
}

/// Program end (the settings were saved when the main window closed). 程式結束（設定已在主視窗關閉時儲存）。
int MadEditApp::OnExit()
{
    xm::RemoteAccessCleanup();

    // save settings in FrameClose();
    // 設定已在 FrameClose() 中儲存
    return 0;
}
