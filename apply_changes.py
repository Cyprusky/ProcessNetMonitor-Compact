"""Local overlay for a single pinned upstream revision. Ranges are zero-based, end-exclusive."""
from hashlib import sha256


def apply(src):
    patch(src / 'plugin_main.cpp',
          '24c988555bc73eab2b1379880528eb6f1dafb807ce7be675a3d0eb5c3372b6a4',
          '87251dac60436092f64437c4f24fbdae01eb0f0d55ac8fb9bee76a2b2e4a76af', [
        (905, 905, '        m_popup.SetTrafficSource(m_cached_uses_etw);\n'),
        (909, 909, '    UpdateHostTooltip();\n'),
        (1147, 1148, '    case TMI_DESCRIPTION: return L"实时进程网速 · 合并浮窗（本地定制版）";\n'),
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
          'f29be08f69489b278b88882bd3846ae8427df994cc08b7e4fe12256b7944d512', [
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
    ])

    patch(src / 'tooltip_popup.cpp',
          '6e4f27d90e41f749a950e4050788dd95d868db8c6724805a4869d1d65f0eb2cc',
          '33c84b9a92d75bbeb1ecb02aa1fb245ef738aab209310fbd3782dab2f7adbf63', [
        (475, 475, '    for(HFONT font : {m_font_label,m_font_tag,m_big,m_bold}) if(font) DeleteObject(font);\n'),
        (672, 673, '                      (PtInRect(&m_rcDetailBtn, pt) || PtInRect(&m_rcSectionUp,pt) || PtInRect(&m_rcSectionDown,pt))\n'),
        (681, 681,
            '            if(PtInRect(&m_rcSectionUp,pt) || PtInRect(&m_rcSectionDown,pt)) {\n'
            '                bool down=PtInRect(&m_rcSectionDown,pt)!=FALSE;\n'
            '                m_ascending=(down==m_sortDown) && !m_ascending;\n'
            '                m_sortDown=down;\n'
            '                SortCompactRows();\n'
            '                InvalidateRect(m_hwnd,nullptr,FALSE);\n'
            '                return 0;\n'
            '            }\n'),
        (859, 864, 'int CTooltipPopup::ProcessColumnWidth() const { return int(std::lround(372*m_dpi_scale)); }\n'),
        (879, 887,
            'void CTooltipPopup::CalcLayout(int& width,int& height) const {\n'
            '    width=ProcessColumnWidth();\n'
            '    height=int(std::lround((310+31*m_displayRows+(m_status.empty()?0:22))*m_dpi_scale));\n'),
        (888, 892, ''),
        (1668, 1805, '#include "compact_view.inl"\n'),
        (2159, 2159, '    SortCompactRows();\n'),
        (2186, 2186, '    m_displayRows=CompactRows();\n'),
        (2216, 2216, '    SortCompactRows();\n'),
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
