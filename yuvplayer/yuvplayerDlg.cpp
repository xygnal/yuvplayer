/*
 * Copyright (c) 2010, Tae-young Jung
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *    This product includes software developed by the <organization>.
 * 4. Neither the name of the <organization> nor the
 *    names of its contributors may be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY <COPYRIGHT HOLDER> ''AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL <COPYRIGHT HOLDER> BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// yuvplayerDlg.cpp : implementation file
//

#include "stdafx.h"
#include "yuvplayer.h"
#include "yuvplayerDlg.h"

#include "SizeDialog.h"
#include "SelectSizeDialog.h"
#include "GoDialog.h"

#include <math.h>
#include <io.h>
#include <sys/types.h>
#include <share.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include <shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")
#ifdef _OPENMP
#include <omp.h>
#endif

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

typedef struct
{
    wchar_t* string;

    int   width;
    int   height;

    UINT  size_id;

} size_info_t;

static const size_info_t size_info[] = {
    { L"3840x2160", 3840, 2160, ID_SIZE_2160P },
    { L"2160p", 3840, 2160, ID_SIZE_2160P },
    { L"1920x1080", 1920, 1080, ID_SIZE_1080P },
    { L"1080p", 1920, 1080, ID_SIZE_1080P },
    { L"1280x720", 1280, 720, ID_SIZE_720P },
    { L"720p", 1280, 720, ID_SIZE_720P },
    { L"960x540", 960, 540, ID_SIZE_540P },
    { L"540p", 960, 540, ID_SIZE_540P },
    { L"640x360", 640, 360, ID_SIZE_360P },
    { L"360p", 640, 360, ID_SIZE_360P },
    // end delimiter
    { NULL, 0, 0, 0 }
};

// CyuvplayerDlg dialog
CyuvplayerDlg::CyuvplayerDlg(CWnd* pParent /*=NULL*/)
    : CDialog(CyuvplayerDlg::IDD, pParent)
{
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);

    y = u = v = rgba = misc = segment = NULL;

    m_color = YUV420;
    m_sizeHdrFile = 0;
    m_sizeHdrFrame = 0;
    m_rateNum = 30000;
    m_rateDenom = 1001;
    m_mmTimer = 0;
    m_timerInterval = 0;
    QueryPerformanceFrequency(&m_qpcFreq);

    fd = -1;
    hFile = INVALID_HANDLE_VALUE;
    hMapping = NULL;
    pMapped = NULL;
    mappedSize = 0;
    ratio = 1.0;

    segment_option = 0;

    count = cur = 0;
    started = FALSE;

    filename = new wchar_t[MAX_PATH_LEN];
    wsprintf(filename, L"%s", L"YUV player");

    OpenGLView = new COpenGLView;
}

void CyuvplayerDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_SLIDER, m_slider);
    DDX_Control(pDX, IDC_VIEW, m_view);
}

BEGIN_MESSAGE_MAP(CyuvplayerDlg, CDialog)
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    //}}AFX_MSG_MAP
    ON_BN_CLICKED(IDC_OPEN, &CyuvplayerDlg::OnOpen)
    ON_COMMAND(ID_OPEN, &CyuvplayerDlg::OnOpen)
    ON_COMMAND(ID_FILE_RELOAD, &CyuvplayerDlg::OnFileReload)
    ON_COMMAND(ID_FILE_EXIT, &CyuvplayerDlg::OnFileExit)

    ON_COMMAND_RANGE(ID_SIZE_START,  ID_SIZE_END,  OnSizeChange)
    ON_COMMAND_RANGE(ID_COLOR_START, ID_COLOR_END, OnColor)
    ON_COMMAND_RANGE(ID_ZOOM_START,  ID_ZOOM_END,  OnZoom)
    ON_COMMAND_RANGE(ID_SEGMENT_START, ID_SEGMENT_END, OnSegment)

    ON_BN_CLICKED(IDC_REWIND, &CyuvplayerDlg::OnBnClickedRewind)
    ON_BN_CLICKED(IDC_PLAY, &CyuvplayerDlg::OnBnClickedPlay)
    ON_BN_CLICKED(IDC_STOP, &CyuvplayerDlg::OnBnClickedStop)
    ON_BN_CLICKED(IDC_FFORWARD, &CyuvplayerDlg::OnBnClickedFforward)

    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_WM_DROPFILES()
    ON_COMMAND(ID_FILE_GO, &CyuvplayerDlg::OnFileGo)
    ON_WM_CONTEXTMENU()
    ON_WM_HSCROLL()
    ON_COMMAND(ID_CMENU_SAVE_LUMINANCE, &CyuvplayerDlg::OnCmenuSaveLuminance)
    ON_COMMAND(ID_CMENU_SAVE_YUV444, &CyuvplayerDlg::OnCmenuSaveYuv444)
    ON_COMMAND(ID_CMENU_SAVE_YUV422, &CyuvplayerDlg::OnCmenuSaveYuv422)
    ON_COMMAND(ID_CMENU_SAVE_YUV420, &CyuvplayerDlg::OnCmenuSaveYuv420)
    ON_COMMAND(ID_CMENU_SAVE_RGB, &CyuvplayerDlg::OnCmenuSaveRgb)
    ON_MESSAGE(WM_POWERBROADCAST, &CyuvplayerDlg::OnPowerBroadcast)
END_MESSAGE_MAP()


// CyuvplayerDlg message handlers

BOOL CyuvplayerDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    // Set the icon for this dialog.  The framework does this automatically
    //  when the application's main window is not a dialog
    SetIcon(m_hIcon, TRUE);            // Set big icon
    SetIcon(m_hIcon, FALSE);        // Set small icon

    CRect rect;

    m_view.GetWindowRect(rect);
    ScreenToClient(rect);

    OpenGLView->Create(NULL,NULL,WS_CHILD|WS_CLIPSIBLINGS|WS_CLIPCHILDREN|WS_VISIBLE, rect, this, 0);

    menu = GetMenu();
    DragAcceptFiles();

    // TODO: Add extra initialization here
    m_open_btn.AutoLoad( IDC_OPEN, this );
    m_rewind_btn.AutoLoad( IDC_REWIND, this );
    m_play_btn.AutoLoad( IDC_PLAY, this );
    m_stop_btn.AutoLoad( IDC_STOP, this );
    m_fforward_btn.AutoLoad( IDC_FFORWARD, this );

    m_open_btn.SetWindowPos(NULL, 0, 0, 16,16, 0 ) ;

    customDlg = new CSizeDialog;

    Resize( DEFAULT_WIDTH, DEFAULT_HEIGHT );

    if ( __argc == 2 )
        FileOpen( __targv[1] );

    return TRUE;  // return TRUE  unless you set the focus to a control
}

// If you add a minimize button to your dialog, you will need the code below
//  to draw the icon.  For MFC applications using the document/view model,
//  this is automatically done for you by the framework.

void CyuvplayerDlg::OnPaint()
{
    if (IsIconic()) {
        CPaintDC dc(this); // device context for painting

        SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

        // Center icon in client rectangle
        int cxIcon = GetSystemMetrics(SM_CXICON);
        int cyIcon = GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;

        // Draw the icon
        dc.DrawIcon(x, y, m_hIcon);
    } else {
        CDialog::OnPaint();

    }
}

// The system calls this function to obtain the cursor to display while the user drags
//  the minimized window.
HCURSOR CyuvplayerDlg::OnQueryDragIcon()
{
    return static_cast<HCURSOR>(m_hIcon);
}


