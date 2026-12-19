#include "compact_dialog.rc2"

namespace compact_action {
using Member = CTooltipPopup::Member;
using Row = CTooltipPopup::ProcDisplayInfo;

static bool SameUser(HANDLE process) {
    struct User {
        alignas(TOKEN_USER) BYTE data[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
        PSID Read(HANDLE h) {
            HANDLE token=nullptr;
            if(!OpenProcessToken(h,TOKEN_QUERY,&token))return nullptr;
            DWORD size=0;
            BOOL ok=GetTokenInformation(token,TokenUser,data,sizeof(data),&size);
            CloseHandle(token);
            return ok ? reinterpret_cast<TOKEN_USER*>(data)->User.Sid : nullptr;
        }
    } me,other;
    PSID a=me.Read(GetCurrentProcess()),b=other.Read(process);
    return a && b && EqualSid(a,b);
}

// Check the same kernel object that would receive the operation. Never fall
// back to looking up a process by name or to ending a whole process tree.
static bool Matches(HANDLE h,const Member& m,const std::wstring& name) {
    FILETIME start{},exitTime{},kernel{},user{};
    if(!GetProcessTimes(h,&start,&exitTime,&kernel,&user) ||
       ((ULONGLONG(start.dwHighDateTime)<<32)|start.dwLowDateTime)!=m.created)return false;
    BOOL critical=TRUE;
    DWORD here=0,there=0;
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&here) || !here ||
       !ProcessIdToSessionId(m.pid,&there) || here!=there ||
       !IsProcessCritical(h,&critical) || critical || !SameUser(h))return false;
    wchar_t file[1024]{},windows[MAX_PATH]{};
    DWORD len=_countof(file);
    UINT n=GetWindowsDirectoryW(windows,_countof(windows));
    if(!n || n>=_countof(windows) || !QueryFullProcessImageNameW(h,0,file,&len) ||
       _wcsicmp(file,m.path.c_str()) || (!_wcsnicmp(file,windows,n) && file[n]==L'\\'))return false;
    const wchar_t* base=wcsrchr(file,L'\\');
    return base && !_wcsicmp(base+1,(name+L".exe").c_str()) &&
           WaitForSingleObject(h,0)==WAIT_TIMEOUT;
}

static bool CheckMember(const Member& m,const std::wstring& name,bool confirmed=false) {
    if(m.pid<=4 || m.pid==GetCurrentProcessId() || !m.created || m.path.empty())return false;
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE|
                         (confirmed?PROCESS_TERMINATE:0),FALSE,m.pid);
    if(!h)return false;
    bool ok=Matches(h,m,name);
    if(ok && confirmed)ok=TerminateProcess(h,1)!=FALSE;
    CloseHandle(h);
    return ok;
}

static bool Eligible(const Row& r) {
    return std::any_of(r.members.begin(),r.members.end(),[&](const auto& m){
        return CheckMember(m,r.name);
    });
}

static bool SameMember(const Member& x,const Member& y){
    return x.pid==y.pid && x.created==y.created && x.path==y.path;
}

static bool SameGroup(const Row& a,const Row& b) {
    // A change of membership or ordering during a click cancels it.
    return !_wcsicmp(a.name.c_str(),b.name.c_str()) &&
        a.members.size()==b.members.size() &&
        std::equal(a.members.begin(),a.members.end(),b.members.begin(),SameMember);
}

static bool HasCommonMember(const Row& a,const Row& b) {
    for(const auto& m:a.members)
        if(m.created && std::any_of(b.members.begin(),b.members.end(),
            [&](const Member& old){return SameMember(m,old);}))return true;
    return false;
}

#include "compact_confirmation.inl"

struct Choice {
    Row row;
    size_t originalCount;
    Card& card;
    int selected=-1;
    int hotButton=0,hotItem=-1;
};

