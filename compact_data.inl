// UI-thread adapter for the stock TrafficMonitor 1.86 plugin interface.
// Suppress only the standard tooltip registered for the hovered meter.
// A disabled, unloaded or hidden popup leaves the host preferences intact.
struct MeterHint {
    HWND meter = nullptr, tip = nullptr;
    ULONGLONG next = 0;
    static bool Local(HWND w) {
        DWORD pid = 0;
        return w && GetWindowThreadProcessId(w, &pid) == GetCurrentThreadId() &&
            pid == GetCurrentProcessId();
    }
    static bool IsTip(HWND w) {
        wchar_t cls[64]{};
        return Local(w) && GetClassNameW(w,cls,64) &&
            !lstrcmpiW(cls, TOOLTIPS_CLASSW);
    }
    static BOOL CALLBACK Check(HWND w, LPARAM ctx) {
        auto& scope = *reinterpret_cast<MeterHint*>(ctx);
        if (!IsTip(w)) return TRUE;
        // Stock 1.86 creates its own CToolTipCtrl for each meter, owned by
        // that dialog. Do not touch controls belonging to another window.
        if (GetWindow(w,GW_OWNER) != scope.meter ||
            SendMessageW(w,TTM_GETTOOLCOUNT,0,0) != 1) return TRUE;
        scope.tip=w;
        SendMessageW(w,TTM_ACTIVATE,FALSE,0);
        SendMessageW(w,TTM_POP,0,0);
        return FALSE;
    }
    void Select(HWND h) {
        if (h && !Local(h)) h=nullptr;
        if (h != meter) {
            if (IsTip(tip)) SendMessageW(tip,TTM_ACTIVATE,TRUE,0);
            meter=h; tip=nullptr; next=0;
        }
        if (!h || IsTip(tip)) return;
        const auto now=GetTickCount64();
        if (now < next) return;
        next=now+500;
        EnumThreadWindows(GetCurrentThreadId(),Check,reinterpret_cast<LPARAM>(this));
    }
};
static MeterHint meterHint;

void CProcessNetPlugin::GetProcessDisplayInfo(
        std::vector<CTooltipPopup::ProcDisplayInfo>& out,
        const std::vector<ProcTraffic>& stats) {
    // One immutable sample for both directions and the total. Never add
    // values from the older m_recent maps to this sample.
    struct NoCase {
        bool operator()(const std::wstring& a,const std::wstring& b) const {
            return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;
        }
    };
    out.clear();
    std::map<std::wstring,size_t,NoCase> index;
    for (const auto& s:stats) {
        std::wstring name=s.name;
        if (name.empty() && !s.exe_path.empty())
            name=s.exe_path.substr(s.exe_path.find_last_of(L"\\/")+1);
        if (name.size()>4 && !_wcsicmp(name.c_str()+name.size()-4,L".exe"))
            name.resize(name.size()-4);
        if (name.empty()) name=L"PID "+std::to_wstring(s.pid);
        auto [it,fresh]=index.try_emplace(name,out.size());
        if (fresh) out.push_back({name,{},0,0});
        auto& row=out[it->second];
        if (row.exe_path.empty()) row.exe_path=s.exe_path;
        row.members.push_back({s.pid,s.owner_ct,s.exe_path,s.speed_up,s.speed_down});
        row.speed_up+=s.speed_up;
        row.speed_down+=s.speed_down;
    }
}

// V1.86 returns a pointer to a single shared CString. Copy each direction
// immediately, on the UI thread, before the next request overwrites it.
static void ReadTaskbarRates(ITrafficMonitor* host, CTooltipPopup& popup) {
    for (bool up : {true, false}) {
        const auto item=up ? ITrafficMonitor::MI_UP : ITrafficMonitor::MI_DOWN;
        const wchar_t* value=host ? host->GetMonitorValueString(item, false) : nullptr;
        if (value && *value) {
            popup.SetTaskbarRate(up,value);
        } else if (host) {
            wchar_t fallback[48]{};
            FormatSpeed(host->GetMonitorValue(item),fallback,48);
            popup.SetTaskbarRate(up,fallback);
        } else {
            popup.SetTaskbarRate(up,L"");
        }
    }
}

void CProcessNetPlugin::UpdateHostTooltip(bool force) {
    // Read the already formatted rates on each visible hover tick,
    // independently from slower hardware counters and process sampling.
    ReadTaskbarRates(m_app,m_popup);
    const auto now=GetTickCount64();
    if(!force && now-m_host_tooltip_tick<500) return;
    m_host_tooltip_tick=now;
    CTooltipPopup::MachineSample sample;
    if(m_app) {
        sample.tx=m_app->GetMonitorValue(ITrafficMonitor::MI_TODAY_UP_TRAFFIC);
        sample.rx=m_app->GetMonitorValue(ITrafficMonitor::MI_TODAY_DOWN_TRAFFIC);
        sample.cpu=m_app->GetMonitorValue(ITrafficMonitor::MI_CPU_FREQ);
        sample.gpu=m_app->GetMonitorValue(ITrafficMonitor::MI_GPU_USAGE);
        sample.disk=m_app->GetMonitorValue(ITrafficMonitor::MI_HDD_USAGE);
    }
    MEMORYSTATUSEX ram{};
    ram.dwLength=sizeof(ram);
    if (GlobalMemoryStatusEx(&ram)) {
        sample.ram=double(ram.ullTotalPhys-ram.ullAvailPhys);
        sample.capacity=double(ram.ullTotalPhys);
    }
    m_popup.SetMachineSample(sample);
}
