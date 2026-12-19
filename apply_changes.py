"""Local overlay for a single pinned upstream revision. Ranges are zero-based, end-exclusive."""
from hashlib import sha256


def apply(src):
    # Reuse the capture engines' owner timestamps. Never identify an
    # executable by the displayed name or by a PID alone.
    patch(src / 'capture.h',
          '606f47ab28e798cd48fa2570bea2abc6eb93408bbb6ebdc2a5680cb70575ad27',
          '7971b5478ce372952c3d55c96d74b0da56ea7845da654ea75aade924775a4ce2', [
        (28, 28, '    ULONGLONG owner_ct = 0;\n'),
    ])
    patch(src / 'capture.cpp',
          '4fc55a09ca3020f050226fec92860207732f340fbc3eb4656b57db0f7fe8162d',
          '8356e9b22f8f84ef81349aa48fc799ab1cd71cda4ace7cb6a4ebd0777fd66012', [
        (955, 955,
            '        auto stamp = m_owner_stamps.find(pid);\n'
            '        if (stamp != m_owner_stamps.end()) result.back().owner_ct = stamp->second.ct;\n'),
    ])
    patch(src / 'etw_capture.cpp',
          '40ed57b54fc9fe06e2fbbb840d3c300a3c0bbb9818b56c8504e99ffa892a1a21',
          '4149ef1548143c54b88765b52eda3b3f6f106484da38232419b36c00dcc332eb', [
        (905, 905, '            pt.owner_ct = c.owner_ct;\n'),
    ])
    patch(src / 'resource.rc',
          '18f2162da7d45bb4e20ca78da22770936b3c2997b8ce90ccabc1067a2e194892',
          '35ebabce7410f0877fa6462771da4e971eebed2b5ff4518acf50b2a6abb2deb4', [
        (3, 3, '#include "compact_dialog.rc2"\n'),
    ])
    patch(src / 'plugin_main.cpp',
          '24c988555bc73eab2b1379880528eb6f1dafb807ce7be675a3d0eb5c3372b6a4',
          '6eef021992ed501e789810f4a82d62c7e8141e6dceeb05ec1b4cb8279fb55461', [
        (905, 905, '        m_popup.SetTrafficSource(m_cached_uses_etw);\n'),
        (909, 909, '    UpdateHostTooltip();\n'),
        (1147, 1148, '    case TMI_DESCRIPTION: return L"Compact v1.1.1 · 实时进程网速与进程管理";\n'),
        (1170, 1171, '    m_tooltip_api = false; // Stock 1.86, read individual counters only.\n'),
        (1483, 1554, '#include "compact_data.inl"\n'),
        (1566, 1566, '        m_popup.SetTrafficSource(m_cached_uses_etw);\n'),
        (1582, 1583,
            '    if (!m_popup_created || !m_detail.GetPopupEnabled()) {\n'
            '        meterHint.Select(nullptr);\n'
            '        return;\n'
            '    }\n'),
        (1618, 1618, '    meterHint.Select(tm_wnd ? (is_taskbar ? hover_wnd : tm_wnd) : nullptr);\n'),
        (1706, 1706, '            m_popup.SetTrafficSource(m_cached_uses_etw);\n'),
    ])

    patch(src / 'tooltip_popup.h',
          '7b8c578c67cf998ca8ea5458c6042d6861d6b0baa39e3b5f2c95b8c6f2b0c87a',
          '675ed8574b2bccf36f8fabcad873c4263f02f30c1a9f65109f8724ebb0219590', [
        (21, 21,
            '    struct Member {\n'
            '        DWORD pid;\n'
            '        ULONGLONG created;\n'
            '        std::wstring path;\n'
            '        double up, down;\n'
            '    };\n'),
        (26, 26, '        std::vector<Member> members;\n'),
        (28, 28,
            '    struct MachineSample {\n'
            '        double tx=-1,rx=-1,cpu=-1,gpu=-1,disk=-1,ram=0,capacity=0;\n'
            '    };\n'
            '    void SetMachineSample(MachineSample sample) {m_machine=sample;}\n'
            '    void SetTaskbarRate(bool up,const std::wstring& value) {m_taskbarRate[up ? 0 : 1]=value;}\n'
            '    void SetTrafficSource(bool etw) {m_usingEtw=etw;}\n'),
        (160, 160,
            '    friend struct CompactViewTest;\n'
            '    MachineSample m_machine;\n'
            '    std::wstring m_taskbarRate[2];\n'
            '    bool m_usingEtw=false, m_sortDown=false, m_ascending=false;\n'
            '    HFONT m_font_label=nullptr, m_font_tag=nullptr, m_big=nullptr, m_bold=nullptr;\n'
            '    int m_displayRows=5;\n'
            '    int CompactRows() const;\n'
            '    void SortCompactRows();\n'),
        (354, 354,
            '    RECT m_rowRects[MAX_SHOW]{}, m_endRects[MAX_SHOW]{};\n'
            '    int m_hotRow=-1;\n'
            '    bool m_canEnd=false, m_endHot=false, m_endDown=false;\n'
            '    void ReplaceRows(const std::vector<ProcDisplayInfo>& rows, const wchar_t* status);\n'
            '    void HoverRow(POINT pt);\n'
            '    void ClearRowHover();\n'
            '    bool EndHit(POINT pt) const;\n'
            '    void ReleaseEnd(POINT pt);\n'
            '    void ConfirmEnd(ProcDisplayInfo snapshot);\n'),
    ])

    patch(src / 'tooltip_popup.cpp',
          '6e4f27d90e41f749a950e4050788dd95d868db8c6724805a4869d1d65f0eb2cc',
          '4c7da0a2d4affefed290394c2345cbbc668229a3addb91df309a56d3578060ec', [
        (475, 475, '    for(HFONT font : {m_font_label,m_font_tag,m_big,m_bold}) if(font) DeleteObject(font);\n'),
        (620, 620, '        ClearRowHover();\n'),
        (650, 650, '            HoverRow(pt);\n'),
        (672, 673, '                      (EndHit(pt) || PtInRect(&m_rcDetailBtn, pt) || PtInRect(&m_rcSectionUp,pt) || PtInRect(&m_rcSectionDown,pt))\n'),
        (681, 681,
            '            if(EndHit(pt)) {\n'
            '                SetCapture(m_hwnd);\n'
            '                m_endDown=GetCapture()==m_hwnd;\n'
            '                return 0;\n'
            '            }\n'
            '            if(PtInRect(&m_rcSectionUp,pt) || PtInRect(&m_rcSectionDown,pt)) {\n'
            '                ClearRowHover();\n'
            '                bool down=PtInRect(&m_rcSectionDown,pt)!=FALSE;\n'
            '                m_ascending=(down==m_sortDown) && !m_ascending;\n'
            '                m_sortDown=down;\n'
            '                SortCompactRows();\n'
            '                InvalidateRect(m_hwnd,nullptr,FALSE);\n'
            '                return 0;\n'
            '            }\n'),
        (703, 703,
            '        if(m_endDown){ReleaseEnd({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}\n'
            '        EndHostScrollDrag();\n'
            '        return 0;\n'),
        (704, 704, '        ClearRowHover();\n'),
        (708, 708, '        m_endDown=false;\n'),
        (775, 775, '    ClearRowHover();\n'),
        (859, 864, 'int CTooltipPopup::ProcessColumnWidth() const { return int(std::lround(372*m_dpi_scale)); }\n'),
        (879, 887,
            'void CTooltipPopup::CalcLayout(int& width,int& height) const {\n'
            '    width=ProcessColumnWidth();\n'
            '    height=int(std::lround((310+31*m_displayRows+(m_status.empty()?0:22))*m_dpi_scale));\n'),
        (888, 892, ''),
        (1668, 1805, '#include "compact_actions.inl"\n#include "compact_view.inl"\n'),
        (2158, 2159, '    ReplaceRows(procs,status);\n'),
        (2186, 2186, '    m_displayRows=CompactRows();\n'),
        (2215, 2216, '    ReplaceRows(procs,status);\n'),
        (2352, 2352, '    m_displayRows=CompactRows();\n'),
        (2354, 2355, '    ICON_SIZE     = int(std::lround(19 * s));\n'),
        (2368, 2368, '    for(HFONT font : {m_font_label,m_font_tag,m_big,m_bold}) if(font) DeleteObject(font);\n'),
        (2380, 2380,
            '    auto create=[&](int size,int weight,const wchar_t* face){\n'
            '        return CreateFontW(-int(std::lround(size*m_dpi_scale)),0,0,0,weight,FALSE,FALSE,FALSE,\n'
            '            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,face);\n'
            '    };\n'
            '    m_big=create(24,FW_SEMIBOLD,L"Segoe UI");\n'
            '    m_bold=create(14,FW_SEMIBOLD,L"Segoe UI");\n'
            '    m_font_label=create(12,FW_NORMAL,L"Microsoft YaHei UI");\n'
            '    m_font_tag=create(11,FW_SEMIBOLD,L"Segoe UI");\n'),
        (2391, 2391, '    ClearRowHover();\n'),
    ])


def patch(path, before, after, edits):
    source = path.read_text(encoding="utf-8-sig")
    if sha256(source.encode()).hexdigest() != before:
        raise ValueError("Unexpected input for " + path.name)
    lines = source.splitlines(keepends=True)
    for start, end, replacement in reversed(edits):
        lines[start:end] = [replacement]
    result = "".join(lines).encode()
    if sha256(result).hexdigest() != after:
        raise ValueError("Patch failed for " + path.name)
    path.write_bytes(result)