// Owner-drawn buttons and lists receive pointer input in their own child
// windows. Hover is visual only and must never change the selected PID.
static void TrackControl(HWND h,Choice& c,int id,LPARAM pos,bool inside){
    const bool list=id==PNM_END_LIST;
    int& hot=list?c.hotItem:c.hotButton;
    const int off=list?-1:0;
    int next=off;
    if(inside && IsWindowEnabled(h)){
        POINT pt{GET_X_LPARAM(pos),GET_Y_LPARAM(pos)};
        RECT rect{};
        GetClientRect(h,&rect);
        if(PtInRect(&rect,pt)){
            if(list){
                LRESULT hit=SendMessageW(h,LB_ITEMFROMPOINT,0,pos);
                if(!HIWORD(hit) && SendMessageW(h,LB_GETITEMRECT,LOWORD(hit),(LPARAM)&rect)!=LB_ERR &&
                   PtInRect(&rect,pt))next=LOWORD(hit);
            }else next=id;
        }
    }
    if(!list && next==off && hot!=id)return;
    if(hot==next)return;
    if(next!=off){
        TRACKMOUSEEVENT tme{sizeof(tme),TME_LEAVE,h,0};
        TrackMouseEvent(&tme);
    }
    const int previous=hot;
    hot=next;
    if(!list && previous && previous!=id)
        InvalidateRect(GetDlgItem(GetParent(h),previous),nullptr,FALSE);
    InvalidateRect(h,nullptr,FALSE);
}

static LRESULT CALLBACK ControlProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    auto& c=*reinterpret_cast<Choice*>(data);
    switch(msg){
    case WM_MOUSEMOVE:
        TrackControl(h,c,int(id),lp,true);
        break;
    case WM_MOUSELEAVE:
    case WM_CANCELMODE:
    case WM_ENABLE:
        TrackControl(h,c,int(id),0,false);
        break;
    case WM_SETCURSOR:
        if(LOWORD(lp)==HTCLIENT && IsWindowEnabled(h)){
            SetCursor(LoadCursorW(nullptr,IDC_HAND));
            return TRUE;
        }
        break;
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
    case WM_KEYDOWN:
        if(id==PNM_END_LIST)TrackControl(h,c,int(id),0,false);
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(h,ControlProc,id);
        break;
    }
    return DefSubclassProc(h,msg,wp,lp);
}

