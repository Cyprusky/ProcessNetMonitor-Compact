// Borderless modal over the existing popup. Only repaint the plugin's own
// view into the backing bitmap. Nothing is read from the desktop.
struct Card {
    int width,height,left,top,right,bottom,step,visible;
    float scale;
    bool dark,multi;
    COLORREF ink,sub,face,footer,line,over,up,down,blue;
    HFONT title=nullptr,strong=nullptr,body=nullptr,labelFont=nullptr;
    HDC back=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    HICON icon=nullptr;
    int px(int v) const {return int(std::lround(v*scale));}
    HFONT font(int n,int weight=FW_NORMAL){
        return CreateFontW(-px(n),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    }
    Card(int w,int h,float dpi,bool night,bool grouped,int entries,HICON img):
        width(w),height(h),scale(dpi),dark(night),multi(grouped){
        left=(w-px(336))/2;right=w-left;
        step=px(35);
        visible=multi?min(entries,max(1,(height-px(234))/step)):0;
        top=(height-px(210)-visible*step)/2;bottom=height-top;
        ink=dark?RGB(242,242,242):RGB(30,32,37);
        sub=dark?RGB(193,201,210):RGB(83,94,108);
        face=dark?RGB(48,48,50):RGB(255,255,255);
        footer=dark?RGB(37,37,38):RGB(249,249,249);
        line=dark?RGB(66,68,72):RGB(220,224,228);
        over=dark?RGB(53,59,66):RGB(237,241,245);
        up=dark?RGB(255,166,97):RGB(179,73,0);
        down=dark?RGB(93,213,162):RGB(0,121,78);
        blue=dark?RGB(129,189,255):RGB(1,101,198);
        title=font(16,FW_SEMIBOLD);strong=font(14,FW_SEMIBOLD);body=font(13);labelFont=font(12);
        icon=CopyIcon(img?img:LoadIconW(nullptr,IDI_APPLICATION));
        HDC display=GetDC(nullptr);
        back=CreateCompatibleDC(display);
        bitmap=CreateCompatibleBitmap(display,width,height);
        ReleaseDC(nullptr,display);
        if(back && bitmap)old=SelectObject(back,bitmap);
    }
    Card(const Card&)=delete;
    Card& operator=(const Card&)=delete;
    ~Card(){
        if(old)SelectObject(back,old);
        if(bitmap)DeleteObject(bitmap);
        if(back)DeleteDC(back);
        for(HFONT f:{title,strong,body,labelFont})if(f)DeleteObject(f);
        if(icon)DestroyIcon(icon);
    }
    static void fill(HDC dc,int x,int y,int r,int b,COLORREF bg){
        RECT area{x,y,r,b};
        SetDCBrushColor(dc,bg);
        FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    static void rounded(HDC dc,int x,int y,int r,int b,int radius,COLORREF bg,COLORREF edge){
        auto pen=SelectObject(dc,GetStockObject(DC_PEN));
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,edge);SetDCBrushColor(dc,bg);
        RoundRect(dc,x,y,r,b,radius*2,radius*2);
        SelectObject(dc,brush);SelectObject(dc,pen);
    }
    static void text(HDC dc,const std::wstring& s,HFONT f,COLORREF c,
                     int x,int y,int r,int b,UINT align=DT_LEFT){
        RECT rc{x,y,r,b};
        auto prev=SelectObject(dc,f);
        SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,s.c_str(),-1,&rc,align|DT_SINGLELINE|DT_END_ELLIPSIS|DT_VCENTER|DT_NOPREFIX);
        SelectObject(dc,prev);
    }
    void prepare(const Row& row,size_t originalCount){
        // The completed panel and its scrim are cached while this dialog is open.
        HDC mask=CreateCompatibleDC(back);
        HBITMAP pixel=CreateCompatibleBitmap(back,1,1);
        auto prev=SelectObject(mask,pixel);
        SetPixelV(mask,0,0,dark?RGB(0,0,0):RGB(10,20,39));
        BLENDFUNCTION alpha{AC_SRC_OVER,0,BYTE(dark?112:51),0};
        AlphaBlend(back,0,0,width,height,mask,0,0,1,1,alpha);
        SetPixelV(mask,0,0,RGB(0,0,0));
        alpha.SourceConstantAlpha=dark?12:5;
        for(int i=12;i>=1;--i){
            int saved=SaveDC(back);
            HRGN clip=CreateRoundRectRgn(left-px(i),top-px(i/2),right+px(i),bottom+px(i+4),px(16+i),px(16+i));
            SelectClipRgn(back,clip);
            AlphaBlend(back,0,0,width,height,mask,0,0,1,1,alpha);
            RestoreDC(back,saved);DeleteObject(clip);
        }
        SelectObject(mask,prev);DeleteObject(pixel);DeleteDC(mask);
        int x=left+px(17),r=right-px(17),foot=bottom-px(60);
        rounded(back,left,top,right,bottom,px(8),footer,line);
        int saved=SaveDC(back);
        IntersectClipRect(back,left,top,right,foot);
        rounded(back,left,top,right,bottom,px(8),face,line);
        RestoreDC(back,saved);
        fill(back,left+1,foot,right-1,foot+1,line);
        std::wstring name=row.name+L".exe";
        if(multi){
            DrawIconEx(back,x,top+px(20),icon,px(18),px(18),0,nullptr,DI_NORMAL);
            text(back,name,title,ink,x+px(25),top+px(16),r,top+px(42));
            auto msg=L"有 "+std::to_wstring(originalCount)+L" 个同名进程，请选择要结束的一个。";
            if(row.members.size()!=originalCount)
                msg=L"共 "+std::to_wstring(originalCount)+L" 个同名进程，列出可操作的 "+std::to_wstring(row.members.size())+L" 个。";
            text(back,msg,body,sub,x,top+px(48),r,top+px(71));
            int edge=r-(visible<int(row.members.size())?GetSystemMetrics(SM_CXVSCROLL):0);
            text(back,L"PID",labelFont,sub,x+px(23),top+px(76),x+px(98),top+px(102));
            text(back,L"上传",labelFont,sub,x+px(94),top+px(76),edge-px(94),top+px(102),DT_RIGHT);
            text(back,L"下载",labelFont,sub,edge-px(92),top+px(76),edge,top+px(102),DT_RIGHT);
            fill(back,x,top+px(103)-1,r,top+px(103),line);
        }else{
            text(back,L"确定要结束此进程吗？",title,ink,x,top+px(16),r,top+px(42));
            DrawIconEx(back,x,top+px(61),icon,px(26),px(26),0,nullptr,DI_NORMAL);
            text(back,name,strong,ink,x+px(36),top+px(51),r,top+px(74));
            const auto& m=row.members[0];
            wchar_t a[48]{},b[48]{},msg[150]{};
            FormatSpeed(m.up,a,48);FormatSpeed(m.down,b,48);
            swprintf_s(msg,L"PID %lu    ↑ %s    ↓ %s",m.pid,a,b);
            text(back,msg,labelFont,sub,x+px(36),top+px(74),r,top+px(96));
        }
        text(back,L"强制结束进程可能导致未保存的内容丢失。",body,sub,x,foot-px(37),r,foot-px(13));
    }
    void position(HWND dlg){
        RECT owner{};
        GetWindowRect(GetParent(dlg),&owner);
        SetWindowPos(dlg,HWND_TOPMOST,owner.left,owner.top,width,height,SWP_NOACTIVATE);
        HRGN clip=CreateRoundRectRgn(0,0,width+1,height+1,px(12),px(12));
        if(!SetWindowRgn(dlg,clip,FALSE))DeleteObject(clip);
        int x=left+px(17),r=right-px(17),mid=width/2;
        if(multi){
            HWND list=GetDlgItem(dlg,PNM_END_LIST);
            SendMessageW(list,LB_SETITEMHEIGHT,0,step);
            MoveWindow(list,x,top+px(103),r-x,step*visible,FALSE);
        }
        MoveWindow(GetDlgItem(dlg,IDCANCEL),x,bottom-px(46),mid-px(5)-x,px(33),FALSE);
        MoveWindow(GetDlgItem(dlg,IDOK),mid+px(5),bottom-px(46),r-mid-px(5),px(33),FALSE);
    }
    void item(HDC dc,RECT rc,const Member& m,bool selected,bool focus,bool hot=false) const {
        int x=rc.left,y=rc.top,r=rc.right,b=rc.bottom,cy=(y+b)/2;
        COLORREF hover=dark?RGB(65,76,90):RGB(222,237,253);
        fill(dc,x,y,r,b,hot?hover:(selected?over:face));
        fill(dc,x,b-1,r,b,line);
        int cx=x+px(8),rad=px(7);
        rounded(dc,cx-rad,cy-rad,cx+rad,cy+rad,rad,face,(selected||hot)?blue:sub);
        if(selected){
            int sz=px(4);
            rounded(dc,cx-sz,cy-sz,cx+sz,cy+sz,sz,blue,blue);
        }
        wchar_t a[48]{},d[48]{};
        FormatSpeed(m.up,a,48);FormatSpeed(m.down,d,48);
        text(dc,std::to_wstring(m.pid),labelFont,ink,x+px(23),y,x+px(94),b);
        text(dc,a,labelFont,up,x+px(94),y,r-px(94),b,DT_RIGHT);
        text(dc,d,labelFont,down,r-px(92),y,r,b,DT_RIGHT);
        if(focus)DrawFocusRect(dc,&rc);
    }
    void button(HDC dc,RECT rc,bool ok,bool enabled,bool pressed,bool focus,const wchar_t* caption,bool hot=false) const {
        fill(dc,rc.left,rc.top,rc.right,rc.bottom,footer);
        auto bg=hot?(dark?RGB(64,76,91):RGB(222,237,253)):face;
        if(pressed)bg=dark?RGB(73,91,112):RGB(197,220,248);
        auto fg=ink;
        if(ok){
            bg=enabled?(dark?RGB(255,171,166):RGB(186,48,43)):(dark?RGB(58,63,71):RGB(236,239,242));
            if(hot && enabled)bg=dark?RGB(255,197,193):RGB(157,32,28);
            if(pressed && enabled)bg=dark?RGB(236,140,135):RGB(127,24,21);
            fg=enabled?(dark?RGB(46,16,15):RGB(255,255,255)):sub;
        }
        rounded(dc,rc.left,rc.top,rc.right,rc.bottom,px(4),bg,(focus||(!ok&&hot))?blue:(ok?bg:line));
        text(dc,caption,body,fg,rc.left,rc.top,rc.right,rc.bottom,DT_CENTER);
    }
};
