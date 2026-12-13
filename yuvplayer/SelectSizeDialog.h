#pragma once

// CSelectSizeDialog dialog - shows YUV size candidates with inline custom w/h inputs
// and YUV color format selector (420 default)

class CSelectSizeDialog : public CDialog
{
    DECLARE_DYNAMIC(CSelectSizeDialog)

public:
    CSelectSizeDialog(CWnd* pParent = NULL);
    virtual ~CSelectSizeDialog();

    enum { IDD = IDD_SELECT_SIZE };

    // inputs
    void SetCandidates(const int (*sizeWHcand)[2], int nTotal, __int64 fileSize);
    void SetCustomInit(UINT w, UINT h) { m_customW = w; m_customH = h; }
    void SetInitColor(UINT nIDcolor); // select combo value matching ID_COLOR_*

    // outputs
    int  m_selectedIdx; // 0..nCand-1 for candidate, nCand for custom
    BOOL m_isCustom;
    UINT m_customW;
    UINT m_customH;
    UINT m_colorID;     // ID_COLOR_* selected with the format combo
    int  m_selW;        // selected candidate size (valid when !m_isCustom)
    int  m_selH;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg void OnRadioClicked(UINT nID);
    afx_msg void OnEnChangeCustom();
    afx_msg void OnFormatClicked(UINT nID);
    DECLARE_MESSAGE_MAP()

private:
    void UpdateCandidates();
    void UpdateCustomEnable();
    void CreateRadios();
    void LayoutControls();
    __int64 FrameBytes(int w, int h) const;

    const int (*m_sizeWHcand)[2];
    int  m_nTotal;
    int  m_candW[64];
    int  m_candH[64];
    __int64 m_candFrames[64];
    int  m_nCand;
    __int64 m_fileSize;
    int  m_format; // 0:420 1:422 2:444 3:NV12 4:420p10le 5:422p10le 6:444p10le

    CArray<CButton*, CButton*> m_radios;
};