static INT_PTR CALLBACK Dialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    auto* c=reinterpret_cast<Choice*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(msg==WM_INITDIALOG){
        c=reinterpret_cast<Choice*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        c->card.position(dlg);
        for(int id:{IDCANCEL,IDOK,PNM_END_LIST}){
            if(HWND h=GetDlgItem(dlg,id))
                SetWindowSubclass(h,ControlProc,id,reinterpret_cast<DWORD_PTR>(c));
        }
        const auto& group=c->row.members;
        auto title=c->row.name+L".exe";
        bool multi=c->originalCount>1;
        if(!multi)c->selected=0;
        SetWindowTextW(dlg,((multi?L"选择要结束的进程 · ":L"确认结束进程 · ")+title).c_str());
        SetDlgItemTextW(dlg,PNM_END_NAME,title.c_str());
        for(size_t i=0;i<group.size();++i){
            const auto& m=group[i];
            wchar_t u[48]{},d[48]{},line[160]{};
            FormatSpeed(m.up,u,48);
            FormatSpeed(m.down,d,48);
            if(multi){
                swprintf_s(line,L"%lu\t%s\t%s",m.pid,u,d);
                LRESULT idx=SendDlgItemMessageW(dlg,PNM_END_LIST,LB_ADDSTRING,0,(LPARAM)line);
                if(idx<0 || SendDlgItemMessageW(dlg,PNM_END_LIST,LB_SETITEMDATA,idx,i)==LB_ERR){
                    EndDialog(dlg,IDCANCEL);return TRUE;
                }
            }else{
                swprintf_s(line,L"PID %lu     ↑ %s     ↓ %s",m.pid,u,d);
                SetDlgItemTextW(dlg,PNM_END_NAME,(title+L"  "+line).c_str());
            }
        }
        SendMessageW(dlg,DM_SETDEFID,IDCANCEL,0);
        SetFocus(GetDlgItem(dlg,IDCANCEL));
        return FALSE;
    }
    if(msg==WM_ERASEBKGND)return TRUE;
    if(c && msg==WM_PAINT){
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(dlg,&ps);
        BitBlt(dc,0,0,c->card.width,c->card.height,c->card.back,0,0,SRCCOPY);
        EndPaint(dlg,&ps);
        return TRUE;
    }
    if(c && msg==WM_LBUTTONDOWN){
        RECT card{c->card.left,c->card.top,c->card.right,c->card.bottom};
        if(!PtInRect(&card,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))EndDialog(dlg,IDCANCEL);
        return TRUE;
    }
    if(c && msg==WM_DRAWITEM){
        const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        bool focus=(d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT);
        if(d.CtlID==PNM_END_LIST){
            if(d.itemID!=UINT(-1) && d.itemData<c->row.members.size())
                c->card.item(d.hDC,d.rcItem,c->row.members[d.itemData],(d.itemState&ODS_SELECTED)!=0,
                             focus,c->hotItem==int(d.itemID));
        }else if(d.CtlID==IDOK || d.CtlID==IDCANCEL){
            wchar_t caption[64]{};
            GetWindowTextW(d.hwndItem,caption,64);
            c->card.button(d.hDC,d.rcItem,d.CtlID==IDOK,!(d.itemState&ODS_DISABLED),
                           (d.itemState&ODS_SELECTED)!=0,focus,caption,c->hotButton==int(d.CtlID));
        }
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(dlg,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND || !c)return FALSE;
    if(LOWORD(wp)==IDCANCEL){EndDialog(dlg,IDCANCEL);return TRUE;}
    if(LOWORD(wp)==PNM_END_LIST && HIWORD(wp)==LBN_SELCHANGE){
        LRESULT idx=SendDlgItemMessageW(dlg,PNM_END_LIST,LB_GETCURSEL,0,0);
        c->selected=idx==LB_ERR?-1:int(SendDlgItemMessageW(dlg,PNM_END_LIST,LB_GETITEMDATA,idx,0));
        bool valid=size_t(c->selected)<c->row.members.size();
        EnableWindow(GetDlgItem(dlg,IDOK),valid);
        if(valid){
            auto caption=L"结束 PID "+std::to_wstring(c->row.members[c->selected].pid);
            SetDlgItemTextW(dlg,IDOK,caption.c_str());
        }
        InvalidateRect(GetDlgItem(dlg,IDOK),nullptr,FALSE);
        return TRUE;
    }
    if(LOWORD(wp)==IDOK && HIWORD(wp)==BN_CLICKED && HWND(lp)==GetDlgItem(dlg,IDOK) &&
       size_t(c->selected)<c->row.members.size()){
        EndDialog(dlg,IDOK);
        return TRUE;
    }
    return FALSE;
}
}

void CTooltipPopup::ConfirmEnd(ProcDisplayInfo snapshot) {
    if(m_menu_open || g_shutting_down)return;
    m_menu_open=true;
    size_t count=snapshot.members.size();
    auto& members=snapshot.members;
    members.erase(std::remove_if(members.begin(),members.end(),[&](const Member& m){
        return !compact_action::CheckMember(m,snapshot.name);
    }),members.end());
    std::stable_sort(members.begin(),members.end(),[&](const Member& a,const Member& b){
        return m_sortDown ? a.down>b.down : a.up>b.up;
    });
    const wchar_t* warning=nullptr;
    if(members.empty()){
        warning=L"进程已退出、已更换或受保护，未执行结束操作。";
    }else{
        int w=0,h=0;CalcLayout(w,h);
        compact_action::Card card(w,h,m_dpi_scale,UseTextTheme(),count>1,int(members.size()),
                                  LookupProcessIcon(snapshot.exe_path));
        compact_action::Choice c{std::move(snapshot),count,card};
        const int resource=count>1?PNM_END_GROUP:PNM_END_SINGLE;
        INT_PTR answer=-1;
        if(card.old){
            card.fill(card.back,0,0,w,h,GetBgColor());
            DrawContent(card.back,w,h,false);
            card.prepare(c.row,count);
            answer=DialogBoxParamW(m_hinst,MAKEINTRESOURCEW(resource),m_hwnd,
                                   compact_action::Dialog,reinterpret_cast<LPARAM>(&c));
        }
        if(answer==-1)warning=L"无法打开确认窗口，未执行结束操作。";
        if(answer==IDOK && !g_shutting_down && IsWindow(m_hwnd) &&
           size_t(c.selected)<c.row.members.size() &&
           !compact_action::CheckMember(c.row.members[c.selected],c.row.name,true))
            warning=L"无法结束该进程。进程可能已退出、已更换或权限不足。";
    }
    if(warning && !g_shutting_down)MessageBoxW(m_hwnd,warning,L"结束进程",MB_OK|MB_ICONINFORMATION);
    m_menu_open=false;
    if(m_hwnd)InvalidateRect(m_hwnd,nullptr,FALSE);
}

