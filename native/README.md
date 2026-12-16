# StoryLite C++ 4.0.2

这里是无 WebView 的 Windows 和 Android 播放器源码。与网页前端共用资源格式，保留主线列表与地图、MomoTalk、活动、二创、出场预览、记忆大厅和本地资源管理。对照和使用步骤见[4.0.0 版本介绍](../docs/4.0.0.md)、[操作指南](../docs/guide.md)及[导入教程](../IMPORT.md)。

## 点击动效

4.0.2 的 Windows 与 Android 原生版共用 BA ClickFX Native。按下时显示光盘、双环和碎片，按住拖动会留下渐隐轨迹。可在设置里关闭「点击动效」。低负载模式和系统关闭动画时会停用光效，按钮和手势仍可操作。

完整效果使用 OpenGL 3.3 或 OpenGL ES 3.0。仅支持旧版 OpenGL 或 OpenGL ES 2.0 的设备沿用轻量效果。程序直接在播放器画面上合成，未点击时不绘制光效。构建时需要支持 C++20 的工具链，播放器主体仍使用 C++17。

## 准备

- Windows 构建机，Python 3.11+，CMake 3.20+ 和 Ninja。将 CMake 和 Ninja 加入 PATH，或在 Android SDK 下安装 CMake 3.22.1。
- Windows 目标需要 Visual Studio 的 MSVC x64/x86 工具、Windows SDK 及 vswhere。程序使用静态 CRT，Windows 图形后端为 WGL 和 OpenGL。
- Android 目标需要 JDK 21、SDK Platform 35、Build Tools 35.0.0 和 NDK 28.2.13676358。设置 JAVA_HOME、ANDROID_SDK_ROOT，可通过 ANDROID_NDK_HOME 覆盖 NDK 路径。Android 最低 API 26，要求 OpenGL ES 2.0。
- 第三方代码均放在 [third](third/README.md)。构建不下载游戏资源。打包脚本默认不附带字体。Windows 可将自己有权使用的 AnthropicSans.ttf 放在程序旁供本机读取。

## 从仓库根目录构建

~~~powershell
python native/build.py x64 x86
python native/build.py tests
~~~

输出为 native/dist/Windows-x64 与 Windows-x86，程序和 licenses 目录一同保留。运行时 library.json 放在程序旁，请用可写目录。也可运行下列命令直接载入多个本地来源。显式提供来源会替换本次启动的来源列表并保存，请在独立副本中试验。

~~~powershell
.\native\dist\Windows-x64\StoryLite.exe "D:\Stories\Library" "D:\Stories\Indexes" --memorial "D:\Stories\Memorial"
~~~

Android 签名目录只放在仓库外，包含 theater.p12 与 store.pass，别名为 theater。使用自己的密钥和密码。切勿把签名目录加入 Git。

~~~powershell
$env:STORYLITE_KEYS = 'D:\private-signing'
python native/build.py android pure
~~~

输出为 native/dist/StoryLite-Native.apk 和 StoryLite-Pure.apk。默认构建四种 ABI，检查签名和 ZIP 对齐。SL_ABIS 可设为空格分隔的 ABI 列表，例如只编译 x86_64 用于模拟器。SL_JOBS 控制并行编译数。标准包的 Native.java 仅声明系统选择器结果、主线程及文本输入回调。Pure 使用系统 NativeActivity，不包含 classes.dex，两种包使用相同的 C++ 库。

## 代码位置

| 位置 | 职责 |
|---|---|
| core/data.cpp、core/io.cpp | 增量读取 SLS1、SLS2、AAP、AAP2、剧情解释、分支、出场预览、编译和目录索引 |
| core/app.cpp、core/ui | 应用状态、界面布局、输入、已读和设置、剧情与聊天 |
| core/draw.cpp、core/fx.cpp、core/icons.cpp | 图形、文字、缓存、立绘和特效 |
| core/memorial.cpp | 记忆大厅、骨架、表情、拖动与字幕 |
| core/audio.cpp | 混音、流式读取、循环、音量和语音 |
| platform | 窗口、系统目录选择、平台计时、输入及生命周期 |

## 本地验证

测试程序在 native/build/x64。请替换下方路径，输出文件夹使用新目录。播放器的 --check 会在输出目录中写屏幕截图、配置和 report.txt。测试仅用于本地验证，勿将输出、素材或目录内容提交到仓库。

~~~powershell
$bin = 'native\build\x64'
$lib = 'D:\Stories\Library'
$hall = 'D:\Stories\Memorial'
$idx = 'D:\Stories\Indexes\memorial-index.json'
& "$bin\clickfx-replay.exe"
& "$bin\clickfx-gl-test.exe"
& "$bin\data-test.exe" $lib $idx
& "$bin\data-test.exe" $lib $idx --last
& "$bin\data-test.exe" $lib $idx --unlinked
& "$bin\data-rig.exe" "$lib\Resources\rig"
& "$bin\memorial-test.exe" $hall $idx
& "$bin\data-compile.exe" 'D:\Temp\new-compile' 'D:\Stories\Library\Fanmade\story.aap2'
.\native\dist\Windows-x64\StoryLite.exe --check 'D:\Temp\new-check' $lib $idx --memorial $hall
~~~

三次数据检查分别走默认分支、末项分支、禁用大厅联动的路径。编译检查把原工程和编译结果按两种选项顺序重放。骨架检查不会代替真机的绘制、触摸和音频验证。详细测量口径见[受限性能测试](../docs/performance/README.md)。
