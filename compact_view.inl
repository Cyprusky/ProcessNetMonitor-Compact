// Coordinates are in 96-DPI logical pixels. Content, hit tests and the
// acrylic coverage passes use the same metric conversions.
int CTooltipPopup::CompactRows() const {
    RECT work{}, screen{};
    PNM_GetWorkAreaForRect(m_last_anchor,work,screen);
    int space=int((work.bottom-work.top)/m_dpi_scale)-12;
    return std::clamp((space-320-(m_status.empty()?0:22))/31,1,5);
}

void CTooltipPopup::SortCompactRows() {
    const bool down=m_sortDown, asc=m_ascending;
    // Stable secondary direction prevents an active download from being
    // pushed below zero-traffic rows while sorting by upload and vice versa.
    auto order=[=](const ProcDisplayInfo& a,const ProcDisplayInfo& b) {
        double x=down?a.speed_down:a.speed_up;
        double y=down?b.speed_down:b.speed_up;
        if(x!=y) return asc?x<y:x>y;
        double otherA=down?a.speed_up:a.speed_down;
        double otherB=down?b.speed_up:b.speed_down;
        if(otherA!=otherB) return otherA>otherB;
        return _wcsicmp(a.name.c_str(),b.name.c_str())<0;
    };
    std::partial_sort(m_procs.begin(),m_procs.begin()+min(m_procs.size(),size_t(MAX_SHOW)),m_procs.end(),order);
}

