# ProcessNetMonitor Compact

鼠标停在 Windows 任务栏网速条上，就能看到哪些应用正在上传和下载。把鼠标移到进程行，点红色 **×** 可选择并确认结束进程。

**[下载 Windows x64 便携版](https://github.com/Cyprusky/ProcessNetMonitor-Compact/releases/latest/download/TrafficMonitor-Compact-x64.zip)** · [版本说明与校验值](https://github.com/Cyprusky/ProcessNetMonitor-Compact/releases/latest)

便携版已打包 [TrafficMonitor 官方 V1.86 x64 Lite](https://github.com/zhongyang219/TrafficMonitor/releases/tag/V1.86) 和基于 [ProcessNetMonitor v1.20.0](https://github.com/deYangar/ProcessNetMonitor/tree/v1.20.0) 修改的插件。官方主程序保持原样，无需编译。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/panel-dark.png">
    <img src="assets/panel-light.png" width="360" alt="鼠标悬停在 Browser (3) 行，进程名右侧出现红色 ×，上传、下载和下方硬件数据仍可见">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/confirm-dark.png">
    <img src="assets/confirm-light.png" width="360" alt="浮窗内的确认卡片，按 PID 列出三个同名进程的上传和下载速度，已选中其中一个">
  </picture>
  <br>
  <sub>v1.1.1 的悬停按钮和进程选择卡片。图片由插件渲染，进程名、图标和数值均为模拟数据。</sub>
</p>

## 快速使用

1. 下载 `TrafficMonitor-Compact-x64.zip`。GitHub 自动生成的 `Source code` 仅包含源码。
2. 退出已运行的 TrafficMonitor，把 ZIP 完整解压到独立、可信且可写的文件夹。
3. 双击 `TrafficMonitor/TrafficMonitor.exe`，鼠标移到任务栏网速条上，停留片刻。

如提示缺少 `mfc140u.dll`、`msvcp140.dll` 或 `vcruntime140.dll`，请安装 [微软官方 VC++ x64 运行库](https://aka.ms/vc14/vc_redist.x64.exe) 后重试。便携包不内置运行库。部分环境下，完整 ETW 进程统计需要管理员权限。请仅在程序来源可信且目录不允许其他用户写入时使用管理员权限。

## 从浮窗结束进程

1. 把鼠标移到目标行，进程名旁会显示红色 **×**。停留时这一行的位置固定，网速继续更新。
2. 点 **×** 打开确认窗口。括号里的数字表示同名进程数。若有多个同名进程，可对照 PID 和上下行速度选中一个。鼠标移到某一行时只会高亮，点击才会选中。
3. 确认名称和 PID 后再点「结束进程」。默认焦点在「取消」，也可以按 Esc 退出。

从 v1.1.1 起，鼠标移到可用按钮上时，按钮会变色，指针会变成手形。还没选中同名进程时，「结束进程」保持灰色。

**强制结束可能会丢失未保存的内容。** 浮窗只允许结束当前用户、当前会话中能够核实身份的普通应用。系统进程、TrafficMonitor 自身和身份不明的进程会显示锁。确认后插件会再次核对进程的启动时间和文件路径，防止 PID 被复用。

## 网速与排序

- 按可执行文件名合并同名进程，最多显示五行。点「上传」或「下载」切换排序，再点一次反向排序。
- 点「查看详细」打开原插件的详情窗口。悬停时临时收起对应网速条的系统提示框，移开后恢复。
- 下方显示当日已上传和已下载的流量、内存用量、CPU 频率、显卡及硬盘利用率。无法取得的指标显示为横线。

**网速怎么看？** 浮窗顶部直接读取官方任务栏的上传、下载速度，沿用相同的单位和精度。两处重绘时机不同，刷新瞬间可能短暂错开。进程排行默认每 0.5 秒独立采样，ETW 表示本次数据来自 Windows 事件跟踪。网卡统计范围、采样时间和可见行数都会影响进程合计，因此不一定等于顶部总速。今日流量由主程序提供，内存来自 Windows。

## 已有官方主程序

先退出 TrafficMonitor，把原插件备份到插件目录外，再从便携包中取出 `TrafficMonitor/plugins/ProcessNetMonitor.dll`，放入现有程序的 `plugins` 文件夹。只替换 DLL 即可沿用原设置。恢复时退出程序并放回原 DLL。

## 从源码构建

准备 Windows x64、Python 3.10 或以上版本、Visual Studio 2022 Build Tools 的「使用 C++ 的桌面开发」组件和 Windows SDK。构建只用 Python 标准库。请在仓库根目录打开 **x64 Native Tools Command Prompt for VS 2022**，运行

```bat
python build.py --test --portable
```

构建脚本下载固定版本的插件源码和官方接口头文件，校验 SHA-256 后在临时目录中应用修改。加上 `--portable` 会一并下载官方主程序，创建含本体和插件的独立压缩包。无需管理员权限即可构建。已有同名输出时会停止，重建前请另存原来的 `dist` 目录。

构建产物为 `dist/ProcessNetMonitor.dll` 和 `dist/TrafficMonitor-Compact-x64.zip`。只需要插件时运行 `python build.py --test`。构建过程不会自动提权、注册开机任务或启动主程序。

## 数据与隐私

便携包从官方压缩包和全新默认值生成，默认开启任务栏与悬停，关闭启动更新检查、IP 归属地查询、插件调试日志及崩溃转储。插件运行时仍会按上游逻辑在本机保存按进程统计的流量历史，异常时可能产生错误日志。请勿把运行过的目录作为发布包。分享时请使用未启动过的构建产物。

## 源码与许可

| 文件 | 用途 |
| --- | --- |
| `compact_data.inl` | 同名合并、读取指标及管理悬停提示 |
| `compact_view.inl` | 浮窗绘制、排序、缩放及颜色 |
| `compact_actions.inl` | 行悬停、进程身份校验与操作确认 |
| `compact_confirmation.inl`、`compact_dialog.rc2` | 深浅色确认卡片、PID 单选列表与按钮 |
| `apply_changes.py` | 按固定版本的行范围应用改动并校验结果 |
| `test.cpp` | 用虚构数据测试浮窗。另启动两个测试程序副本，验证取消和只结束所选副本 |
| `build.py` | 下载校验、编译、测试与本地打包 |

本项目由社区独立维护，新增代码按 [MIT 许可证](LICENSE) 发布。官方主程序及接口遵循 [TrafficMonitor 的 Anti 996 许可](https://github.com/zhongyang219/TrafficMonitor/blob/V1.86/LICENSE)。上游插件 [ProcessNetMonitor 的源码](https://github.com/deYangar/ProcessNetMonitor/blob/v1.20.0/plugin/src/plugin_main.cpp) 在 `TMI_COPYRIGHT` 中标明 MIT。便携包内的 `TrafficMonitor/licenses` 保留各组件的许可与署名。