void CyuvplayerDlg::Resize(int width, int height)
{
    CRect wRect[2], btnRect;
    int w, h, new_height;

    h = 16;
    w = 16;

    this->width  = width;
    this->height = height;
    for ( t_width = 2  ; t_width  < width  ; t_width  *= 2 );
    for ( t_height = 2 ; t_height < height ; t_height *= 2 );

    if ( y != NULL ) delete y;
    if ( u != NULL ) delete u;
    if ( v != NULL ) delete v;

    if ( rgba != NULL ) delete rgba;
    if ( misc != NULL ) delete misc;

    if ( segment != NULL) delete segment;

    y = new unsigned char[width*height*2];
    u = new unsigned char[width*height*2];
    v = new unsigned char[width*height*2];

    rgba    = new unsigned char[t_width*t_height*4];
    segment = new unsigned char[t_width*t_height*4];

    // reset alpha value to 255
    memset( rgba, 255, sizeof(unsigned char)*t_width*t_height*4 );

    // used for NV12, NV21, UYVY, RGB32, RGB24, RGB16
    misc = new unsigned char[width*height*4];

    UpdateParameter();
    OpenGLView->SetParam( t_width, t_height, ratio);

    DrawSegment();
    LoadFrame();

    this->GetWindowRect(wRect[0]);
    this->GetClientRect(wRect[1]);

    int margin_w = wRect[0].Width()-wRect[1].Width();

    width  = (int)floor(width*ratio);
    height = (int)floor(height*ratio);

    m_view.SetWindowPos(NULL, 0, 0, width, height, 0);
    OpenGLView->SetWindowPos(NULL, 0, 0, width, height, 0);

    new_height =  height+wRect[0].Height() - wRect[1].Height() + h + MARGIN;

    m_open_btn.SetWindowPos(    NULL, 0,   height+MARGIN, w, h, 0);
    m_rewind_btn.SetWindowPos(    NULL, w,   height+MARGIN, w, h, 0);
    m_play_btn.SetWindowPos(    NULL, w*2, height+MARGIN, w, h, 0);
    m_stop_btn.SetWindowPos(    NULL, w*3, height+MARGIN, w, h, 0);
    m_fforward_btn.SetWindowPos(NULL, w*4, height+MARGIN, w, h, 0);

    m_slider.SetWindowPos(        NULL, w*5+MARGIN, height+MARGIN, width-5*w-2*MARGIN, h, 0);
    SetWindowPos(NULL, 0, 0, width+margin_w, new_height, SWP_NOMOVE);

    this->GetWindowRect(wRect[0]);
    this->GetClientRect(wRect[1]);

    new_height =  height+wRect[0].Height() - wRect[1].Height() + h + MARGIN;
    SetWindowPos(NULL, 0, 0, width+margin_w, new_height, SWP_NOMOVE);
}

void CyuvplayerDlg::OnOpen()
{
    // TODO: Add your command handler code here
    CFileDialog    dlg(
            TRUE, _T("YUV"), NULL,
            OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT|OFN_ALLOWMULTISELECT,
            _T("Image Files (Y4M, YUV, RAW, IMG, ...)|*.Y4M;*.YUV;*.RAW;*.IMG|")
            );

    if ( IDOK != dlg.DoModal() )
        return;

    CString cpathname = dlg.GetPathName();
    wchar_t* path = cpathname.GetBuffer(0);

    FileOpen( path );

    cpathname.ReleaseBuffer();
}

void CyuvplayerDlg::OnFileReload()
{
    UpdateParameter();
    LoadFrame();
}

void CyuvplayerDlg::OnSizeChange(UINT nID )
{
    // TODO: Add your command handler code here
    int i;

    // uncheck all size menu items
    for (i = ID_SIZE_START ; i <= ID_SIZE_END ; i++)
        menu->CheckMenuItem(i,    MF_UNCHECKED);

    switch ( nID ) {
        case ID_SIZE_2160P:
            menu->CheckMenuItem( ID_SIZE_2160P,    MF_CHECKED);
            Resize( 3840, 2160 );
            return;
        case ID_SIZE_1080P:
            menu->CheckMenuItem( ID_SIZE_1080P,    MF_CHECKED);
            Resize( 1920, 1080 );
            return;
        case ID_SIZE_720P:
            menu->CheckMenuItem( ID_SIZE_720P,    MF_CHECKED);
            Resize( 1280, 720 );
            return;
        case ID_SIZE_540P:
            menu->CheckMenuItem( ID_SIZE_540P,    MF_CHECKED);
            Resize( 960, 540 );
            return;
        case ID_SIZE_360P:
            menu->CheckMenuItem( ID_SIZE_360P,    MF_CHECKED);
            Resize( 640, 360 );
            return;
    }

    // custom resolution window
    if ( customDlg->DoModal() != IDOK )
        return;

    menu->CheckMenuItem( ID_SIZE_CUSTOM,MF_CHECKED);

    Resize( customDlg->width, customDlg->height );
}

void CyuvplayerDlg::OnZoom(UINT nID )
{
    // TODO: Add your command handler code here
    int i;

    // uncheck all size menu items
    for (i = ID_ZOOM_START ; i <= ID_ZOOM_END ; i++)
        menu->CheckMenuItem(i,    MF_UNCHECKED);

    switch ( nID ) {
        case ID_ZOOM_41:
            menu->CheckMenuItem( ID_ZOOM_41, MF_CHECKED);
            ratio = 4.0;
            break;

        case ID_ZOOM_21:
            menu->CheckMenuItem( ID_ZOOM_21, MF_CHECKED);
            ratio = 2.0;
            break;

        case ID_ZOOM_11:
            menu->CheckMenuItem( ID_ZOOM_11, MF_CHECKED);
            ratio = 1.0;
            break;

        case ID_ZOOM_12:
            menu->CheckMenuItem( ID_ZOOM_12, MF_CHECKED);
            ratio = 0.5;
            break;

        case ID_ZOOM_14:
            menu->CheckMenuItem( ID_ZOOM_14, MF_CHECKED);
            ratio = 0.25;
            break;
    }
    Resize( width, height );
}

void CyuvplayerDlg::OnSegment(UINT nID )
{
    // TODO: Add your command handler code here
    switch ( nID ) {
        case ID_SEGMENT_64X64:
            if (segment_option & SEGMENT64x64) {
                menu->CheckMenuItem( ID_SEGMENT_64X64, MF_UNCHECKED);
                segment_option ^= SEGMENT64x64;
            } else {
                menu->CheckMenuItem( ID_SEGMENT_64X64, MF_CHECKED);
                segment_option |= SEGMENT64x64;
            }
            break;

        case ID_SEGMENT_32X32:
            if (segment_option & SEGMENT32x32) {
                menu->CheckMenuItem( ID_SEGMENT_32X32, MF_UNCHECKED);
                segment_option ^= SEGMENT32x32;
            } else {
                menu->CheckMenuItem( ID_SEGMENT_32X32, MF_CHECKED);
                segment_option |= SEGMENT32x32;
            }
            break;

        case ID_SEGMENT_16X16:
            if (segment_option & SEGMENT16x16) {
                menu->CheckMenuItem( ID_SEGMENT_16X16, MF_UNCHECKED);
                segment_option ^= SEGMENT16x16;
            } else {
                menu->CheckMenuItem( ID_SEGMENT_16X16, MF_CHECKED);
                segment_option |= SEGMENT16x16;
            }
            break;
    }

    DrawSegment();
}

