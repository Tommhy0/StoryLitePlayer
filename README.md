# StoryLite

<p align="center">
  <a href="https://github.com/Tommhy0/StoryLitePlayer/stargazers"><img src="badges/stars.svg" alt="GitHub Stars"></a>
  <a href="https://github.com/Tommhy0/StoryLitePlayer/releases/latest"><img src="badges/version.svg" alt="最新发布版本"></a>
  <a href="#第一次播放"><img src="badges/offline.svg" alt="OFFLINE"></a>
</p>

<p align="center">
  <a href="https://github.com/Tommhy0/StoryLitePlayer/releases/latest"><img src="badges/download.svg" alt="下载程序"></a>
  <a href="IMPORT.md"><img src="badges/import.svg" alt="资源导入"></a>
  <a href="docs/guide.md"><img src="badges/guide.svg" alt="操作指南"></a>
</p>

<p align="center">
  <a href="#选哪个版本"><img src="badges/windows.svg" alt="WINDOWS"></a>
  <a href="#选哪个版本"><img src="badges/android.svg" alt="ANDROID"></a>
  <a href="#选哪个版本"><img src="badges/web.svg" alt="WEB"></a>
</p>

离线剧情播放器。打开本机的剧情与资源目录，即可选集、播放、看出场名单或进入记忆大厅。首次打开时未导入的分类显示「空」。**仓库和安装包只含程序，不附游戏素材、剧本、模型、音乐或字体。**

[4.0.0 版本介绍](docs/4.0.0.md) · [操作指南](docs/guide.md) · [资源导入](IMPORT.md) · [性能实测](docs/performance/README.md)

## 选哪个版本

