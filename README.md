# StoryLite 3

Windows、Android 和 Web 离线剧情播放器。支持 .aap、.aap2、SLS2 独立分卷及 SLS1 历史合集。仓库与程序发行包不含游戏素材、剧情、音频或字体。

## 开始使用

从 Releases 下载对应版本。首次打开时各分类显示「空」。点右上角设置旁的导入按钮，选择本地文件或 Library 文件夹。详见 [资源导入教程](IMPORT.md)。

- Windows 32 位系统选 x86 包，64 位系统推荐 x64 包。完整解压后运行 StoryLite.exe。两版均需要预装 Microsoft Edge WebView2 Runtime，离线电脑请提前准备与系统匹配的运行时。可执行文件未做 Authenticode 签名。
- Android 版支持 Android 8.0 以上及较新的系统 WebView，含 arm64-v8a、armeabi-v7a、x86_64 和 x86。新包名为 app.storylite.player，能与原内置资源版并存。使用系统文件选择器读取用户授权的本地目录，无网络权限。
- Web 版完整解压后用近期版本的 Edge 或 Chrome 打开 web/index.html。
- 底栏提供主线、好感、活动、二创和记忆大厅。点击画面或按空格推进，左方向键回退，数字键选择，A 自动播放，M 静音，F 全屏，Esc 返回。自动模式跟随指定的默认选项。

## 记忆大厅

在资源管理或底栏「记忆大厅」中选择「导入记忆大厅」，关联你已有的本地场景目录。轻触播放对话，从头顶滑动或长按可触发摸头。可用动作、语音和字幕取决于导入的文件。