void CyuvplayerDlg::OnColor(UINT nID )
{
    // TODO: Add your command handler code here
    int i;

    // uncheck all size menu items
    for (i = ID_COLOR_START ; i <= ID_COLOR_END ; i++)
        menu->CheckMenuItem(i,    MF_UNCHECKED);

    switch ( nID ) {
        // planar formats
        case ID_COLOR_YUV420_10LE:
            menu->CheckMenuItem( ID_COLOR_YUV420_10LE, MF_CHECKED);
            m_color = YUV420_10LE;
            break;

        case ID_COLOR_YUV420_10BE:
            menu->CheckMenuItem( ID_COLOR_YUV420_10BE, MF_CHECKED);
            m_color = YUV420_10BE;
            break;

        case ID_COLOR_YUV444:
            menu->CheckMenuItem( ID_COLOR_YUV444, MF_CHECKED);
            m_color = YUV444;
            break;

        case ID_COLOR_YUV422:
            menu->CheckMenuItem( ID_COLOR_YUV422, MF_CHECKED);
            m_color = YUV422;
            break;

        case ID_COLOR_YUV420:
            menu->CheckMenuItem( ID_COLOR_YUV420, MF_CHECKED);
            m_color = YUV420;
            break;

        // packed array
        case ID_COLOR_PACKEDYUV444:
            menu->CheckMenuItem( ID_COLOR_PACKEDYUV444,   MF_CHECKED);
            m_color = PACKED_YUV444;
            break;

        case ID_COLOR_NV21:
            menu->CheckMenuItem( ID_COLOR_NV21,   MF_CHECKED);
            m_color = NV21;
            break;

        case ID_COLOR_NV12:
            menu->CheckMenuItem( ID_COLOR_NV12,   MF_CHECKED);
            m_color = NV12;
            break;

        case ID_COLOR_UYVY:
            menu->CheckMenuItem( ID_COLOR_UYVY,   MF_CHECKED);
            m_color = UYVY;
            break;

        case ID_COLOR_YUYV:
            menu->CheckMenuItem( ID_COLOR_YUYV,   MF_CHECKED);
            m_color = YUYV;
            break;

        // RGB
        case ID_COLOR_RGB32:
            menu->CheckMenuItem( ID_COLOR_RGB32,   MF_CHECKED);
            m_color = RGB32;
            break;

        case ID_COLOR_RGB24:
            menu->CheckMenuItem( ID_COLOR_RGB24,   MF_CHECKED);
            m_color = RGB24;
            break;

        case ID_COLOR_RGB16:
            menu->CheckMenuItem( ID_COLOR_RGB16,   MF_CHECKED);
            m_color = RGB16;
            break;

        // grey
        default:
            menu->CheckMenuItem( ID_COLOR_Y     , MF_CHECKED);
            m_color = YYY;

    }
    UpdateParameter();
    LoadFrame();
}

void CyuvplayerDlg::UpdateParameter()
{
    __int64 size;

    if ( fd < 0 && !pMapped ) {
        count = 0;
        return;
    }

    if (pMapped) size = mappedSize;
    else { _lseeki64( fd, 0, SEEK_END ); size = _telli64(fd); }

    frame_size_y = width*height;
    if (m_color == YUV444 || m_color == PACKED_YUV444)
        frame_size_uv = width*height;
    else if (m_color == YUV422 || m_color == UYVY || m_color == YUYV)
        frame_size_uv = ((width+1)>>1)*height;
    else if (m_color == YUV420 || m_color == NV12 || m_color == NV21 || m_color == YUV420_10LE || m_color == YUV420_10BE)
        frame_size_uv = ((width+1)>>1) * ((height+1)>>1);
    else
        frame_size_uv = 0;

    if ( m_color == YUV420_10LE || m_color == YUV420_10BE) {
        frame_size_y  *= 2;
        frame_size_uv *= 2;
    }

    if (m_color == RGB32)
        frame_size = frame_size_y*4;
    else if (m_color == RGB24)
        frame_size = frame_size_y*3;
    else if (m_color == RGB16)
        frame_size = frame_size_y*2;
    else
        frame_size = frame_size_y + 2*frame_size_uv;

    count = (int)( (size - m_sizeHdrFile) / (frame_size + m_sizeHdrFrame) );

    m_slider.SetRange(0, count);
    m_slider.SetTicFreq(1);
}

void CyuvplayerDlg::LoadFrame(void)
{

    wchar_t buf[1024];
    wsprintf( buf, L"%s - frame: %d/%d", filename, cur+1, count );
    SetWindowText(buf);

    if ( fd < 0 && !pMapped ) {
        m_slider.SetPos(0);
        return;
    }

    if (pMapped) {
        __int64 off = (__int64)cur*(__int64)(m_sizeHdrFrame + frame_size) + m_sizeHdrFile + m_sizeHdrFrame;
        BYTE* src = pMapped + off;
        if ( m_color == RGB32 ) memcpy(misc, src, frame_size_y*4);
        else if ( m_color == RGB24 ) memcpy(misc, src, frame_size_y*3);
        else if ( m_color == RGB16 ) memcpy(misc, src, frame_size_y*2);
        else if ( m_color == UYVY ) memcpy(misc, src, frame_size_y*2);
        else if ( m_color == YUYV ) memcpy(misc, src, frame_size_y*2);
        else if ( m_color == NV12 || m_color == NV21) { memcpy(y, src, frame_size_y); memcpy(misc, src+frame_size_y, frame_size_y/2); }
        else if ( m_color == PACKED_YUV444 ) memcpy(misc, src, frame_size);
        else { memcpy(y, src, frame_size_y); memcpy(u, src+frame_size_y, frame_size_uv); memcpy(v, src+frame_size_y+frame_size_uv, frame_size_uv); }
    } else {
        _lseeki64( fd, (__int64)cur*(__int64)(m_sizeHdrFrame + frame_size) + m_sizeHdrFile + m_sizeHdrFrame, SEEK_SET );
        if ( m_color == RGB32 ) _read( fd, misc, frame_size_y*4 );
        else if ( m_color == RGB24 ) _read( fd, misc, frame_size_y*3 );
        else if ( m_color == RGB16 ) _read( fd, misc, frame_size_y*2 );
        else if ( m_color == UYVY ) _read( fd, misc, frame_size_y*2 );
        else if ( m_color == YUYV ) _read( fd, misc, frame_size_y*2 );
        else if ( m_color == NV12 || m_color == NV21) { _read( fd, y, frame_size_y ); _read( fd, misc, frame_size_y/2 ); }
        else if ( m_color == PACKED_YUV444 ) _read( fd, misc, frame_size );
        else { _read( fd, y, frame_size_y ); _read( fd, u, frame_size_uv ); _read( fd, v, frame_size_uv ); }
    }

    if (OpenGLView->IsShaderReady() && (m_color == YUV420 || m_color == YUV420_10LE)) {
        if (m_color == YUV420) OpenGLView->LoadYUV420Texture(y, u, v, width, height);
        else OpenGLView->LoadYUV420_10LETexture(y, u, v, width, height);
    } else {
        yuv2rgb();
        OpenGLView->LoadTexture(rgba);
    }

    m_slider.SetPos(cur);
    m_slider.UpdateData(FALSE);
}