| 设备与需求 | 下载文件中的标识 | 打开方式 |
|---|---|---|
| Windows，希望尽可能节省内存 | Windows-CPP | 解压到可写目录，运行 StoryLite.exe。需要可用的 OpenGL 驱动 |
| Windows，希望保留网页的文字与特效 | Windows-WebView2 | 完整解压，运行 StoryLite.exe。离线电脑请提前装好 Microsoft Edge WebView2 Runtime |
| Android，想直接用系统文件选择器 | Android-CPP | 推荐的原生版，无需 WebView |
| Android，需要与网页同一套前端 | Android-WebView | 需要支持现代网页 API 的系统 WebView |
| Android，能自行复制到应用专属目录 | Android-CPP-Pure | 无 DEX，手动放置 Library，详见[操作步骤](IMPORT.md#android) |
| 电脑浏览器 | StoryLite-Web | 完整解压，用近期的 Edge 或 Chrome 打开 web/index.html |

Windows 64 位选 x64，32 位选 x86。两套程序均提供这两种架构。Windows 可执行文件未做 Authenticode 签名。Android 支持 Android 8.0 起的系统，三个包都包含 arm64-v8a、armeabi-v7a、x86_64、x86，均不申请互联网权限。各版本独立保存设置与授权，需要分别导入同一个本地库。

## 第一次播放

1. 准备解压后的 Library。至少要有一个剧情文件和它所引用的素材。点右上角齿轮旁的向上箭头，选「导入文件夹」，选中包含 Resources 和 Official 的 Library。
2. 等待扫描完成，核对话数并返回。底栏可选主线、好感、活动、二创和记忆大厅。主线的列表与故事地图共用同一组章节封面。
3. 选中一话，点击画面或按空格推进。左方向键回退，数字键选择，A 自动，M 静音，F 全屏，Esc 返回。按键在输入框和弹窗中可能由当前控件接管。
4. 导入 .aap 或 .aap2 之后，从「二创剧情」进入。可在资源管理中编译为 .slstory，保留原工程和共享资源。

## 记忆大厅

在资源管理或底栏「记忆大厅」中选择「导入记忆大厅」，关联你已有的本地场景目录。轻触播放对话，从头顶滑动或长按可触发摸头。可用动作、语音和字幕取决于导入的文件。

独立观看只需导入场景目录。播放器按完整模型编号显示已知角色和换装的中文名，支持搜索姓名与模型编号。要在好感剧情中切换到对应场景，还需导入与剧情版本相符的 `memorial-index.json`。程序只内置名称译文，不含剧情时序表、取景数据或场景资源。详见 [导入方法](IMPORT.md#记忆大厅)。

网页前端的 Spine 4.2 模块在首次使用时从本地加载。C++ 使用[原生运行库](native/third/spine/SOURCE.md)。运行库版权及使用、分发条件见 [Spine Runtimes 许可](runtime/spine-LICENSE.txt)。如需重建模块，可运行 `npm install --prefix runtime --no-save esbuild@0.28.2 @esotericsoftware/spine-core@4.2.121` 和 `node runtime/spine-build.cjs`。正常使用播放器无需安装 npm 依赖。

## 出场角色预览

点选集卡片、章节标题或分集右侧的双人图标，可在播放前查看出场角色。主线地图在已读进度旁提供整章预览，MomoTalk 在学生资料和各话旁提供预览。整章会统计每人出现的话数。预览会包含不同选项分支，可能提前透露角色身份。打开预览不会推进剧情或写入已读进度。

「显示 NPC」默认关闭，切换后在本机保存。学生和卫星角色按本地名册及导入的角色信息归类，不随游戏更新自动变化。旧文件可能缺少姓名、身份或立绘信息，分类可能有误。没有头像时以文字代替。二创作者可以在 [资源索引中标注分类](FORMAT.md#角色预览)。

## 大厅音乐

导入含有 `Resources/music/12.ogg` 的共享库后，选集大厅会循环播放 KARUT 的《Shooting Stars》。切换分类不会重新开始。进入剧情后切换到剧情音轨，返回选集后恢复大厅音乐。网页若限制自动播放，先点击或轻触一次。

在「播放设置 → 声音」中可以开关大厅音乐，分别调节大厅音量、剧情音乐和剧情音效。大厅默认音量为 30%，会在本机保存。全部静音与快捷键 M 同步。发行包不附带音轨，详见 [音乐导入说明](IMPORT.md#大厅音乐)。

## 性能与取舍

**C++ 原生版**用 C++17 实现界面、剧情解释、动画、音频和资源读取。Windows 使用 Win32 和 OpenGL，Android 使用 NativeActivity 和 OpenGL ES 2.0。标准 Android 原生包通过极小的 Java 回调类接入系统目录授权和输入框，Pure 包省去这一步。两者都不加载网页。解码库中包含 C 代码。

物理内存不超过 2 GiB 的设备首次使用 C++ 版时，默认启用低负载模式。可在「播放设置 → 演出」切换。低负载模式限制为 30 FPS，减少纹理缓存、预取、实时立绘和点击动画。原生版的字体度量、文字折行、部分粒子、遮罩、光效和转场与网页版存在差别。原生音频推荐 Ogg Vorbis、MP3、WAV 或 FLAC。使用 AAC、M4A 或 Opus 的工程请优先尝试支持相应编码的 WebView 版。

**网页前端**由浏览器、Windows WebView2 和 Android WebView 共用。小内存模式限制预加载与解压缓存，默认减少立绘动画、环境和镜头效果。记忆大厅优先使用 WebGL，不可用时尝试 Canvas 2D。Windows WebView2 的[点击光效](windows/fx/vendor/ba-click-fx/)支持按住拖动，可在设置中单独关闭，见 [MIT 许可](windows/fx/vendor/ba-click-fx/LICENSE) 和[第三方声明](windows/fx/vendor/ba-click-fx/THIRD_PARTY_NOTICES.md)。

[实测报告](docs/performance/README.md)列出 Windows x64 进程组限制为 1 GiB、CPU 总配额为 6.25% 时的内存、换帧和长帧。帧率上限是调度目标，设备和场景会影响实际表现。

## 模型与兼容性

SLS2 仅包含剧情、指令和资源引用。加载时首先读取目录，选择章节再解压。共享文件保留原格式。参阅 [目录和格式说明](FORMAT.md)。

- AA 支持旧式有序出口与 AAP2 目标 ID、分支合流、默认选择、结局、地点、背景及弹窗、声音与台词配音、角色站位和高亮、入场与退场、动作、状态和表情。支持字号、颜色和注音。
- 解析文本中的 wait、bgshake、zmc、st、stm、str、clearST、hidemenu、showmenu、角色 fx 和 AronaTouch 指令。舞台保留返回入口。还原程度取决于本地资源及其索引。
- 读取常见 AA manifest 覆盖资源路径。角色以静态图片或预采样动画播放。浏览器不直接运行 Unity 预制体、任意 Spine 骨骼、编辑器插件或工程脚本。背景粒子、遮罩、指纹、受击与部分过渡为近似渲染。未知的专用指令、特效和缺失的媒体无法保证还原。
- Windows 网页版使用 WebView2 的虚拟主机映射访问安装目录，播放无需网络。

## 剧情打包技能

[storylite-package 2.1.0](skills/storylite-package/SKILL.md) 可将剧本编译为纯剧情 `.slstory`，也可把 AAP/AAP2 工程与引用到的自定义素材打包为离线文件夹。使用 Python 3.10 或更高版本。播放器本身无需安装技能。

从 [技能发行页](https://github.com/Tommhy0/StoryLitePlayer/releases/tag/skill-v2.1.0) 下载 ZIP，解压后将整个 `storylite-package` 文件夹放入 Codex 的 `~/.agents/skills/` 或 Claude 的 `~/.claude/skills/`。也可以直接复制仓库中 `skills/` 下的同名目录。若已有旧版，请先备份。

在技能目录下运行以下命令。请替换示例路径，输出目录须尚未创建。

```powershell
python scripts/aa_bundle.py "D:/AA/故事.aap2" "D:/导出/故事分享包" --no-global
```

检查 `report.json` 中的缺失项和未匹配引用。导入时选择整个 `Fanmade` 文件夹，所需的官方素材另行导入。详见 [AA 工程打包说明](skills/storylite-package/references/aa-bundle.md) 与 [剧本格式示例](skills/storylite-package/references/format.md)。

## 构建、编译与测试

C++ 版请参阅[原生构建与检查](native/README.md)和[第三方组件](native/third/README.md)。以下是网页前端与 WebView 宿主的构建方法。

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
