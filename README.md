# ProcessNetMonitor Compact

在 Windows 任务栏的网速条上停留片刻，一个浮窗就能同时看进程上下行、今日流量和硬件状态。基于 [ProcessNetMonitor v1.20.0](https://github.com/deYangar/ProcessNetMonitor/tree/v1.20.0) 开发，搭配 [TrafficMonitor 官方 V1.86 x64 Lite](https://github.com/zhongyang219/TrafficMonitor/releases/tag/V1.86) 使用。仅修改插件，保留官方 EXE。

## 悬停和排序

- 按可执行文件名合并同名进程，最多显示五行。点「上传」或「下载」切换排序，再点一次反向排序。
- 点「查看详细」打开原插件的详情窗口。悬停时临时收起对应网速条的系统提示框，移开后恢复。
- 下方显示当日已上传和已下载的流量、内存用量、CPU 频率、显卡及硬盘利用率。无法取得的指标显示为横线。

**两处网速为什么可能不同？** 浮窗顶部合计插件同一批采样中的全部进程，包括没进入前五的进程。列表中的 ETW 表示本次数据来自 Windows 事件跟踪。任务栏默认由主程序按网卡计算。两处的采样周期、统计范围和单位取整均可能不同。今日流量由主程序提供，内存来自 Windows。

## 在新电脑上使用

准备 Windows x64、Python 3.10 或以上版本、Visual Studio 2022 Build Tools 的「使用 C++ 的桌面开发」组件和 Windows SDK。构建只用 Python 标准库。请在仓库根目录打开 **x64 Native Tools Command Prompt for VS 2022**，运行

```bat
python build.py --test --portable
```

构建脚本下载固定版本的插件源码和官方接口头文件，校验 SHA-256 后在临时目录中应用修改。加上 `--portable` 会一并下载官方主程序，创建含本体和插件的独立压缩包。无需管理员权限即可构建。已有同名输出时会停止，重建前请另存原来的 `dist` 目录。

1. 将 `dist/TrafficMonitor-Compact-x64.zip` 复制到另一台电脑，完整解压到可信、可写的独立目录。目标电脑无需编译器。
2. 退出已运行的 TrafficMonitor，再打开解压目录中的 `TrafficMonitor.exe`。如果缺少 MFC 或 VC 运行库，可安装 [Microsoft Visual C++ x64 运行库](https://learn.microsoft.com/zh-cn/cpp/windows/latest-supported-vc-redist)。
3. 鼠标移到任务栏网速条上。部分环境中获取完整 ETW 数据需要管理员权限。请先确认程序和插件来源可信。构建脚本不会自动提权、注册开机任务或启动主程序。

## 已有官方主程序

运行 `python build.py --test` 只生成 `dist/ProcessNetMonitor.dll`。退出主程序，把原插件备份到插件目录外，替换 `plugins/ProcessNetMonitor.dll` 后重新打开主程序。如需恢复，退出后放回原 DLL。建议先在独立目录测试，替换插件会沿用已有设置。

## 数据与隐私

便携包从官方压缩包和全新默认值生成，默认开启任务栏与悬停，关闭启动更新检查、IP 归属地查询、插件调试日志及崩溃转储。插件运行时仍会按上游逻辑在本机保存按进程统计的流量历史，异常时可能产生错误日志。请勿把运行过的目录作为发布包。分享时请使用未启动过的构建产物。

## 源码与许可

| 文件 | 用途 |
| --- | --- |
| `compact_data.inl` | 同名合并、读取指标及管理悬停提示 |
| `compact_view.inl` | 浮窗绘制、排序、缩放及颜色 |
| `apply_changes.py` | 按固定版本的行范围应用改动并校验结果 |
| `test.cpp` | 用虚构数据测试合并、排序、提示框、缩放与 GDI 资源释放 |
| `build.py` | 下载校验、编译、测试与本地打包 |

本仓库中新增的代码按 [MIT 许可证](LICENSE) 发布。上游插件源码、接口文件和官方主程序由构建脚本分别获取，权利归各自作者，遵循各自的许可条款。重新分发组合产物前请核对相应授权。本项目由社区独立维护。