#define clip(var) ((var>=255)?255:(var<=0)?0:var)
void CyuvplayerDlg::yuv2rgb(void)
{
    int j, i;
    int c, d, e;

    int stride_uv;

    int r, g, b;

    unsigned char* line = rgba;
    unsigned char* cur;

    short* rgb16;

    if ( m_color == PACKED_YUV444) {
#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                c = misc[(j*width+i)*3    ] - 16;
                d = misc[(j*width+i)*3 + 1] - 128;
                e = misc[(j*width+i)*3 + 2] - 128;

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == YUV444 ) {
#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                c = y[j*width+i] - 16;
                d = u[j*width+i] - 128;
                e = v[j*width+i] - 128;

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == YUV422 ) {
        stride_uv = (width+1)>>1;

#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                c = y[j*width+i] - 16;
                d = u[j*stride_uv+(i>>1)] - 128;
                e = v[j*stride_uv+(i>>1)] - 128;

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == UYVY ) {
#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            unsigned char* tRow = misc + j*width*2;
            cur = line;
            for ( i = 0 ; i < width ; i+=2 ) {
                c = tRow[i*2+1] - 16;    // Y1
                d = tRow[i*2+0] - 128;   // U
                e = tRow[i*2+2] - 128;   // V

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;

                c = tRow[i*2+3] - 16;    // Y2
                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == YUYV ) {
#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            unsigned char* tRow = misc + j*width*2;
            cur = line;
            for ( i = 0 ; i < width ; i+=2 ) {
                c = tRow[i*2+0] - 16;    // Y1
                d = tRow[i*2+1] - 128;   // U
                e = tRow[i*2+3] - 128;   // V

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;

                c = tRow[i*2+2] - 16;    // Y2
                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == YUV420 || m_color == NV12 || m_color == NV21 ) {
        stride_uv = (width+1)>>1;

#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                c = y[j*width+i] - 16;

                if (m_color == YUV420)
                {
                    d = u[(j>>1)*stride_uv+(i>>1)] - 128;
                    e = v[(j>>1)*stride_uv+(i>>1)] - 128;
                }
                else if (m_color == NV12)
                {
                    d = misc[(j>>1)*width+(i>>1<<1)  ] - 128;
                    e = misc[(j>>1)*width+(i>>1<<1)+1] - 128;
                }
                else // if (m_color == NV21)
                {
                    d = misc[(j>>1)*width+(i>>1<<1)+1] - 128;
                    e = misc[(j>>1)*width+(i>>1<<1)  ] - 128;
                }

                (*cur) = clip(( 298 * c           + 409 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + 128) >> 8);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + 128) >> 8);cur+=2;
            }
        }

    } else if ( m_color == YUV420_10LE || m_color == YUV420_10BE ) {
#pragma omp parallel for private(j,i,c,d,e,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {

                if (m_color == YUV420_10BE)
                {
                    c = (y[j*width*2 +  i*2] << 8) | y[j*width*2 +  i*2 + 1];
                    d = (u[(j>>1)*width+(i>>1<<1)  ] << 8) | u[(j>>1)*width+(i>>1<<1)+1];
                    e = (v[(j>>1)*width+(i>>1<<1)  ] << 8) | v[(j>>1)*width+(i>>1<<1)+1];
                }
                else
                {
                    c = (y[j*width*2 +  i*2 + 1] << 8)  | y[j*width*2 +  i*2];
                    d = (u[(j>>1)*width+(i>>1<<1)+1] << 8)  | u[(j>>1)*width+(i>>1<<1)  ];
                    e = (v[(j>>1)*width+(i>>1<<1)+1] << 8)  | v[(j>>1)*width+(i>>1<<1)  ];
                }

                c = c - (16<<2);
                d = d - (128<<2);
                e = e - (128<<2);

                (*cur) = clip(( 298 * c           + 409 * e + (128<<2)) >> 10);cur++;
                (*cur) = clip(( 298 * c - 100 * d - 208 * e + (128<<2)) >> 10);cur++;
                (*cur) = clip(( 298 * c + 516 * d           + (128<<2)) >> 10);cur+=2;
            }
        }

    } else if (m_color == RGB32 || m_color == RGB24 || m_color == RGB16) {
#pragma omp parallel for private(j,i,r,g,b,cur,rgb16) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                if (m_color == RGB32) {
                    r = misc[(j*width+i)*4+2];
                    g = misc[(j*width+i)*4+1];
                    b = misc[(j*width+i)*4+0];
                }
                else if (m_color == RGB24) {
                    r = misc[(j*width+i)*3+2];
                    g = misc[(j*width+i)*3+1];
                    b = misc[(j*width+i)*3+0];
                }
                else {
                    rgb16 = (short*)misc;

                    r = ((rgb16[j*width+i] >> 11)&0x1F) << 3;
                    g = ((rgb16[j*width+i] >> 5 )&0x3F) << 2;
                    b = ((rgb16[j*width+i]      )&0x1F) << 3;
                }

                (*cur) = r; cur++;
                (*cur) = g; cur++;
                (*cur) = b; cur+=2;
            }
        }

    } else { // YYY
#pragma omp parallel for private(j,i,cur) schedule(static) if (height >= 256)
        for ( j = 0 ; j < height ; j++ ) {
            unsigned char* line = rgba + j*(t_width<<2);
            cur = line;
            for ( i = 0 ; i < width ; i++ ) {
                (*cur) = y[j*width+i]; cur++;
                (*cur) = y[j*width+i]; cur++;
                (*cur) = y[j*width+i]; cur+=2;
            }
        }
    }
}

void CyuvplayerDlg::fforward(void)
{
    if ( count <= 0 )
        cur = 0;
    else if ( ++cur > count - 1 )
        cur = count - 1;

    LoadFrame();
}

void CyuvplayerDlg::rewind(void)
{
    if ( --cur < 0 )
        cur = 0;

    LoadFrame();
}

void CyuvplayerDlg::OnBnClickedRewind()
{
    // TODO: Add your control notification handler code here
    rewind();
}

void CyuvplayerDlg::OnBnClickedPlay()
{
    // TODO: Add your control notification handler code here
    if ( cur >= (count-1) )
        cur = 0; //timer stop

    if ( started ) {
        StopTimer();
        started = FALSE;
    }
    else {
        StartTimer(); // timer start
        started = TRUE;
    }
}

void CyuvplayerDlg::OnBnClickedStop()
{
    // TODO: Add your control notification handler code here
    StopTimer();
    started = FALSE;

    cur = 0;
    LoadFrame();
}

void CyuvplayerDlg::OnBnClickedFforward()
{
    // TODO: Add your control notification handler code here
    fforward();
}

void CyuvplayerDlg::StartTimer(void)
{
    KillTimer(1);
    if (m_mmTimer) { timeKillEvent(m_mmTimer); m_mmTimer = 0; }

    int num = m_rateNum;
    int den = m_rateDenom;
    if (num <= 0 || den <= 0) { num = 30; den = 1; }
    UINT interval = (1000 * den + (num >> 1)) / num; // msec = 1000/fps
    if (interval < 1) interval = 1;
    if (interval > 1000) interval = 1000;
    m_timerInterval = interval;
    QueryPerformanceCounter(&m_lastQpc);

    timeBeginPeriod(1); // more precision. default deltaT 15.6 => 1 msec
    m_mmTimer = timeSetEvent(interval, 1, MmTimerCallback, (DWORD_PTR)this, TIME_PERIODIC | TIME_CALLBACK_FUNCTION);
    if (!m_mmTimer)
        SetTimer(1, interval, NULL); // fallback
}

void CyuvplayerDlg::StopTimer(void)
{
    KillTimer(1);
    if (m_mmTimer) { timeKillEvent(m_mmTimer); m_mmTimer = 0; }
    timeEndPeriod(1);
}

void CALLBACK CyuvplayerDlg::MmTimerCallback(UINT, UINT, DWORD_PTR dwUser, DWORD_PTR, DWORD_PTR)
{
    CyuvplayerDlg* self = (CyuvplayerDlg*)dwUser;
    if (self && self->m_hWnd)
        self->PostMessage(WM_TIMER, 1, 0); // Execute OnTimer on UI thread
}

void CyuvplayerDlg::OnTimer(UINT_PTR nIDEvent)
{
    if ( cur >= (count-1) ) {
        started = FALSE;
        KillTimer(1);
        if (m_mmTimer) { timeKillEvent(m_mmTimer); m_mmTimer = 0; }
        timeEndPeriod(1);
    } else
        fforward();

    CDialog::OnTimer(nIDEvent);
}

LRESULT CyuvplayerDlg::OnPowerBroadcast(WPARAM wParam, LPARAM lParam)
{
    // Display driver may discard texture/backbuffer contents while sleeping;
    // re-upload the current frame when the system resumes.
    if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) {
        LoadFrame();
        if (OpenGLView && OpenGLView->m_hWnd) {
            OpenGLView->Invalidate(NULL);
            OpenGLView->UpdateWindow();
        }
    }
    return TRUE;
}

void CyuvplayerDlg::OnFileExit()
{
    // TODO: Add your command handler code here
    OnOK();
}

