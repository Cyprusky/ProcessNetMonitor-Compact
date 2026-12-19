#include "plugin_main.cpp"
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
        return 0;
    }
};
int main(){return CompactViewTest::run();}
