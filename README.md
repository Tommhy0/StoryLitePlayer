# StoryLite 2

离线 Windows 和 Web 剧情播放器。仓库、源码包与发行包均不含游戏剧情、图片、音频或字体。用户提供的内容只在本地读取。播放器支持 .aap、.aap2、.slstory。

## 快速开始

1. 从 Releases 下载对应平台的压缩包并完整解压。Windows x64 版运行 StoryLite.exe，本机需安装 .NET Framework 4.8 和 Microsoft Edge WebView2 Runtime。程序未签名。Web 版直接使用近期版本的 Edge 或 Chrome 打开 web/index.html。
2. 在故事库选择「导入文件夹」，选中包含 Resources、Official、Fanmade 的 Library。也可以单独导入共享资源目录、增量目录或若干剧情文件。低配设备可在导入前取消「导入动态立绘」。缺少资源时仍可读文字。
3. 从「进入选集」打开主线、聊天及活动，或展开独立文件列表选择一卷。替换某一卷时仅导入同名文件。点击 AA 条目旁的「编译」可另存为不含媒体的 SLS2。旧 SLS1 合集仍可直接打开。
4. 点击或空格推进，左方向键回退，数字键选择，A 自动播放，M 静音，F 全屏，Esc 返回。自动模式跟随指定的默认选择。设置中可分别关闭人物动作、动态立绘、环境特效、镜头及转场。

导入文件会写入当前终端的 IndexedDB 缓存，Windows 与浏览器各自保存。移除故事库中的条目或清理站点数据不会删除原文件。请保留原文件。资源实际占用取决于所选文件夹。低配用户可以省略 rig 文件夹。

## 模型与兼容性

SLS2 仅包含剧情、指令和资源引用。加载时首先读取目录，选择章节再解压。共享文件保留原格式。参阅 [目录和格式说明](FORMAT.md)。

- AA 支持旧式有序出口与 AAP2 目标 ID、分支合流、默认选择、结局、地点、背景及弹窗、声音与台词配音、角色站位和高亮、入场与退场、动作、状态和表情。支持字号、颜色和注音。
- 解析文本中的 wait、bgshake、zmc、st、stm、str、clearST、hidemenu、showmenu、角色 fx 和 AronaTouch 指令。舞台保留返回入口。还原程度取决于本地资源及其索引。
- 读取常见 AA manifest 覆盖资源路径。角色以静态图片或预采样动画播放。浏览器不直接运行 Unity 预制体、任意 Spine 骨骼、编辑器插件或工程脚本。背景粒子、遮罩、指纹、受击与部分过渡为近似渲染。未知的专用指令、特效和缺失的媒体无法保证还原。
- Windows 与 Web 使用同一套离线前端。Windows 使用 WebView2 的虚拟主机映射访问安装目录，播放无需网络。

## 构建、编译与测试

Windows PowerShell 中运行下列命令。构建脚本下载固定版本的 WebView2 SDK 并核对 SHA-256。离线构建可通过 -Sdk 指定同版本 NuGet 包。默认输出 dist/StoryLite。Node.js 20 或以上仅用于命令行编译或测试，不是播放依赖。

```powershell
.\windows\build.ps1
node --test tests/formats.test.js
node windows/compile.cjs story.aap2 story.slstory
node windows/compile.cjs story.json new.slstory
node windows/compile.cjs story.slstory
```

命令行编译器也可在安装 Node 的其他平台使用。输出采用独占创建，避免覆盖已存在的文件。