BOOL CyuvplayerDlg::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg->message == WM_KEYDOWN) {

        switch ( pMsg->wParam ) {
            case VK_LEFT:
                rewind();
                return TRUE;

            case VK_RIGHT:
                fforward();
                return TRUE;

            case VK_UP:
                if ( ratio > 3.5 )
                    return TRUE;
                else if ( ratio > 1.5 )
                    OnZoom(ID_ZOOM_41);
                else if ( ratio > 0.9 )
                    OnZoom(ID_ZOOM_21);
                else if ( ratio > 0.4 )
                    OnZoom(ID_ZOOM_11);
                else if ( ratio > 0.4 )
                    OnZoom(ID_ZOOM_11);
                else
                    OnZoom(ID_ZOOM_12);

                return TRUE;

            case VK_DOWN:
                if ( ratio < 0.4 )
                    return TRUE;
                else if ( ratio < 0.6 )
                    OnZoom(ID_ZOOM_14);
                else if ( ratio < 1.1 )
                    OnZoom(ID_ZOOM_12);
                else if ( ratio < 2.1 )
                    OnZoom(ID_ZOOM_11);
                else if ( ratio < 2.1 )
                    OnZoom(ID_ZOOM_11);
                else
                    OnZoom(ID_ZOOM_21);

                return TRUE;

            case VK_RETURN:
            case VK_ESCAPE:
                return TRUE;

            case VK_SPACE:
            case 'p':
            case 'P':
                OnBnClickedPlay();
                return TRUE;

            case 'o':
            case 'O':
                OnOpen();
                return TRUE;

            case '2':
                OnSizeChange(ID_SIZE_2160P);
                return TRUE;

            case '1':
                OnSizeChange(ID_SIZE_1080P);
                return TRUE;

            case '7':
                OnSizeChange(ID_SIZE_720P);
                return TRUE;

            case '5':
                OnSizeChange(ID_SIZE_540P);
                return TRUE;

            case '3':
                OnSizeChange(ID_SIZE_360P);
                return TRUE;

            case 'g':
            case 'G':
                OnFileGo();
                return TRUE;

            case 'x':
            case 'X':
                OnOK();

        }
    }

    return CDialog::PreTranslateMessage(pMsg);
}
void CyuvplayerDlg::OnDestroy()
{
    CDialog::OnDestroy();
    // TODO: Add your message handler code here
    delete customDlg;

    if ( y != NULL ) delete y;
    if ( u != NULL ) delete u;
    if ( v != NULL ) delete v;

    if ( rgba != NULL ) delete rgba;
    if ( misc != NULL ) delete misc;

    if (pMapped) { UnmapViewOfFile(pMapped); pMapped = NULL; }
    if (hMapping) { CloseHandle(hMapping); hMapping = NULL; }
    if (hFile != INVALID_HANDLE_VALUE) { CloseHandle(hFile); hFile = INVALID_HANDLE_VALUE; }
    mappedSize = 0;
    if ( fd > -1 ) _close(fd);
}

void CyuvplayerDlg::FileOpen( wchar_t* path )
{
    int i, j;
    wchar_t* file;
    CString dbg;

    StopTimer();

    if (pMapped) { UnmapViewOfFile(pMapped); pMapped = NULL; }
    if (hMapping) { CloseHandle(hMapping); hMapping = NULL; }
    if (hFile != INVALID_HANDLE_VALUE) { CloseHandle(hFile); hFile = INVALID_HANDLE_VALUE; }
    mappedSize = 0;
    if ( fd > -1 )
        _close(fd);

    _wsopen_s( &fd, path, O_RDONLY|O_BINARY, _SH_DENYNO, 0);
    // Try memory-mapped I/O for fast per-frame access (fallback to _read/_lseek if fails)
    hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz; if (GetFileSizeEx(hFile, &sz)) mappedSize = sz.QuadPart;
        if (mappedSize > 0 && mappedSize < ((__int64)4<<30)) { // 4GB limit for 32-bit
            hMapping = CreateFileMappingW(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
            if (hMapping) {
                pMapped = (BYTE*)MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, 0);
                if (!pMapped) { CloseHandle(hMapping); hMapping = NULL; }
            }
        }
        if (!pMapped) { CloseHandle(hFile); hFile = INVALID_HANDLE_VALUE; mappedSize = 0; if (hMapping){CloseHandle(hMapping); hMapping=NULL;}}
    }
    UpdateFilename( path );
    started = FALSE;
    cur = 0;