void CTooltipPopup::ClearRowHover() {
    const bool release=m_endDown;
    m_endDown=m_canEnd=m_endHot=false;
    if(m_hotRow>=0 && m_hwnd)InvalidateRect(m_hwnd,nullptr,FALSE);
    m_hotRow=-1;
    if(release && GetCapture()==m_hwnd)ReleaseCapture();
}

bool CTooltipPopup::EndHit(POINT pt) const {
    return !m_menu_open && m_canEnd && m_hotRow>=0 && m_hotRow<m_displayRows &&
        size_t(m_hotRow)<m_procs.size() && PtInRect(&m_endRects[m_hotRow],pt);
}

void CTooltipPopup::HoverRow(POINT pt) {
    int row=-1;
    if(!m_menu_open)for(int i=0;i<m_displayRows && size_t(i)<m_procs.size();++i){
        if(PtInRect(&m_rowRects[i],pt)){row=i;break;}
    }
    if(row!=m_hotRow){
        ClearRowHover();
        m_hotRow=row;
        if(row>=0)m_canEnd=compact_action::Eligible(m_procs[row]);
        if(m_hwnd)InvalidateRect(m_hwnd,nullptr,FALSE);
    }
    bool hot=EndHit(pt);
    if(m_endHot!=hot){
        m_endHot=hot;
        if(m_hwnd)InvalidateRect(m_hwnd,nullptr,FALSE);
    }
}

void CTooltipPopup::ReleaseEnd(POINT pt) {
    if(!m_endDown || GetCapture()!=m_hwnd || !EndHit(pt)){ClearRowHover();return;}
    // The modal loop can re-enter UpdateData. Carry a copy, never an index
    // or reference into the continuously changing process table.
    auto snapshot=m_procs[m_hotRow];
    ClearRowHover();
    ConfirmEnd(std::move(snapshot));
}

void CTooltipPopup::ReplaceRows(const std::vector<ProcDisplayInfo>& rows,const wchar_t* status) {
    const int pinned=m_hotRow;
    ProcDisplayInfo previous;
    if(pinned>=0)previous=std::move(m_procs[pinned]);
    m_procs=rows;
    SortCompactRows();
    if(pinned<0)return;
    if(size_t(pinned)>=m_procs.size() || m_status.empty()!=(!status || !*status)){
        ClearRowHover();
        return;
    }
    auto it=std::find_if(m_procs.begin(),m_procs.end(),[&](const ProcDisplayInfo& r){
        return !_wcsicmp(previous.name.c_str(),r.name.c_str());
    });
    if(it==m_procs.end()){
        ClearRowHover();
        return;
    }
    const bool changed=!compact_action::SameGroup(previous,*it);
    // Never leave a live button under a stationary pointer if the entire
    // app restarted. A fresh mouse movement will identify the new row.
    if(changed && (m_endDown || (m_canEnd && !compact_action::HasCommonMember(previous,*it)))){
        ClearRowHover();
        return;
    }
    // Keep just the hovered entry in place while its rates keep updating.
    auto at=m_procs.begin()+pinned;
    if(it<at)std::rotate(it,it+1,at+1);
    else if(it>at)std::rotate(at,it,it+1);
    if(changed || !m_canEnd)
        m_canEnd=compact_action::Eligible(*at);
}
