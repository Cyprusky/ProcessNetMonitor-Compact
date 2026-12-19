#include "plugin_main.cpp"
#include "compact_dialog.rc2"
#include <cstdio>
#include <cmath>
#define CHECK(x) do{if(!(x)){printf("FAILED: %s:%d\n",#x,__LINE__);return 1;}}while(0)
// Mirror the host's single reusable string buffer and its taskbar mode.
struct SampleHost final : ITrafficMonitor {
    wchar_t buf[48]{};
    const wchar_t* up=L"864 KB/s";
    const wchar_t* down=L"6.25 MB/s";
    int GetAPIVersion() override {return 0;}
    const wchar_t* GetVersion() override {return L"1.86";}
    double GetMonitorValue(MonitorItem item) override {return item==MI_UP ? 1024 : 0;}
    const wchar_t* GetMonitorValueString(MonitorItem item,int main) override {
        if(main || (item!=MI_UP && item!=MI_DOWN))return L"wrong display";
        wcscpy_s(buf,item==MI_UP ? up : down);
        return buf;
    }
    void ShowNotifyMessage(const wchar_t*) override {}
    unsigned short GetLanguageId() const override {return 0;}
    const wchar_t* GetPluginConfigDir() const override {return L"";}
    int GetDPI(DPIType) const override {return 96;}
    unsigned int GetThemeColor() const override {return 0;}
    const wchar_t* GetStringRes(const wchar_t*,const wchar_t*) override {return L"";}
};
struct CompactViewTest {
    // The only processes used in the interactive tests are copies of
    // this test executable, waiting on a temporary event with a timeout.
    struct Worker {
        HANDLE done=nullptr,process=nullptr;
        ProcTraffic sample;
        bool Start(int number) {
            wchar_t exe[1024]{};
            DWORD n=GetModuleFileNameW(nullptr,exe,_countof(exe));
            if(!n || n>=_countof(exe))return false;
            std::wstring ev=L"Local\\PNM-compact-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(number);
            done=CreateEventW(nullptr,TRUE,FALSE,ev.c_str());
            if(!done || GetLastError()==ERROR_ALREADY_EXISTS)return false;
            std::wstring cmd=std::wstring(L"\"")+exe+L"\" --fixture "+ev;
            STARTUPINFOW si{sizeof(si)};
            PROCESS_INFORMATION pi{};
            if(!CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))return false;
            CloseHandle(pi.hThread);
            process=pi.hProcess;
            FILETIME t{},e{},k{},u{};
            if(!GetProcessTimes(process,&t,&e,&k,&u))return false;
            sample.owner_ct=(ULONGLONG(t.dwHighDateTime)<<32)|t.dwLowDateTime;
            sample.pid=pi.dwProcessId;
            sample.exe_path=exe;
            sample.name=sample.exe_path.substr(sample.exe_path.find_last_of(L"\\/")+1);
            sample.speed_up=number*64000.;
            sample.speed_down=number*1024.;
            return true;
        }
        ~Worker(){
            if(done)SetEvent(done);
            if(process){WaitForSingleObject(process,3000);CloseHandle(process);}
            if(done)CloseHandle(done);
        }
    };
    static inline DWORD choose=0;
    static inline bool group=false,answered=false,failed=false;
    static bool HoverFeedback(HWND control,bool expectChange,int item=-1){
        RECT rc{};
        if(item<0)GetClientRect(control,&rc);
        else if(SendMessageW(control,LB_GETITEMRECT,item,(LPARAM)&rc)==LB_ERR)return false;
        const int x=rc.right-12,y=rc.top+7;
        auto color=[&](){
            // Flush only repaints requested by the control itself.
            UpdateWindow(control);
            HDC dc=GetDC(control);
            COLORREF value=GetPixel(dc,x,y);
            ReleaseDC(control,dc);
            return value;
        };
        SendMessageW(control,WM_MOUSELEAVE,0,0);
        auto normal=color();
        SendMessageW(control,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
        auto hovered=color();
        SendMessageW(control,WM_MOUSELEAVE,0,0);
        auto restored=color();
        bool pass=normal!=CLR_INVALID && hovered!=CLR_INVALID && restored==normal &&
                  (hovered!=normal)==expectChange;
        if(!pass)printf("Hover mismatch: control %d row %d normal %lx hover %lx restored %lx\n",
                        GetDlgCtrlID(control),item,normal,hovered,restored);
        return pass;
    }
    static BOOL CALLBACK Respond(HWND dlg,LPARAM) {
        auto& p=CProcessNetPlugin::Instance().m_popup;
        if(GetWindow(dlg,GW_OWNER)!=p.GetHwnd() || !IsWindowVisible(dlg))return TRUE;
        if(!GetDlgItem(dlg,PNM_END_NAME)){
            wchar_t msg[160]{};
            GetDlgItemTextW(dlg,65535,msg,160);
            printf("Unexpected dialog, error %lu, message length %zu\n",GetLastError(),wcslen(msg));
            failed=true;
            SendMessageW(dlg,WM_CLOSE,0,0);
            return FALSE;
        }
        HWND list=GetDlgItem(dlg,PNM_END_LIST),ok=GetDlgItem(dlg,IDOK);
        RECT frame{};
        GetClientRect(dlg,&frame);
        int w,h;p.CalcLayout(w,h);
        if((GetWindowLongW(dlg,GWL_STYLE)&WS_CAPTION) || frame.right!=w || frame.bottom!=h ||
           !(GetWindowLongW(ok,GWL_STYLE)&BS_OWNERDRAW))failed=true;
        if(bool(list)!=group || bool(IsWindowEnabled(ok))==group || !p.IsMenuOpen()){
            printf("Unexpected confirmation state: list %d group %d enabled %d menu %d\n",bool(list),group,IsWindowEnabled(ok),p.IsMenuOpen());
            failed=true;
        }
        if(!HoverFeedback(GetDlgItem(dlg,IDCANCEL),true))failed=true;
        if(!HoverFeedback(ok,!group))failed=true;
        if(group && list){
            if(!HoverFeedback(list,true,0) || !HoverFeedback(list,true,1))failed=true;
            if(SendMessageW(list,LB_GETCOUNT,0,0)!=2 || SendMessageW(list,LB_GETCURSEL,0,0)!=LB_ERR)failed=true;
            // A refresh inside the nested modal loop must not change the target.
            p.UpdateData({},0,0,nullptr);
            if(choose){
                int index=-1;
                for(int i=0;i<2;i++){
                    wchar_t text[192]{};
                    SendMessageW(list,LB_GETTEXT,i,(LPARAM)text);
                    if(wcstoul(text,nullptr,10)==choose)index=i;
                }
                if(index<0)failed=true;
                else{
                    SendMessageW(list,LB_SETCURSEL,index,0);
                    SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(PNM_END_LIST,LBN_SELCHANGE),(LPARAM)list);
                    if(!IsWindowEnabled(ok) || !HoverFeedback(ok,true))failed=true;
                    if(!HoverFeedback(list,true,1-index) || SendMessageW(list,LB_GETCURSEL,0,0)!=index)failed=true;
                }
            }
        }
        answered=true;
        SendDlgItemMessageW(dlg,choose && !failed?IDOK:IDCANCEL,BM_CLICK,0,0);
        return FALSE;
    }
    static void CALLBACK OnTimer(HWND,UINT,UINT_PTR,DWORD){
        EnumThreadWindows(GetCurrentThreadId(),Respond,0);
    }
    static bool Answer(CTooltipPopup& p,LPARAM point,bool multiple,DWORD pid=0){
        choose=pid;group=multiple;answered=failed=false;
        UINT_PTR timer=SetTimer(nullptr,0,35,OnTimer);
        if(!timer)return false;
        p.HandleMessage(WM_LBUTTONDOWN,0,point);
        if(!p.m_endDown)printf("Hit test missed: hot %d canEnd %d\n",p.m_hotRow,p.m_canEnd);
        p.HandleMessage(WM_LBUTTONUP,0,point);
        KillTimer(nullptr,timer);
        if(!answered)printf("No dialog handled. Last error %lu\n",GetLastError());
        return answered && !failed && !p.IsMenuOpen();
    }
    static int actions(CProcessNetPlugin& plugin,CTooltipPopup& p) {
        Worker first,second;
        CHECK(first.Start(1) && second.Start(2));
        std::vector<CTooltipPopup::ProcDisplayInfo> rows;
        auto update=[&](std::vector<ProcTraffic> s){
            plugin.GetProcessDisplayInfo(rows,s);
            p.UpdateData(rows,0,0,nullptr);
        };
        auto center=[](RECT r){return MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2);};
        auto move=[&](LPARAM pt){p.HandleMessage(WM_MOUSEMOVE,0,pt);};
        auto leave=[&](){p.HandleMessage(WM_MOUSELEAVE,0,0);};
        auto wrong=first.sample;
        ++wrong.owner_ct;
        update({wrong});
        draw(p,1.0f,false,L"locked.bmp");
        move(center(p.m_rowRects[0]));
        CHECK(p.m_hotRow==0 && !p.m_canEnd);
        draw(p,1.0f,false,L"locked.bmp");
        leave();
        wrong=first.sample;wrong.pid=4;
        update({wrong});move(center(p.m_rowRects[0]));CHECK(!p.m_canEnd);leave();
        wrong.pid=GetCurrentProcessId();
        update({wrong});move(center(p.m_rowRects[0]));CHECK(!p.m_canEnd);leave();
        wrong=first.sample;wrong.exe_path+=L".old";
        update({wrong});move(center(p.m_rowRects[0]));CHECK(!p.m_canEnd);leave();
        wrong=first.sample;wrong.owner_ct=0;
        update({wrong});move(center(p.m_rowRects[0]));CHECK(!p.m_canEnd);leave();
        ProcTraffic other;
        other.name=L"Sample.exe";other.pid=4;
        update({first.sample,other});
        for(float scale:{1.0f,1.25f,1.5f,2.0f}){
            draw(p,scale,false,L"hover.bmp");
            auto x=center(p.m_endRects[0]);
            move(center(p.m_rowRects[0]));
            CHECK(p.m_hotRow==0 && p.m_canEnd && !p.m_endHot);
            draw(p,scale,false,L"hover.bmp");
            move(x);CHECK(p.m_endHot);
            p.HandleMessage(WM_LBUTTONDOWN,0,x);CHECK(p.m_endDown);
            p.HandleMessage(WM_LBUTTONUP,0,center(p.m_rowRects[0]));
            CHECK(!p.m_endDown && GetCapture()!=p.m_hwnd);
            leave();
        }
        move(center(p.m_rowRects[0]));
        other.speed_up=1000000;
        update({first.sample,other});
        CHECK(p.m_hotRow==0 && p.m_procs[0].members.front().pid==first.sample.pid);
        auto x=center(p.m_endRects[0]);move(x);
        p.HandleMessage(WM_LBUTTONDOWN,0,x);
        update({second.sample,other});
        CHECK(!p.m_endDown && GetCapture()!=p.m_hwnd);
        p.HandleMessage(WM_LBUTTONUP,0,x);
        leave();
        update({first.sample});move(x);
        CHECK(Answer(p,x,false));
        CHECK(WaitForSingleObject(first.process,0)==WAIT_TIMEOUT);
        draw(p,1.25f,true,L"dark-hover.bmp");
        x=center(p.m_endRects[0]);
        update({first.sample});move(x);
        CHECK(Answer(p,x,false));
        CHECK(WaitForSingleObject(first.process,0)==WAIT_TIMEOUT);
        update({first.sample,second.sample});move(center(p.m_rowRects[0]));
        CHECK(p.m_procs[0].members.size()==2);
        draw(p,2.0f,true,L"hover-group.bmp");
        x=center(p.m_endRects[0]);
        move(x);CHECK(Answer(p,x,true));
        CHECK(WaitForSingleObject(second.process,0)==WAIT_TIMEOUT);
        update({first.sample,second.sample});move(x);
        CHECK(Answer(p,x,true,first.sample.pid));
        CHECK(WaitForSingleObject(first.process,2000)==WAIT_OBJECT_0);
        CHECK(WaitForSingleObject(second.process,0)==WAIT_TIMEOUT);
        update({first.sample});move(x);CHECK(!p.m_canEnd);leave();
        puts("PASS: light/dark button hover and leave, disabled button, PID hover without selection, pinning, drag cancel, session and instance checks, modal cancel, one chosen worker only");
        return 0;
    }
    static void draw(CTooltipPopup& p,float scale,bool dark,const wchar_t* file) {
        p.m_dark_mode=dark; p.m_dpi_scale=scale;p.RecreateScaledResources();
        int w,h;p.CalcLayout(w,h);
        HDC dc=CreateCompatibleDC(nullptr);
        BITMAPINFO bi={};auto& head=bi.bmiHeader;
        head.biSize=sizeof(head);head.biWidth=w;head.biHeight=-h;
        head.biPlanes=1;head.biBitCount=32;head.biCompression=BI_RGB;
        void* pixels=nullptr;
        HBITMAP dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
        auto old=SelectObject(dc,dib);
        PatBlt(dc,0,0,w,h,WHITENESS);
        p.DrawContent(dc,w,h,false);GdiFlush();
        BITMAPFILEHEADER fh={};
        fh.bfType=0x4d42;fh.bfOffBits=sizeof(fh)+sizeof(head);fh.bfSize=fh.bfOffBits+w*h*4;
        FILE* f=nullptr;_wfopen_s(&f,file,L"wb");
        if(f) {fwrite(&fh,sizeof(fh),1,f);fwrite(&head,sizeof(head),1,f);fwrite(pixels,w*4,h,f);fclose(f);}
        SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);
    }
    static int run(){
        InitCommonControls();
        auto& plugin=CProcessNetPlugin::Instance();
        auto& p=plugin.m_popup;
        CHECK(p.Initialize(GetModuleHandleW(nullptr)));
        auto test=CreateWindowW(L"STATIC",L"test",WS_POPUP,0,0,180,50,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        auto tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP,0,0,0,0,test,nullptr,GetModuleHandleW(nullptr),nullptr);
        TOOLINFOW t{};t.cbSize=sizeof(t);t.uFlags=TTF_IDISHWND;t.hwnd=test;t.uId=reinterpret_cast<UINT_PTR>(test);wchar_t txt[]=L"First sample";t.lpszText=txt;
        CHECK(test && tip);
        t.cbSize=TTTOOLINFOW_V1_SIZE;
        CHECK(SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&t));
        meterHint.Select(test);
        CHECK(meterHint.tip==tip);
        meterHint.Select(nullptr);
        CHECK(!meterHint.tip);
        DestroyWindow(tip);DestroyWindow(test);
        SampleHost host;
        ReadTaskbarRates(&host,p);
        CHECK(p.m_taskbarRate[0]==L"864 KB/s" && p.m_taskbarRate[1]==L"6.25 MB/s");
        std::vector<ProcTraffic> samples;
        auto add=[&](const wchar_t* n,double u,double d) {
            ProcTraffic proc;proc.name=n;proc.pid=DWORD(123+samples.size());
            proc.speed_up=u;proc.speed_down=d;proc.exe_path.clear();
            samples.push_back(proc);
        };
        add(L"DemoUpload.exe",100*1024,6*1024);add(L"demoupload.EXE",28*1024,1024);add(L"DemoDownload.exe",512,20*1024);
        add(L"DemoMusic.exe",0,0);add(L"DemoBrowser.exe",0,0);add(L"DemoSync.exe",0,0);
        std::vector<CTooltipPopup::ProcDisplayInfo> shown;
        plugin.GetProcessDisplayInfo(shown,samples);
        CHECK(shown.size()==5);
        CHECK(fabs(shown[0].speed_up-128*1024)<0.0001 && shown[0].speed_down==7*1024);
        const double gb=1073741824.0;
        p.SetMachineSample({4*gb,12*gb,3.2,18,9,10*gb,16*gb});
        p.SetTrafficSource(true);
        p.UpdateData(shown,128*1024+512,27*1024,nullptr);
        CHECK(p.m_taskbarRate[0]==L"864 KB/s" && p.m_taskbarRate[1]==L"6.25 MB/s");
        CHECK(p.m_procs[0].speed_up==128*1024 && p.m_total_down==27*1024);
        host.up=L"0B/s";host.down=L"10.25";
        ReadTaskbarRates(&host,p);
        CHECK(p.m_taskbarRate[0]==L"0B/s" && p.m_taskbarRate[1]==L"10.25");
        draw(p,1.0,false,L"light.bmp");
        host.up=host.down=L"";
        ReadTaskbarRates(&host,p);
        CHECK(p.m_taskbarRate[0]==L"1.0 KB/s" && p.m_taskbarRate[1]==L"0 B/s");
        ReadTaskbarRates(nullptr,p);
        CHECK(p.m_taskbarRate[0].empty() && p.m_taskbarRate[1].empty());
        p.PumpIconExtraction(5);
        draw(p,1.25,false,L"normal.bmp");
        draw(p,1.5,true,L"dark.bmp");
        CHECK(p.m_procs.front().name==L"DemoUpload");
        CHECK(!IsRectEmpty(&p.m_rcDetailBtn));
        auto click=[&](RECT r){p.HandleMessage(WM_LBUTTONDOWN,0,MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2));};
        click(p.m_rcSectionDown);CHECK(p.m_sortDown && !p.m_ascending && p.m_procs.front().name==L"DemoDownload");
        click(p.m_rcSectionDown);CHECK(p.m_ascending && p.m_procs.front().speed_down==0);
        click(p.m_rcSectionUp);CHECK(!p.m_sortDown && !p.m_ascending && p.m_procs.front().name==L"DemoUpload");
        add(L"ReallyLongApplicationNameToTestTextTruncation.exe",983.44*1048576,996.67*1048576);
        plugin.GetProcessDisplayInfo(shown,samples);
        p.UpdateData(shown,983.44*1048576,996.67*1048576,nullptr);
        draw(p,1,false,L"wide-values.bmp");
        CHECK(p.m_procs.front().speed_down>900*1048576);
        CHECK(p.m_procs.size()==6);
        p.UpdateData({},0.,0.,nullptr);p.SetMachineSample({});
        draw(p,1,false,L"empty.bmp");
        DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
        for(int i=0;i<10;i++)draw(p,1.0f+(i%3)*0.25f,false,L"empty.bmp");
        CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=before+1);
        printf("PASS: taskbar text, independent process totals, fallback, tooltip matching, name aggregation, sorting, top 5, DPI, GDI lifetime\n");
        CHECK(actions(plugin,p)==0);
        return 0;
    }
};
int wmain(int argc,wchar_t** argv){
    if(argc==3 && !wcscmp(argv[1],L"--fixture")){
        HANDLE done=OpenEventW(SYNCHRONIZE,FALSE,argv[2]);
        if(!done)return 2;
        WaitForSingleObject(done,15000);
        CloseHandle(done);
        return 0;
    }
    return CompactViewTest::run();
}