#define MAX_YUV4_HEADER 128
#define MAX_FRAME_HEADER 80
#define Y4M_MAGIC "YUV4MPEG2"
#define Y4M_MAGIC_LEN 9 // strlen("YUV4MPEG2")
    char y4m_header[MAX_YUV4_HEADER + Y4M_MAGIC_LEN + 1];
    int bytesRead = 0;
    if (pMapped) {
        __int64 _toCopy = mappedSize < (MAX_YUV4_HEADER + Y4M_MAGIC_LEN + 1) ? mappedSize : (MAX_YUV4_HEADER + Y4M_MAGIC_LEN + 1);
        int toCopy = (int)_toCopy;
        memcpy(y4m_header, pMapped, toCopy); bytesRead = toCopy;
    } else {
        bytesRead = _read( fd, y4m_header, MAX_YUV4_HEADER + Y4M_MAGIC_LEN + 1);
    }
    int hdr_w = 0, hdr_h = 0;
    UINT nIDsizeWH = ID_SIZE_CUSTOM;
    m_sizeHdrFile = 0;
    m_sizeHdrFrame = 0;
    m_rateNum = 30000;
    m_rateDenom = 1001;
    if (strncmp(y4m_header, Y4M_MAGIC, Y4M_MAGIC_LEN) == 0) {
        char    interlace_inf = 'p';
        char    *tokstart, *tokend, *header_end;
#define MAX_Y4m_COLOR_SPACE  8
        const char *clrspace[MAX_Y4m_COLOR_SPACE] = { "420", "420jpeg", "420mpeg2", "420paldv", "420p10", "mono", "422", "444"}; // ignores chroma sample position
        const int strlen_clrID[MAX_Y4m_COLOR_SPACE][2] =  { {3,ID_COLOR_YUV420},{7,ID_COLOR_YUV420},{8,ID_COLOR_YUV420},{8,ID_COLOR_YUV420},{6,ID_COLOR_YUV420_10LE},{4,ID_COLOR_Y},{3,ID_COLOR_YUV422},{3,ID_COLOR_YUV444} };
        UINT    nIDcolor = ID_COLOR_YUV420;
        int     pos_1st_frm;
        for (pos_1st_frm = 0; pos_1st_frm < bytesRead; pos_1st_frm++)
            if (y4m_header[pos_1st_frm] == '\n') // '\n' = 0x0A
                break;
        m_sizeHdrFile = pos_1st_frm + 1;
        header_end = y4m_header + m_sizeHdrFile;
        for (tokstart = y4m_header + Y4M_MAGIC_LEN + 1; tokstart < header_end; tokstart++) {
            if (*tokstart == 0x20)
                continue;
            switch (*tokstart++) {
            case 'W': // Width. Required.
                hdr_w    = strtol(tokstart, &tokend, 10);
                tokstart = tokend;
                break;
            case 'H': // Height. Required.
                hdr_h   = strtol(tokstart, &tokend, 10);
                tokstart = tokend;
                break;
            case 'C': // Color space
                for ( nIDcolor = 0; nIDcolor < MAX_Y4m_COLOR_SPACE; ++nIDcolor) {
                    char *str_end_candidate = tokstart + strlen_clrID[nIDcolor][0];
                    if (strncmp(tokstart, clrspace[nIDcolor], strlen_clrID[nIDcolor][0]) == 0 && (*str_end_candidate == 0x20 || *str_end_candidate == '\n')) {
                        tokstart = str_end_candidate;
                        nIDcolor = (UINT)strlen_clrID[nIDcolor][1];
                        break;
                    }
                }
                break;
            case 'I': // Interlace type
                interlace_inf = *tokstart++;
                break;
            case 'F': // Frame rate
                sscanf(tokstart, "%d:%d", &m_rateNum, &m_rateDenom); // 0:0 if unknown
                while (tokstart < header_end && *tokstart != 0x20)
                    tokstart++;
                break;
            case 'A': // Pixel aspect
                int aspectn, aspectd;
                sscanf(tokstart, "%d:%d", &aspectn, &aspectd); // 0:0 if unknown
                while (tokstart < header_end && *tokstart != 0x20)
                    tokstart++;
                break;
            case 'X': // Vendor extensions
                while (tokstart < header_end && *tokstart != 0x20)
                    tokstart++;
                break;
            }
        }
        if ( m_sizeHdrFile == 0 || hdr_w == 0 || hdr_h == 0 || interlace_inf != 'p' || nIDcolor < ID_COLOR_START) {
            dbg.Format( _T("Bad info: szhdr %d, w %d, h %d, ntlc %c, idClr %d"), m_sizeHdrFile, hdr_w, hdr_h, interlace_inf, nIDcolor);
            MessageBox(dbg, _T("ERROR"), MB_OK | MB_TOPMOST);
            OnOK();
        }
        const int sizeWH_tpcal[ID_SIZE_END-ID_SIZE_START][2] = {{3840,2160},{1920,1080},{1280,720},{960,540},{640,360}};
        for (int id = 0; id < ID_SIZE_END-ID_SIZE_START; ++id)
            if (sizeWH_tpcal[id][0] == hdr_w && sizeWH_tpcal[id][1] == hdr_h) {
                nIDsizeWH = ID_SIZE_START + id;
                break;
            }

        OnColor(nIDcolor);

        if (pMapped) {
            __int64 _toCopy2 = (mappedSize - m_sizeHdrFile) < MAX_FRAME_HEADER ? (mappedSize - m_sizeHdrFile) : MAX_FRAME_HEADER;
            int toCopy = (int)_toCopy2;
            memcpy(y4m_header, pMapped + m_sizeHdrFile, toCopy); bytesRead = toCopy;
        } else {
            _lseeki64( fd, m_sizeHdrFile, SEEK_SET );
            bytesRead = _read( fd, y4m_header, MAX_FRAME_HEADER);
        }
        if ( strncmp(y4m_header, "FRAME", 5) ) {
            dbg.Format( _T("\"FRAME\" is not found") );
            MessageBox(dbg, _T("ERROR"), MB_OK | MB_TOPMOST);
            OnOK();
        }
        int pos_frm_hdr_end;
        for (pos_frm_hdr_end = 0; pos_frm_hdr_end < bytesRead; pos_frm_hdr_end++)
            if (y4m_header[pos_frm_hdr_end] == '\n') // '\n' = 0x0A
                break;
        m_sizeHdrFrame = pos_frm_hdr_end + 1;

    } else {
        // get filename
        if ((file = wcsrchr(path, L'\\')) == NULL)
            file = path;
        else
            file = file++;

        // color detection from filename: 420le10/ nv12/ 444/ 422/ 420
        UINT nIDcolor = ID_COLOR_YUV420; // default color YUV420
        {
            const wchar_t *color_kword[5] = { L"420le10", L"nv12", L"444", L"422", L"420" };
            const UINT color_id[5] = { ID_COLOR_YUV420_10LE, ID_COLOR_NV12, ID_COLOR_YUV444, ID_COLOR_YUV422, ID_COLOR_YUV420 };
            for (i = 0; i < 5; ++i)
                if (StrStrIW(file, color_kword[i]) != NULL) {
                    nIDcolor = color_id[i];
                    break;
                }
            OnColor(nIDcolor);
        }

        // 1st detection: 2160p/ 1080p/ 720p/ 540p/ 360p
        for (i = 0; size_info[i].string != NULL; i++)
            if (StrStrIW(file, size_info[i].string) != NULL) {
                hdr_w = size_info[i].width;
                hdr_h = size_info[i].height;
                nIDsizeWH = size_info[i].size_id;
                break;
            }

        // 2nd detection: qhd/ qvga/ sif/ cif/ qcif
        if (hdr_w == 0) {
            const wchar_t *size_kword[5] = { L"qhd", L"qvga", L"sif", L"cif", L"qcif"};
            const int sizeWH[5][2] = {{2560,1440},{320,240},{352,240},{352,288},{176,144}};
            for (i = 0; i < 5; ++i)
                if (StrStrIW(file, size_kword[i]) != NULL) {
                    hdr_w = sizeWH[i][0];
                    hdr_h = sizeWH[i][1];
                    break;
                }
        }

        // 3rd detection: WIDTHxHEIGHT
        if (hdr_w == 0) {
            for (const wchar_t* p = file; *p; ++p) {
                int w, h; wchar_t sep;
                if (swscanf(p, L"%d%1[xX]%d", &w, &sep, &h) == 3 && w > 0 && h > 0) {
                    hdr_w = w; hdr_h = h; break;
                }
            }
        }

        // 4th detection: list the size when the file size is multiple,
        //                pop-up the selection box,
        //                and set hdr_w and hdr_h with the selected one.
        if (hdr_w == 0) {
            const int sizeWHcand[][2] = {
                {3840,2160},{1920,1080},{1280,720},{960,540},{640,360},
                {2560,1440},{320,240},{352,240},{352,288},{176,144},
                {640,480},{832,480},{416,240},{720,480},{1920,1088},
                {2560,1600},{256,128}
            };
            __int64 fileSize = pMapped ? mappedSize : _filelengthi64(fd);
            if (fileSize > 0) {
                int nCand = 0;
                int candOnly = -1;
                int nTotal = sizeof(sizeWHcand) / sizeof(sizeWHcand[0]);
                for (int k = 0; k < nTotal; ++k) {
                    int w = sizeWHcand[k][0], h = sizeWHcand[k][1];
                    __int64 frame = (__int64)w * h * 3 / 2; // YUV420
                    if (frame > 0 && fileSize % frame == 0) {
                        candOnly = k; nCand++;
                    }
                }
                if (nCand == 1) {
                    hdr_w = sizeWHcand[candOnly][0]; hdr_h = sizeWHcand[candOnly][1];
                } else if (nCand > 1) {
                    CSelectSizeDialog dlg(this);
                    dlg.SetCandidates(sizeWHcand, nTotal, fileSize);
                    // init combo with detected color (420 default)
                    dlg.SetInitColor(nIDcolor);
                    // init custom w/h with last customDlg values
                    dlg.m_customW = customDlg->width;
                    dlg.m_customH = customDlg->height;
                    if (dlg.DoModal() == IDOK) {
                        OnColor(dlg.m_colorID);
                        if (dlg.m_isCustom) {
                            hdr_w = (int)dlg.m_customW;
                            hdr_h = (int)dlg.m_customH;
                            nIDsizeWH = ID_SIZE_CUSTOM;
                        } else {
                            hdr_w = dlg.m_selW;
                            hdr_h = dlg.m_selH;
                        }
                    }
                    // if IDCANCEL, leave hdr_w==0 -> fall through to default
                }
            }
        }

        // 5th default
        if (hdr_w == 0) {
            hdr_w = 352;
            hdr_h = 288;
        }
    }

    for (j = ID_SIZE_START; j <= ID_SIZE_END; j++)
        menu->CheckMenuItem(j, MF_UNCHECKED);
    menu->CheckMenuItem(nIDsizeWH, MF_CHECKED);
    if (nIDsizeWH == ID_SIZE_CUSTOM) {
        customDlg->width = hdr_w;
        customDlg->height = hdr_h;
    }

    Resize(hdr_w, hdr_h);

    UpdateParameter();
    LoadFrame();
}
void CyuvplayerDlg::OnDropFiles(HDROP hDropInfo)
{
    // TODO: Add your message handler code here and/or call defaultTCHAR szFileName[_MAX_PATH];
    wchar_t szFileName[1024];

    ::DragQueryFile(hDropInfo, 0, szFileName, 1024);
    FileOpen( szFileName );

    CDialog::OnDropFiles(hDropInfo);
}