独立观看不需要剧情包。要在好感剧情中切换到对应场景，还需导入与剧情版本相符的 `memorial-index.json`。播放器只提供读取索引和播放演出的功能，仓库不附带角色目录、剧情时序表、取景数据或场景资源。详见 [导入方法](IMPORT.md#记忆大厅)。

Spine 4.2 播放模块在首次使用时从本地加载。运行库版权及使用、分发条件见 [Spine Runtimes 许可](runtime/spine-LICENSE.txt)。如需重建模块，可运行 `npm install --prefix runtime --no-save esbuild@0.28.2 @esotericsoftware/spine-core@4.2.121` 和 `node runtime/spine-build.cjs`。正常使用播放器无需安装 npm 依赖。

## 出场角色预览

点选集卡片、章节标题或分集右侧的双人图标，可在播放前查看出场角色。主线地图在已读进度旁提供整章预览，MomoTalk 在学生资料和各话旁提供预览。整章会统计每人出现的话数。预览会包含不同选项分支，可能提前透露角色身份。打开预览不会推进剧情或写入已读进度。

「显示 NPC」默认关闭，切换后在本机保存。学生和卫星角色按本地名册及导入的角色信息归类，不随游戏更新自动变化。旧文件可能缺少姓名、身份或立绘信息，分类可能有误。没有头像时以文字代替。二创作者可以在 [资源索引中标注分类](FORMAT.md#角色预览)。

## 大厅音乐

导入含有 `Resources/music/12.ogg` 的共享库后，选集大厅会循环播放 KARUT 的《Shooting Stars》。切换分类不会重新开始。进入剧情、聊天或资源管理时音乐暂停，返回大厅后续播。网页若限制自动播放，先点击或轻触一次。

在「播放设置 → 声音」中可以开关大厅音乐，分别调节大厅音量、剧情音乐和剧情音效。大厅默认音量为 30%，会在本机保存。全部静音与快捷键 M 同步。发行包不附带音轨，详见 [音乐导入说明](IMPORT.md#大厅音乐)。

## 性能与取舍

共用同一前端和剧情解释器。Windows 原生宿主采用 Win32、C++17 和 WebView2，取消 .NET 桌面宿主依赖。Android 通过 Java 对接系统文件选择器和 WebView，C++17 读取文档片段，每条打开的流最多预读 64 KiB。手机保留本地授权索引，无需在应用中复制整个共享库。

低配设备限制图片预载、动画画布尺寸和解压缓存，默认关掉动态立绘、环境特效和镜头，仍可在设置中单独开启。用户可以在导入时跳过 rig。性能模式与一般模式共用主分支。实际帧率取决于 CPU、图形驱动、内存余量和磁盘。尚未在三代 i3、1 GB 内存与机械硬盘的组合上测试。

Windows 3.0.1 的 x86 和 x64 版都带有点击光效和按住拖动的拖尾，默认开启。在「播放设置 → 演出 → 点击光效」可单独关闭。系统设置为减少动画时会暂停光效，低配模式使用 Canvas 2D。点击光效采用离线内置的 [ba-click-fx 1.3.9](https://github.com/CialloKing/ba-click-fx/tree/da861a75bccaf0d8bc6de51596a3e180c0983c98)，附带 [MIT 许可](windows/fx/vendor/ba-click-fx/LICENSE) 和 [第三方声明](windows/fx/vendor/ba-click-fx/THIRD_PARTY_NOTICES.md)。

## 模型与兼容性

SLS2 仅包含剧情、指令和资源引用。加载时首先读取目录，选择章节再解压。共享文件保留原格式。参阅 [目录和格式说明](FORMAT.md)。

- AA 支持旧式有序出口与 AAP2 目标 ID、分支合流、默认选择、结局、地点、背景及弹窗、声音与台词配音、角色站位和高亮、入场与退场、动作、状态和表情。支持字号、颜色和注音。
- 解析文本中的 wait、bgshake、zmc、st、stm、str、clearST、hidemenu、showmenu、角色 fx 和 AronaTouch 指令。舞台保留返回入口。还原程度取决于本地资源及其索引。
- 读取常见 AA manifest 覆盖资源路径。角色以静态图片或预采样动画播放。浏览器不直接运行 Unity 预制体、任意 Spine 骨骼、编辑器插件或工程脚本。背景粒子、遮罩、指纹、受击与部分过渡为近似渲染。未知的专用指令、特效和缺失的媒体无法保证还原。
- 三端使用同一套离线前端。Windows 使用 WebView2 的虚拟主机映射访问安装目录，播放无需网络。

## 剧情打包技能

[storylite-package 2.1.0](skills/storylite-package/SKILL.md) 可将剧本编译为纯剧情 `.slstory`，也可把 AAP/AAP2 工程与引用到的自定义素材打包为离线文件夹。使用 Python 3.10 或更高版本。播放器本身无需安装技能。

从 [技能发行页](https://github.com/Tommhy0/StoryLitePlayer/releases/tag/skill-v2.1.0) 下载 ZIP，解压后将整个 `storylite-package` 文件夹放入 Codex 的 `~/.agents/skills/` 或 Claude 的 `~/.claude/skills/`。也可以直接复制仓库中 `skills/` 下的同名目录。若已有旧版，请先备份。

在技能目录下运行以下命令。请替换示例路径，输出目录须尚未创建。

```powershell
python scripts/aa_bundle.py "D:/AA/故事.aap2" "D:/导出/故事分享包" --no-global
```

检查 `report.json` 中的缺失项和未匹配引用。导入时选择整个 `Fanmade` 文件夹，所需的官方素材另行导入。详见 [AA 工程打包说明](skills/storylite-package/references/aa-bundle.md) 与 [剧本格式示例](skills/storylite-package/references/format.md)。

## 构建、编译与测试

在 64 位 Windows 上安装 Visual Studio C++ Build Tools（含 x86/x64 工具）、Windows SDK 和 PowerShell。脚本下载固定版本的 WebView2 SDK 并核对 SHA-256。使用 -Sdk 可指定已下载的 NuGet 包。默认构建 x64 到 dist/StoryLite，指定 -Arch x86 则输出到 dist/StoryLite-x86。运行对应的 StoryLite.exe --self-test 会检查五个入口、记忆大厅运行库、光效模块、分支播放和回退，成功时退出码为 0。Node.js 20+ 可用于编译和测试。

```powershell
.\windows\build.ps1
.\windows\build.ps1 -Arch x86
node --test tests/*.test.js
node windows/compile.cjs story.aap2 story.slstory
node windows/compile.cjs story.json new.slstory
node windows/compile.cjs story.slstory
```

Android 在 Windows 主机上使用 JDK 21、Python 3.11+、Android SDK Platform 35、Build Tools 35.0.0 与 NDK 28.2.13676358。设置 JAVA_HOME、ANDROID_SDK_ROOT。将自己的外部签名目录作为第一个参数，目录中使用 theater.p12 和 store.pass，密钥别名 theater。请勿把密钥或口令放进仓库。

```powershell
python android/build.py D:\private-signing dist/StoryLite.apk
```

编译器输出使用独占创建，防止覆盖原有文件。Android 构建会核验签名、ZIP 对齐、权限和前端文件一致性。
