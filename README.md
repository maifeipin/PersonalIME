# 人人输入法 (RenRen IME)

[![Windows 10/11 x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D4.svg)](https://microsoft.com/windows)
[![macOS Universal](https://img.shields.io/badge/Platform-macOS%20Universal-000000.svg)](https://apple.com/macos)
[![C++20 Core](https://img.shields.io/badge/Core-C%2B%2B20%20%2FMT-purple.svg)](https://en.cppreference.com/w/cpp/20)
[![WPF .NET 10](https://img.shields.io/badge/Manager-WPF%20.NET%2010-512BD4.svg)](https://dotnet.microsoft.com/)
[![SQLite WAL](https://img.shields.io/badge/Storage-SQLite3%20WAL-003B57.svg)](https://sqlite.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

> **人人输入法（maifeipin）—— 让每个人都能拥有属于自己的输入法，做那个越来越懂你的输入伙伴。**
>
> *智能五笔 · 拼音混输 · 零打扰 · 数据全在本地的现代 Windows 中文输入法*

## 下载与版本发布

日常使用请下载[最新正式版](https://github.com/maifeipin/PersonalIME/releases/latest)。想提前试用新功能，可在[全部版本](https://github.com/maifeipin/PersonalIME/releases)中选择标有 Pre-release 的 RC 版。

- 推送到 `main` 后，CI 根据最新正式版递增补丁号。以 `v1.1.7` 为例，后续候选版依次为 `v1.1.8-rc.1`、`v1.1.8-rc.2`。Windows 和 macOS 的测试、打包与校验都通过后才会发布。
- 确认稳定后，维护者可在已验证的提交上推送正式标签（如 `v1.1.8`），或手动运行 CI 并填写正式版本号。手动运行时留空会自动计算 RC 版本。只有正式版会更新 Latest。

## 💡 产品立意：为什么叫“人人”？

千人一面的商业输入法试图用云端大词库替所有人做决定，却往往打乱了个人的肌肉记忆、塞满了弹窗与噪音。
**人人** 的初心很简单：**输入法不该是千篇一律的公共工具，而应是每个人亲手驯化、私密专享的数字器官。**

- **人人皆可定制**：词库、编码、排序位次、候选框插件全部向你敞开，你的每一个用词偏好都由你全权定义。
- **越来越懂你**：每一次选词上屏、每一个置顶固定、每一条随手添加的短语，都会沉淀在专属于你的本地数据库里，伴随你的创作与工作自然生长，真正成为一个**越用越顺手、越来越懂你的输入法**。

---

## ✨ 核心产品价值

### 1. 🔒 100% 本地隐私与数据主权
- **零云端上传**：不收集任何击键记录，无后台联网遥测，无广告推送。
- **单文件透明存储**：所有自定义词条、个人词频习惯、置顶排序及插件配置统一存储于本地 `%APPDATA%\PersonalIME\user_dict.db`（SQLite WAL 模式）。
- **一键迁移备份**：支持标准 UTF-8 JSON 格式全量导入/导出（合并或覆盖模式），换机无缝衔接。

### 2. 🎯 多源瀑布流混输与智能反查补全
- **多方案自由组合**：内置 86 五笔（13.6 万词条）、全拼（6.5 万词条）与主流双拼方案（自然码、微软双拼、小鹤双拼，复用拼音词库零冗余）。
- **多源瀑布流召回算法 (Multi-Source Waterfall Recall)**：
  - **自定义叠加层 (Non-Blocking Custom Overlay)**：用户自定义词库作为特权置顶层优先展示，但绝不截断后续内置主词库。
  - **动态阈值次级补全 (`fallback_candidate_threshold`)**：当主输入方式（如五笔）的精确匹配候选词少于设定阈值（默认 `< 3` 个，支持 `0~9` 自由调节）时，引擎自动穿透召回次级输入方式（如全拼/双拼）词库中的精确匹配词条，排在主方案精确词之后、前缀补全词之前。
  - **反向编码内联标注 (Reverse-Lookup Code Annotation)**：凡由次级输入方式自动补全的候选词，自动反查并内联标注其主输入方式的拆字编码（例如五笔模式下输入 `ni`，候选框展示 `1. 展`、`2. 你 [wq]`、`3. 泥 [imn]`），点击或按数字键上屏时仅输出纯净正文，真正做到“提笔忘字不卡壳，边打字边记码”。

### 3. 📌 确定性排序与肌肉记忆保护
- **拒绝“词频乱跳”**：独创可解释的多级确定性排序机制：
  1. **用户固定置顶 (Pinned)**：指定编码下的置顶词条拥有绝对最高优先级，支持可视化的上下调序，绝不被自动调频打乱肌肉记忆。
  2. **编码匹配质量**：精确全码匹配 (`ExactFull`) > 前缀补全延伸 (`PrefixCompletion`)。
  3. **输入方案与词典层级**：主输入方式优先于次级补全方案；同方案内用户自定义词库优先于系统内置词库。
  4. **自适应习惯权重**：基于 30 天半衰期时间衰减算法，平滑融合个人高频习惯与近期使用加分。
  5. **稳定平局兜底**：同分候选词严格保持稳定顺序。
- **丰富词条形态**：支持单字、词组、快捷短语（如 `;dz` → 收货地址、`mail` → 邮箱）、Emoji 表情符号以及多行代码/文本模板一键上屏。

### 4. 🧩 候选栏内嵌轻量级扩展插件
- **即点即用，不抢焦点**：候选框右侧内嵌快捷设置按钮 `⚙` 与自定义插件图标栏（采用 `MA_NOACTIVATE` 原生浮窗技术，点击绝不破坏当前编辑器的输入焦点与光标）。
- **开箱预置与自由扩展**：
  - 默认预置：**计算器 (`🧮`)**、**画图 (`🎨`)**、**Edge 浏览器 (`🌐`)**。
  - 灵活扩展：通过 SQLite 插件配置，可将 **截图 (`ms-screenclip:`)**、**天气查询**、**星座运势**、**本地脚本/开发工具** 直接挂载到候选栏。
- **执行审计日志**：内置插件执行日志记录与状态追踪，每次唤起的时间、参数与成功/异常状态一目了然。

### 5. ⚡ 工业级宿主隔离与亚毫秒响应
- **宿主零崩溃承诺**：注入目标应用（记事本、VS Code、Office、浏览器）的 `PersonalIME.dll` 采用纯 `/MT` 静态编译，零第三方动态库依赖。
- **极速检索与超时熔断**：核心词库内存检索耗时 **< 0.25 毫秒**；跨进程 IPC 严格设定 50ms 熔断保护，哪怕后台服务重启，输入框也绝不假死。
- **静默一体化体验**：用户感知不到复杂的“客户端/服务端”概念——切出输入法自动就绪，任务栏托盘与候选框 `⚙` 按钮一键唤起设置中心。

---

## 🖥️ 产品功能全景

### 1. 现代原生候选浮窗
- 清晰展示当前输入编码、编号候选词（激活项蓝色圆角高亮徽标）、次选编码提示。
- **全能键盘与鼠标选词交互**：支持 `←`/`→`/`↑`/`↓` 方向键切换选中候选词（跨边界自动翻页），支持鼠标悬停（Hover）实时切换选中项，支持鼠标左键点击、`Space` 或 `Enter` 直接上屏当前高亮候选词，以及鼠标滚轮上下翻页。
- 尾部集成 **`⚙` 设置入口** 与 **动态插件图标栏**，统一视觉分隔线、圆角高光与手型光标交互。

### 2. 图形化设置与管理中心 (`设置`)
提供五大核心管理模块：
1. **词库管理**：按关键字与输入方案实时筛选词条，**支持同时联查用户个性词库与系统内置基础词库（如“歧义”）**，带【系统内置】与【用户词库】清晰来源标识，支持系统词一键带入编辑与自定义。
2. **词条排序**：查询任意编码下的全部候选词（含系统内置词库与用户词库），一键置顶/取消置顶、可视化调整固定位次。
3. **输入设置**：调整每页候选词数量（5~9）、主输入方案、双拼键位方案、混输开关、动态调频开关、中英/全半角初始状态。
4. **插件管理**：可视化管理候选栏扩展插件（图标、名称、执行路径、启动参数、启用状态、排序），支持一键测试运行与查看/清空执行日志。
5. **系统与诊断**：实时监控引擎连接状态、词库容量统计、JSON 数据导入导出、学习词频一键重置。

### 3. ⌨️ 常用快捷键与操作
| 快捷键 | 功能说明 |
| :--- | :--- |
| **`CapsLock`** 或 **`Ctrl + Space`** | **中 / 英文模式切换**。<br>• 切换至英文模式后，键盘直接输入**默认输出英文小写**（如 `abc`）；<br>• 需要大写时按住 **`Shift + 字母`** 辅助输出大写（如 `A`）；<br>• `Ctrl+C`、`Ctrl+V` 等常用系统快捷键原生透传放行。 |
| **`Space`** 或 **`Enter`** | 确认上屏当前高亮选中的候选词。 |
| **`1` ~ `9`** | 数字键直选对应序号的候选词上屏。 |
| **`←` / `→` / `↑` / `↓`** | 方向键高亮选中项移动（跨越首末项时自动触发上/下翻页）。 |
| **`-` / `=`** 或 **`PageUp` / `PageDown`** | 候选词列表上一页 / 下一页翻页。 |

---

## 🚀 快速开始

### 方式一：Windows 用户安装体验
1. **安装包安装（推荐）**：
   下载并运行 `PersonalIME-Setup-x64.exe`，向导将自动完成组件部署、TSF 输入法注册与开机静默自启配置。
2. **绿色便携版免安装体验**：
   下载并解压 `PersonalIME-v*-portable-x64.zip` 到任意目录（如 `D:\PersonalIME`）：
   - 双击运行 **`start.bat`**：一键注册 TSF 输入法、静默启动后台服务并拉起设置中心。
   - 双击运行 **`stop.bat`**：一键反注册并安全停止后台服务，实现无残留彻底卸载。
3. **开始打字**：
   打开任意文本框或编辑器（如记事本），按 `Win + 空格` 切换至 **人人** 即可开始输入；点击候选框右侧 `⚙` 或任务栏托盘图标可随时打开设置中心。

### 方式二：macOS 用户安装体验
1. **PKG 安装包（推荐）**：
   下载并双击运行 `PersonalIME-macOS-v1.1.0.pkg`，按向导一键安装至系统 `/Library/Input Methods/` 目录。
2. **DMG 镜像安装**：
   下载并挂载 `PersonalIME-macOS-v1.1.0.dmg`，将 `PersonalIME.app` 复制至 `/Library/Input Methods/` 目录。
3. **本地一键安装脚本（源码构建）**：
   在终端执行 `sudo ./scripts/install_mac.sh`，脚本将自动完成安装、代码重签名、系统注册与服务拉起。
4. **启用并开始输入**：
   - 打开 macOS「系统设置」->「键盘」->「文字输入」->「编辑...」；
   - 点击左下角「+」，在「简体中文」中选中「人人输入法 (PersonalIME)」并添加；
   - **关键操作**：点击右下角蓝色的「完成 (Done)」按钮保存设置；
   - 按 `Control + Space` 切换输入法即可畅享输入；点击候选栏右侧 `⚙` 可打开原生设置中心。
   - *(注：若系统提示“无法打开，因为无法验证开发者”，在「系统设置」->「隐私与安全性」最下方点击“仍要打开”即可)*。

### 方式三：开发者本地极速迭代 (`dev.ps1` / `install_mac.sh`)

#### 1. Windows 快速迭代 (`dev.ps1`)
项目提供了秒级本地开发脚本 `scripts/dev.ps1`：

```powershell
# 一键完成：释放进程锁 -> 增量编译 -> 注册并自动切换系统默认输入法为“人人” -> 静默启动服务 -> 打开记事本测试
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1

# 常用开发命令：
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1 -Action status   # 查看当前注册状态、服务进程与 DLL 加载宿主
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1 -Action manager  # 直接打开“人人 设置”图形管理界面
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1 -Action reload   # 不重新编译，快速重启后台服务与记事本
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1 -Action stop     # 停止测试环境
```

> **提示**：首次在系统注册 TSF 输入法或刷新 `Win + 空格` 系统级名称缓存时，请以管理员身份执行一次：
> ```powershell
> powershell -ExecutionPolicy Bypass -File scripts\register.ps1
> ```

#### 2. macOS 快速迭代 (`install_mac.sh`) 与系统机制深度排障
在 macOS 下源码编译并更新安装：

```bash
# 自动编译、安装至 /Library/Input Methods/、代码签名并拉起最新服务
sudo ./scripts/install_mac.sh
```

> [!IMPORTANT]
> **macOS 输入法开发与安装必读排障机制（避免踩坑）：**
> 
> 1. **旧进程驻留与缓存不读盘**：
>    macOS 输入法是以系统守护进程（Daemon）常驻内存的。当更新安装替换 `/Library/Input Methods/PersonalIME.app` 时，**已在运行的旧进程仍持有已删除文件的句柄**，不会自动读盘加载新代码！`install_mac.sh` 会自动执行进程重置；手动更新后若新功能未生效，请执行 `killall PersonalIME && open -a "/Library/Input Methods/PersonalIME.app"` 确保新进程运行。
> 2. **已打开的应用（老进程）不感知新输入法**：
>    macOS 的 TIS（文本输入服务）在应用启动时建立输入法连接并进行缓存。在输入法重装/更新**之前就已经打开的软件**（如 Chrome、IDE、微信等），内部持有的是已断开的旧会话。**必须彻底关闭并重启该应用**（或打开一个全新的软件），新程序才会向系统重新枚举并连接最新输入法。
> 3. **系统自动回退至英文 (U.S.) 键盘**：
>    当 `/Library/Input Methods/` 下的 app 被重新覆盖时，macOS 出于安全保护会自动取消勾选并切回系统内置的 **U.S. 键盘**。更新后若打字直接出英文，只需按快捷键 **`Control + Space`** 或在右上角菜单栏重新点击勾选 **「人人输入法」** 即可。
> 4. **首次安装务必点击「完成 (Done)」**：
>    在 macOS「系统设置」->「键盘」->「文字输入」->「编辑...」中点击 `+` 添加「人人输入法」后，**必须点击右下角蓝色的「完成」按钮**，macOS 才会将配置持久化写入 `HIToolbox.plist`。
> 5. **为什么设置窗口内无法输入中文？**
>    macOS TIS 严格禁止输入法服务为其自身的原生窗口（如设置管理窗口）提供按键拦截代理，以防止进程内 IPC 递归导致死锁或假死。设置窗口内的文本框仅接受直接英文键入或剪贴板粘贴（后续版本将把设置面板独立打包为独立 App 进程）。

---

## 🏗️ 系统架构概览

```mermaid
flowchart LR
    subgraph Host ["目标应用进程 (Notepad / VS Code / Edge / Word)"]
        TSF["Windows TSF 框架"]
        TIP["PersonalIME.dll (超薄客户端)"]
        CW["原生候选窗 + ⚙设置 + 🧩插件栏"]
        TSF <--> TIP
        TIP --> CW
    end

    subgraph Daemon ["静默后台引擎服务 (ime-service.exe)"]
        FastPipe["高速输入管道 (50ms 熔断)"]
        AdminPipe["管理配置管道 (PIMA 协议)"]
        Engine["ime-core 核心引擎\n(五笔 / 全拼 / 双拼 / 4级排序 / 反查)"]
        PluginMgr["插件执行器 & 审计日志"]
        FastPipe <--> Engine
        AdminPipe <--> Engine
        AdminPipe <--> PluginMgr
    end

    subgraph Storage ["本地数据层 (%APPDATA%\\PersonalIME)"]
        DB[("user_dict.db (SQLite WAL)\n词库 · 习惯 · 置顶 · 插件 · 日志")]
        Dicts[("预编译词典\nwubi86.dict / pinyin.dict")]
    end

    subgraph UI ["图形管理中心 (PersonalIME.Manager.exe)"]
        WPF["WPF 设置与词库/插件管理器"]
    end

    TIP <== "二进制命名管道" ==> FastPipe
    WPF <== "JSON 管理管道" ==> AdminPipe
    Engine <--> DB
    Engine <--> Dicts
    PluginMgr <--> DB
```

---

## 📦 完整构建、测试与打包发布

### 环境要求
- **操作系统**：Windows 10 / 11 (x64)
- **编译环境**：Visual Studio 2022+（C++ 桌面开发工作负载）、CMake 3.20+、.NET 10.0 SDK

### 全流程命令
```powershell
# 1. 编译全部 C++ 核心、服务、TSF 客户端与 12 组原生测试套件
powershell -ExecutionPolicy Bypass -File scripts\dev.ps1 -Action build -BuildTests

# 2. 运行 C++ 管理管道与插件集成测试
.\build\Release\test_admin_ipc.exe

# 3. 运行 C++ 候选窗与插件交互测试
.\build\Release\test_candidate_window.exe

# 4. 运行 WPF 管理器 .NET 单元测试 (50 项用例)
dotnet test src\manager\PersonalIME.Manager.Tests

# 5. 一键生成发布包 (Portable ZIP + SHA256 清单 + Inno Setup 安装包)
powershell -ExecutionPolicy Bypass -File scripts\package_release.ps1
```

---

## 🗺️ 产品演进路线图 (Roadmap)

### 已交付里程碑
- [x] **Stage 1：TSF 宿主安全与跨进程通信基座**（COM 引用安全、多 Context 隔离、50ms 超时保护、原生候选浮窗）
- [x] **Stage 2：多方案核心引擎与本地持久化**（86 五笔、全拼、自定义短语、4 级确定性排序、SQLite WAL、20万+ 词典、`ime-cli`）
- [x] **Stage 3：端到端输入闭环与回执可靠性**（中英/全半角/标点转换、WAL 持久化回执日志、无感进程守护）
- [x] **Stage 4：现代化 WPF 管理中心与高阶特性**（词库 CRUD、内置词条置顶调序、双拼多方案支持、编码反查、系统诊断）
- [x] **Stage 5：产品化重塑“人人”与轻量插件生态**（全链路品牌升级、SVG 矢量图标、候选栏插件矩阵与日志审计、一键安装包与 `dev.ps1` 工作流）
- [x] **Stage 6：macOS 原生跨平台支持与自动化发布**（InputMethodKit 协议实现、Swift 暗黑高保真候选窗、C++20 跨平台核心无缝复用、多源瀑布流补全与编码反查、GitHub Actions CI 双平台自动化发布）
- [x] **Stage 7：无重启版本化升级与安装可靠性加固**（`versions\<ver>\PersonalIME.dll` 隔离部署、COM `InProcServer32` 路径切换与完整注册表快照回退、精确目录归属进程清理、候选框即时预览与通用宿主锚点回退）

---

## 📄 开源协议

本项目基于 [MIT License](LICENSE) 开源发布。内置词典数据源自 Rime 开源社区，遵循其开源许可协议。