void CyuvplayerDlg::OnFileGo()
{
    // TODO: Add your command handler code here
    CGoDialog* GoDlg = new CGoDialog;

    GoDlg->frame_no = cur+1;
    GoDlg->DoModal();

    cur = GoDlg->frame_no-1;
    delete GoDlg;

    if ( cur >= count )
        cur = count-1;
    else if ( cur < 0 )
        cur = 0;

    LoadFrame();

}

void CyuvplayerDlg::OnContextMenu(CWnd* pWnd, CPoint point)
{
    // TODO: Add your message handler code here
    CMenu  ContextMenu;
    CMenu* PopUp;

    CRect  rect;

    ContextMenu.LoadMenu(IDR_CMENU);
    PopUp = ContextMenu.GetSubMenu(0);

    m_view.GetWindowRect(&rect);

    if ( rect.PtInRect(point) )
        PopUp->TrackPopupMenu(TPM_LEFTALIGN| TPM_RIGHTBUTTON, point.x, point.y, this);

    else
        CDialog::OnContextMenu(pWnd,point);

}

void CyuvplayerDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    // TODO: Add your message handler code here and/or call default

    cur = m_slider.GetPos();
    if ( cur >= count )
        cur = count-1;

    LoadFrame();

    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

void CyuvplayerDlg::OnCmenuSaveLuminance()
{
    // TODO: Add your command handler code here
    wchar_t buf[MAX_PATH_LEN];
    int ofd;

    if ( started )
        StopTimer();

    wsprintf( buf, L"%s_%d_y.raw", filename, cur );
    CFileDialog    dlg(
            TRUE, _T("RAW"), buf,
            OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT,
            _T("RAW Files (RAW)|*.RAW|")
            );

    if ( IDOK != dlg.DoModal() )
        return;

    CString cpath = dlg.GetPathName();
    wchar_t* path = cpath.GetBuffer(0);

    _wsopen_s( &ofd, path, O_WRONLY|O_BINARY|O_CREAT|O_TRUNC, _SH_DENYWR, _S_IREAD | _S_IWRITE );
    if ( ofd < 0 ) {

        wsprintf( buf, L"Can't Open %s for writing", path );
        MessageBox( buf );

    } else {
        _write( ofd, y, frame_size_y );
        _close(ofd );

    }
    cpath.ReleaseBuffer();

    if ( started )
        StartTimer();

}

void CyuvplayerDlg::OnCmenuSaveYuv( color_format type )
{
    // TODO: Add your command handler code here
    wchar_t buf[MAX_PATH_LEN];
    int ofd;

    if ( started )
        StopTimer();

    if ( type == YUV444 )
        wsprintf( buf, L"%s_%d_yuv444.yuv", filename, cur );
    else if ( type == YUV422 )
        wsprintf( buf, L"%s_%d_yuv422.yuv", filename, cur );
    else
        wsprintf( buf, L"%s_%d_yuv420.yuv", filename, cur );

    CFileDialog    dlg(
            TRUE, _T("YUV"), buf,
            OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT,
            _T("YUV Files (YUV)|*.YUV|")
            );

    if ( IDOK != dlg.DoModal() )
        return;

    CString cpath = dlg.GetPathName();
    wchar_t* path = cpath.GetBuffer(0);

    _wsopen_s( &ofd, path, O_WRONLY|O_BINARY|O_CREAT|O_TRUNC, _SH_DENYWR, _S_IREAD | _S_IWRITE );
    if ( ofd < 0 ) {

        wsprintf( buf, L"Can't Open %s for writing", path );
        MessageBox( buf );

    } else {
        // if color format is not yuv444, make yuv444 from rgb
        if ( m_color != type ) {
            if ( type == YUV444 )
                rgb2yuv444();
            else if ( type == YUV422 )
                rgb2yuv422();
            else
                rgb2yuv420();
        }

        _write( ofd, y, width*height );
        if ( type == YUV444 ) {
            _write( ofd, u, width*height );
            _write( ofd, v, width*height );
        } else if ( type == YUV422 ) {
            _write( ofd, u, width*height/2 );
            _write( ofd, v, width*height/2 );
        } else {
            _write( ofd, u, width*height/4 );
            _write( ofd, v, width*height/4 );
        }
        _close(ofd );

    }
    cpath.ReleaseBuffer();

    if ( started )
        StartTimer();


}

void CyuvplayerDlg::rgb2yuv444() {

    int j, i;
    int idx;

    int r, g, b;
    unsigned char* pos;
    unsigned char* line;

    line = rgba; idx = 0;
    for ( j = 0 ; j < height ; j++ ) {
        pos = line;
        for ( i = 0 ; i < width ; i++ ) {
            r = *pos; pos++;
            g = *pos; pos++;
            b = *pos; pos+=2;

            //y[idx] = ((  66 * r + 129 * g +  25 * b + 128) >> 8) + 16;
            u[idx] = (( -38 * r -  74 * g + 112 * b + 128) >> 8) + 128;
            v[idx] = (( 112 * r -  94 * g -  18 * b + 128) >> 8) + 128;

            idx++;
        }
        line += t_width*4;
    }

}

void CyuvplayerDlg::rgb2yuv422() {

    int j, i;
    int idx;
    int sum[2];

    int r, g, b;
    unsigned char* pos;
    unsigned char* line;

    /*
    idx = 0; line = rgba;
    for ( j = 0 ; j < height ; j++ ) {
        pos = line;
        for ( i = 0 ; i < width ; i++ ) {
            r = *pos; pos++;
            g = *pos; pos++;
            b = *pos; pos+=2;

            y[idx] = ((  66 * r + 129 * g +  25 * b + 128) >> 8) + 16;
            idx++;
        }
        line += t_width*4;
    }
    */

    idx = 0; line = rgba;
    for ( j = 0 ; j < height ; j++ ) {
        pos = line;
        for ( i = 0 ; i < width ; i+=2 ) {

            r = *pos; pos++;
            g = *pos; pos++;
            b = *pos; pos+=2;

            sum[0] = (( -38 * r -  74 * g + 112 * b + 128) >> 8) + 128;
            sum[1] = (( 112 * r -  94 * g -  18 * b + 128) >> 8) + 128;

            r = *pos; pos++;
            g = *pos; pos++;
            b = *pos; pos+=2;

            sum[0] += (( -38 * r -  74 * g + 112 * b + 128) >> 8) + 128;
            sum[1] += (( 112 * r -  94 * g -  18 * b + 128) >> 8) + 128;

            u[idx] = sum[0]/2;
            v[idx] = sum[1]/2;

            idx++;

        }
        line += t_width*4;
    }
}