void CTooltipPopup::DrawContent(HDC dc,int w,int h,bool content_only) {
    DrawBackground(dc,w,h,content_only);
    const int saved=SaveDC(dc);
    SetBkMode(dc,TRANSPARENT);
    auto px=[&](int u){return int(std::lround(u*m_dpi_scale));};
    const bool dark=UseTextTheme();
    const COLORREF fg=GetTextColor(),sub=dark?RGB(195,200,207):RGB(83,92,102);
    const COLORREF up=dark?RGB(255,167,99):RGB(173,78,8);
    const COLORREF dn=dark?RGB(98,217,158):RGB(9,120,70);
    const COLORREF line=dark?RGB(69,71,76):RGB(222,226,230);
    const COLORREF rowline=dark?RGB(59,61,66):RGB(235,237,240);
    const COLORREF wash=dark?RGB(58,61,66):RGB(235,239,243);
    const COLORREF blue=dark?RGB(121,187,255):RGB(27,100,173);
    const int pad=px(18), end=w-pad, half=w/2, thick=max(1,px(1));
    auto box=[&](int x,int y,int x2,int bottom,COLORREF c){
        if(x2<=x || bottom<=y) return;
        RECT r{x,y,x2,bottom};
        SetDCBrushColor(dc,c);
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    };
    auto stroke=[&](int x,int y,int x2,int y2,COLORREF c) {
        SelectObject(dc,GetStockObject(DC_PEN)); SetDCPenColor(dc,c);
        MoveToEx(dc,x,y,nullptr);LineTo(dc,x2,y2);SetPixelV(dc,x2,y2,c);
    };
    auto text=[&](const wchar_t* value,HFONT font,COLORREF c,int left,int y,int right,int bottom,UINT align=DT_LEFT) {
        if(right<=left) return;
        SelectObject(dc,font?font:m_font_normal); SetTextColor(dc,c);
        RECT r{left,y,right,bottom};
        DrawTextW(dc,value,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
    };
    auto extent=[&](const wchar_t* s,HFONT font) {
        SelectObject(dc,font?font:m_font_normal); SIZE sz{};
        GetTextExtentPoint32W(dc,s,lstrlenW(s),&sz);return int(sz.cx);
    };
    auto divider=[&](int y){box(1,y,w-1,y+thick,line);};
    auto speedStr=[](double n){
        wchar_t buf[48]{};
        if(n>=1073741824.0) swprintf_s(buf,L"%.2f GB/s",n/1073741824.0);
        else FormatSpeed(n,buf,48);
        return std::wstring(buf);
    };
    auto header=[&](int x,double rate,bool upload){
        COLORREF c=upload?up:dn;
        text(upload?L"↑ 实时上传":L"↓ 实时下载",m_font_small,c,x,px(10),x+half-pad,px(32));
        const auto& host=m_taskbarRate[upload ? 0 : 1];
        const auto speed=host.empty() ? speedStr(rate) : host;
        // The host allows both compact units (12MB/s) and hidden units.
        auto first=speed.find_first_not_of(L" \t");
        if(first==std::wstring::npos) return;
        auto pos=speed.find_first_not_of(L"0123456789.,",first);
        const auto number=pos==first ? speed.substr(first) : speed.substr(first,pos-first);
        const auto suffix=pos==first ? std::wstring::npos : speed.find_first_not_of(L" \t",pos);
        const auto unit=suffix==std::wstring::npos ? std::wstring{} : speed.substr(suffix);
        int right=x+half-pad-px(6);
        int room=right-x-extent(unit.c_str(),m_font_small)-px(6);
        HFONT font=extent(number.c_str(),m_big)<=room ? m_big : m_bold;
        int split=x+min(room,extent(number.c_str(),font))+px(6);
        text(number.c_str(),font,fg,x,px(31),split,px(64));
        text(unit.c_str(),m_font_small,sub,split,px(39),right,px(63));
    };
    header(pad,m_total_up,true);header(half+pad,m_total_down,false);
    box(half,px(14),half+thick,px(62),line);
    int top=px(76);
    if(!m_status.empty()){
        text(m_status.c_str(),m_font_small,up,pad,px(66),end,px(88));
        top+=px(22);
    }
    divider(top);
    m_rcHostToggle=m_rcHostBody=m_rcHostTrack=m_rcHostThumb={};
    m_host_scroll_max=0;
    int col=px(84), tx=end-col, ty=top+px(4), bottom=top+px(36);
    m_rcSectionUp={tx-col+px(4),ty,tx,bottom};
    m_rcSectionDown={tx+px(4),ty,end,bottom};
    m_rcDetailBtn={pad+px(73),ty,tx-col-px(6),bottom};
    text(L"进程",m_font_label,sub,pad,ty,pad+px(31),bottom);
    int mid=(ty+bottom)/2;
    box(pad+px(31),mid-px(8),pad+px(66),mid+px(8),wash);
    text(m_usingEtw?L"ETW":L"TCP",m_font_tag,sub,pad+px(31),ty,pad+px(66),bottom,DT_CENTER);
    if(m_hover_btn)box(m_rcDetailBtn.left,ty+px(3),m_rcDetailBtn.right,bottom-px(3),wash);
    text(L"查看详细 ›",m_font_label,blue,m_rcDetailBtn.left,ty,m_rcDetailBtn.right,bottom,DT_CENTER);
    auto head=[&](RECT r,bool down,bool hot){
        const bool active=down==m_sortDown;
        COLORREF c=active?(down?dn:up):sub;
        if(hot)box(r.left,r.top+px(3),r.right,r.bottom-px(3),wash);
        text(down?L"下载":L"上传",m_font_label,c,r.left,r.top,r.right-px(16),r.bottom,DT_RIGHT);
        if(active) {
            int x=r.right-px(7),s=m_ascending?-1:1;
            stroke(x-px(3),mid-s*px(1),x,mid+s*px(2),c);
            stroke(x+px(3),mid-s*px(1),x,mid+s*px(2),c);
        }
    };
    head(m_rcSectionUp,false,m_hover_up);head(m_rcSectionDown,true,m_hover_down);
    const int rows=m_displayRows;
    const COLORREF danger=dark?RGB(255,154,149):RGB(182,46,41);
    const COLORREF tint=dark?RGB(89,49,52):RGB(252,226,224);
    const COLORREF rowWash=dark?RGB(54,58,64):RGB(237,242,247);
    if(m_procs.empty())text(L"暂无进程流量",m_font_small,sub,pad,bottom,end,bottom+px(rows*31),DT_CENTER);
    for(int i=0;i<rows && i<int(m_procs.size());i++){
        const auto& row=m_procs[i];
        int y=bottom+px(i*31), y2=bottom+px((i+1)*31), cy=(y+y2)/2;
        int edge=tx-col, cx=edge-px(14);
        m_rowRects[i]={pad-px(6),y,end+px(6),y2};
        m_endRects[i]={cx-px(12),cy-px(12),cx+px(12),cy+px(12)};
        const bool hot=m_hotRow==i;
        if(hot)box(pad-px(6),y,end+px(6),y2,rowWash);
        if(i)box(pad,y,end,y+thick,rowline);
        int size=px(19);
        HICON icon=LookupProcessIcon(row.exe_path);
        if(!icon) icon=LoadIconW(nullptr,IDI_APPLICATION);
        if(icon)DrawIconEx(dc,pad,cy-size/2,icon,size,size,0,nullptr,DI_NORMAL);
        int right=hot?edge-px(29):edge-px(2);
        if(row.members.size()>1){
            auto count=L" ("+std::to_wstring(row.members.size())+L")";
            int countWidth=extent(count.c_str(),m_font_label);
            int left=min(right-countWidth,pad+px(27)+extent(row.name.c_str(),m_font_small));
            text(count.c_str(),m_font_label,sub,left,y,left+countWidth,y2);
            right=left;
        }
        text(row.name.c_str(),m_font_small,fg,pad+px(27),y,right,y2);
        if(hot && m_canEnd){
            // Paint and hit-test at the boundary of the name column. Do
            // not move either speed column or resize the host window.
            COLORREF bg=m_endHot?danger:tint;
            SelectObject(dc,GetStockObject(NULL_PEN));
            SelectObject(dc,GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc,bg);
            RoundRect(dc,cx-px(11),cy-px(11),cx+px(11)+1,cy+px(11)+1,px(8),px(8));
            COLORREF ink=m_endHot?(dark?RGB(65,12,10):RGB(255,255,255)):danger;
            int k=px(4);
            HPEN pen=CreatePen(PS_SOLID,max(1,int(std::lround(1.45*m_dpi_scale))),ink);
            if(pen){
                auto old=SelectObject(dc,pen);
                MoveToEx(dc,cx-k,cy-k,nullptr);LineTo(dc,cx+k+1,cy+k+1);
                MoveToEx(dc,cx-k,cy+k,nullptr);LineTo(dc,cx+k+1,cy-k-1);
                SelectObject(dc,old);DeleteObject(pen);
            }
        }else if(hot){
            int k=px(5),s=px(3);
            box(cx-k,cy-px(1),cx+k+1,cy+px(6),sub);
            box(cx,cy+px(1),cx+thick,cy+px(4),rowWash);
            stroke(cx-s,cy,cx-s,cy-px(5),sub);
            stroke(cx+s,cy,cx+s,cy-px(5),sub);
            stroke(cx-s,cy-px(5),cx+s,cy-px(5),sub);
        }
        auto cell=[&](int edge,double speed,COLORREF color){
            auto str=speedStr(speed);
            HFONT f=extent(str.c_str(),m_font_small)>col-px(3)?m_font_label:m_font_small;
            text(str.c_str(),f,speed<0.01?sub:color,edge-col+px(2),y,edge,y2,DT_RIGHT);
        };
        cell(tx,row.speed_up,up);cell(end,row.speed_down,dn);
    }
    int base=bottom+px(31*rows+9);
    divider(base);
    auto bytes=[](double b) {
        wchar_t s[48]{};
        if(b<0)return std::wstring(L"—");
        if(b>=1099511627776.0)swprintf_s(s,L"%.2f TB",b/1099511627776.0);
        else FormatBytes(static_cast<uint64_t>(b),s,48);
        return std::wstring(s);
    };
    auto& m=m_machine;
    const double total=m.tx>=0 && m.rx>=0?m.tx+m.rx:-1;
    text(L"今日流量",m_font_small,fg,pad,base+px(9),half,base+px(34));
    text(bytes(total).c_str(),m_bold,fg,half,base+px(9),end,base+px(34),DT_RIGHT);
    int bar=base+px(40), barH=px(5);
    box(pad,bar,end,bar+barH,line);
    if(total>0){
        int mark=pad+int(std::lround((end-pad)*m.tx/total));
        box(pad,bar,mark,bar+barH,RGB(235,145,57));
        box(mark+(mark>pad?px(2):0),bar,end,bar+barH,RGB(52,177,120));
    }
    text((L"↑ "+bytes(m.tx)).c_str(),m_font_label,up,pad,base+px(48),half,base+px(71));
    text((L"↓ "+bytes(m.rx)).c_str(),m_font_label,dn,half,base+px(48),end,base+px(71),DT_RIGHT);
    divider(base+px(80));
    text(L"内存",m_font_small,fg,pad,base+px(90),half,base+px(113));
    wchar_t mem[64]=L"—";
    if(m.capacity>0)swprintf_s(mem,L"%.2f / %.2f GB",m.ram/1073741824.0,m.capacity/1073741824.0);
    text(mem,m_font_small,fg,pad+px(42),base+px(90),end,base+px(113),DT_RIGHT);
    bar=base+px(118);
    box(pad,bar,end,bar+barH,line);
    if(m.capacity>0)box(pad,bar,pad+int((end-pad)*std::clamp(m.ram/m.capacity,0.,1.)),bar+barH,RGB(66,132,201));
    const wchar_t* titles[]={L"CPU 频率",L"显卡",L"硬盘"};
    double vals[]={m.cpu,m.gpu,m.disk};
    for(int i=0;i<3;i++) {
        int x=pad+(end-pad)*i/3, right=pad+(end-pad)*(i+1)/3;
        int y=base+px(145), unit=px(1);
        if(i)box(x,base+px(135),x+thick,base+px(176),line);
        int c=(x+right-extent(titles[i],m_font_label)-px(19))/2+px(7);
        auto lineAt=[&](int a,int b,int d,int e){stroke(c+px(a),y+px(b),c+px(d),y+px(e),sub);};
        auto outline=[&](int a,int b,int d,int e){
            lineAt(a,b,d,b);lineAt(a,b,a,e);lineAt(d,b,d,e);lineAt(a,e,d,e);
        };
        if(i==0) {
            outline(-5,-5,5,5); outline(-2,-2,2,2);
            for(int k:{-3,3}){lineAt(k,-7,k,-5);lineAt(k,5,k,7);lineAt(-7,k,-5,k);lineAt(5,k,7,k);}
        }else if(i==1){
            outline(-6,-5,6,3);lineAt(0,3,0,6);lineAt(-3,6,3,6);
            for(int j=-3;j<=3;j+=3)lineAt(j,1,j,-1-j/3);
        }else{
            outline(-6,0,6,5);lineAt(-6,0,-4,-5);lineAt(-4,-5,4,-5);lineAt(4,-5,6,0);
            box(c-px(4),y+px(2),c-px(2),y+px(2)+unit,sub);
        }
        text(titles[i],m_font_label,sub,c+px(12),base+px(133),right,base+px(157));
        wchar_t val[48]=L"—";
        if(i==0 && vals[0]>0) swprintf_s(val,L"%.2f GHz",vals[0]);
        if(i && vals[i]>=0 && vals[i]<=100)swprintf_s(val,L"%.0f%%",vals[i]);
        text(val,m_bold,fg,x,base+px(156),right,base+px(179),DT_CENTER);
    }
    if(saved)RestoreDC(dc,saved);
}