void CyuvplayerDlg::rgb2yuv420() {

    int j, i;
    int idx;
    int sum[2];

    int r[2], g[2], b[2];
    unsigned char* pos;
    unsigned char* line;
    /*
    idx = 0; line = rgba;
    for ( j = 0 ; j < height ; j++ ) {
        pos = line;
        for ( i = 0 ; i < width ; i++ ) {
            r[0] = *pos; pos++;
            g[0] = *pos; pos++;
            b[0] = *pos; pos+=2;

            y[idx] = ((  66 * r[0] + 129 * g[0] +  25 * b[0] + 128) >> 8) + 16;
            idx++;
        }
        line += t_width*4;
    }
    */

    idx = 0; line = rgba;
    for ( j = 0 ; j < height ; j+=2 ) {
        pos = line;
        for ( i = 0 ; i < width ; i+=2 ) {

            r[0] = *pos; r[1] = *(pos+t_width*4); pos++;
            g[0] = *pos; g[1] = *(pos+t_width*4); pos++;
            b[0] = *pos; b[1] = *(pos+t_width*4); pos+=2;

            sum[0]  = (( -38 * r[0] -  74 * g[0] + 112 * b[0] + 128) >> 8) + 128;
            sum[1]  = (( 112 * r[0] -  94 * g[0] -  18 * b[0] + 128) >> 8) + 128;

            sum[0] += (( -38 * r[1] -  74 * g[1] + 112 * b[1] + 128) >> 8) + 128;
            sum[1] += (( 112 * r[1] -  94 * g[1] -  18 * b[1] + 128) >> 8) + 128;

            r[0] = *pos; r[1] = *(pos+t_width*4); pos++;
            g[0] = *pos; g[1] = *(pos+t_width*4); pos++;
            b[0] = *pos; b[1] = *(pos+t_width*4); pos+=2;

            sum[0] += (( -38 * r[0] -  74 * g[0] + 112 * b[0] + 128) >> 8) + 128;
            sum[1] += (( 112 * r[0] -  94 * g[0] -  18 * b[0] + 128) >> 8) + 128;

            sum[0] += (( -38 * r[1] -  74 * g[1] + 112 * b[1] + 128) >> 8) + 128;
            sum[1] += (( 112 * r[1] -  94 * g[1] -  18 * b[1] + 128) >> 8) + 128;

            u[idx] = sum[0]/4;
            v[idx] = sum[1]/4;

            idx++;
        }
        line += 2*t_width*4;
    }
}

void CyuvplayerDlg::OnCmenuSaveYuv444()
{
    OnCmenuSaveYuv(YUV444);
}

void CyuvplayerDlg::OnCmenuSaveYuv422()
{
    OnCmenuSaveYuv(YUV422);
}

void CyuvplayerDlg::OnCmenuSaveYuv420()
{
    OnCmenuSaveYuv(YUV420);
}

void CyuvplayerDlg::OnCmenuSaveRgb()
{
    // TODO: Add your command handler code here
    wchar_t buf[MAX_PATH_LEN];
    int ofd;

    int i, j, k;

    unsigned char* tmp;

    if ( started )
        StopTimer();

    wsprintf( buf, L"%s_%d_rgb.bmp", filename, cur );
    CFileDialog    dlg(
            TRUE, _T("BMP"), buf,
            OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT,
            _T("BMP Files (BMP)|*.BMP|")
            );

    if ( IDOK != dlg.DoModal() )
        return;

    CString cpath = dlg.GetPathName();
    wchar_t* path = cpath.GetBuffer(0);

    _wsopen_s( &ofd, path, O_WRONLY|O_BINARY|O_CREAT|O_TRUNC, _SH_DENYWR, _S_IREAD | _S_IWRITE );
    if ( ofd < 0 ) {
        wsprintf( buf, L"Can't Open %s for writing", path );
        MessageBox( buf );

    } else {
        BITMAPFILEHEADER fheader;
        BITMAPINFOHEADER header;

        memset( &fheader, 0, sizeof(BITMAPFILEHEADER) );
        fheader.bfType = 'B' | 'M'<<8;
        fheader.bfOffBits = sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER);
        fheader.bfSize = fheader.bfOffBits + width*height*4;

        memset( &header, 0, sizeof(BITMAPINFOHEADER) );
        header.biSize = sizeof(BITMAPINFOHEADER);

        header.biWidth = width;
        header.biHeight = height;
        header.biPlanes = 1;
        header.biBitCount = 32;

        tmp = new unsigned char[width*height*4];
        for ( j = 0, k = height-1 ; j < height ; j++, k--) {
            for ( i = 0 ; i < width ; i++ ) {
                tmp[(j*width+i)*4+2] = rgba[(k*t_width+i)*4];
                tmp[(j*width+i)*4+1] = rgba[(k*t_width+i)*4+1];
                tmp[(j*width+i)*4] = rgba[(k*t_width+i)*4+2];
            }
        }

        _write( ofd, &fheader, sizeof(BITMAPFILEHEADER) );
        _write( ofd, &header, sizeof(BITMAPINFOHEADER) );
        _write( ofd, tmp, width*height*4 );

        _close(ofd );
        delete tmp;

    }
    cpath.ReleaseBuffer();

    if ( started )
        StartTimer();

}

void CyuvplayerDlg::UpdateFilename(wchar_t* path)
{
    size_t len, start, end;

    len = wcslen(path);
    for ( start = len-1 ; start >= 0 && path[start] != '\\' ; start-- ); start++;
    for ( end = start+1 ; end < len && path[end] != '.' ; end++ );

    wcsncpy( filename, path+start, end-start );
    filename[end-start] = 0;
}

void CyuvplayerDlg::DrawSegment(void)
{
    int i, j, k;

    // erase segment texture
    memset(segment, 0, t_width*t_height*4);

    if (segment_option & SEGMENT16x16) {
        for (j = 0 ; j < height ; j+= 16) {
            for (i = 0 ; i < width ; i+= 16) {
                for (k = 0 ; k < 16 ; k++) {
                    if (j+15 < height && i+k < width) {
                        // horizontal line
                        segment[((j+15)*t_width + i+k )*4   ] = 0;
                        segment[((j+15)*t_width + i+k )*4 +1] = 0;
                        segment[((j+15)*t_width + i+k )*4 +2] = 255;
                        segment[((j+15)*t_width + i+k )*4 +3] = 255;
                    }

                    if (j+k < height && i+15 < width) {
                        // vertical line
                        segment[((j+k )*t_width + i+15)*4   ] = 0;
                        segment[((j+k )*t_width + i+15)*4 +1] = 0;
                        segment[((j+k )*t_width + i+15)*4 +2] = 255;
                        segment[((j+k )*t_width + i+15)*4 +3] = 255;
                    }
                }
            }
        }
    }

    if (segment_option & SEGMENT32x32) {
        for (j = 0 ; j < height ; j+= 32) {
            for (i = 0 ; i < width ; i+= 32) {
                for (k = 0 ; k < 32 ; k++) {
                    if (j+31 < height && i+k < width) {
                        // horizontal line
                        segment[((j+31)*t_width + i+k )*4   ] = 0;
                        segment[((j+31)*t_width + i+k )*4 +1] = 255;
                        segment[((j+31)*t_width + i+k )*4 +2] = 0;
                        segment[((j+31)*t_width + i+k )*4 +3] = 255;
                    }

                    if (j+k < height && i+31 < width) {
                        // vertical line
                        segment[((j+k )*t_width + i+31)*4   ] = 0;
                        segment[((j+k )*t_width + i+31)*4 +1] = 255;
                        segment[((j+k )*t_width + i+31)*4 +2] = 0;
                        segment[((j+k )*t_width + i+31)*4 +3] = 255;
                    }
                }
            }
        }
    }

    if (segment_option & SEGMENT64x64) {
        for (j = 0 ; j < height ; j+= 64) {
            for (i = 0 ; i < width ; i+= 64) {
                for (k = 0 ; k < 64 ; k++) {
                    if (j+63 < height && i+k < width) {
                        // horizontal line
                        segment[((j+63)*t_width + i+k )*4   ] = 255;
                        segment[((j+63)*t_width + i+k )*4 +1] = 0;
                        segment[((j+63)*t_width + i+k )*4 +2] = 0;
                        segment[((j+63)*t_width + i+k )*4 +3] = 255;
                    }

                    if (j+k < height && i+63 < width) {
                        // vertical line
                        segment[((j+k )*t_width + i+63)*4   ] = 255;
                        segment[((j+k )*t_width + i+63)*4 +1] = 0;
                        segment[((j+k )*t_width + i+63)*4 +2] = 0;
                        segment[((j+k )*t_width + i+63)*4 +3] = 255;
                    }
                }
            }
        }
    }

    OpenGLView->LoadSegmentTexture(segment);
}
