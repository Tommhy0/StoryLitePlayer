# StoryLite 4.0.0 资源导入教程

第一次打开时，底栏显示主线剧情、好感剧情、活动剧情、二创剧情和记忆大厅。没有内容的分类只显示「空」。点右上方设置齿轮旁的 **向上箭头** 打开「资源管理」。这里的导入只发生在本机，不会把资源上传到 GitHub 或其他服务器。

Windows 有 CPP 与 WebView2 两种包，Android 有 CPP、WebView 和 CPP-Pure 三种包。带文件选择器的版本可以直接按下表操作。仅 Android CPP-Pure 需要手工放置文件，见 [Android](#android)。

## 选择适合的导入方式

| 手头的内容 | 选择哪个按钮 | 选择什么 |
|---|---|---|
| 已经整理好的完整离线库 | 导入文件夹 | Library 整个目录 |
| 第一次只想看某一卷 | 导入文件夹，再导入文件 | 先选 Resources，再选需要的 .slstory |
| 单独的二创剧情 | 导入文件 | .aap、.aap2 或 .slstory，可多选 |
| 共享素材、增量素材、项目自定义音画 | 导入文件夹 | 含 resources.json 或 manifest.json 的目录 |
| 旧版单文件合集 | 导入文件 | 原 SLS1 格式的 .slstory |
| 本地记忆大厅 | 导入记忆大厅 | 包含模型、图集、贴图页和可选配音的文件夹 |
| 记忆大厅索引 | 导入文件 | 与场景和好感剧情版本匹配的 memorial-index.json |

## 记忆大厅

1. 在底栏「记忆大厅」右上角或资源管理页点「导入记忆大厅」。选择本机的 `memorial` 或 `l2d` 目录，保留原始文件名和层级。支持 Spine 4.2 的 `*_home.skel`、同名 `.atlas` 或 `.atlas.txt` 和全部图集页。也支持带 `memorial.json` 的独立场景包。
2. 配音和简体字幕可以随目录一起导入，也可单独选择包含 `audio`、语言子目录或 `zh-CN.yaml` 的文件夹。字幕按动画事件键匹配。选中、日、韩语音优先级后，播放器会在可用录音间回退。
3. 用「导入文件」选择 `memorial-index.json`，也可以把它放在场景文件夹下随目录导入。索引提供场景名称、取景位置、曲号和好感剧情切入点。以后可在资源管理页单独移除或更新索引。没有索引时，仍可按模型文件名查找场景。
4. 导入好感剧情分卷与公共资源后，匹配的分集会标出「记忆大厅」。播放到相应段落时切入特殊字幕，结束后继续剧情和聊天。模型不可用或分卷结构不匹配时保留普通剧情。

浏览器和 Windows WebView2 对原格式散装目录只保留本次窗口的文件引用。Windows C++ 会在程序旁边的 library.json 记录路径和设置。Android 带选择器的版本会尝试恢复已授权的目录。移动文件或更改权限后请重新选择。移除引用不会删除原文件。

## 导入完整离线库

首次使用最简单的做法是解压整个离线库，保留下面的目录结构，选择最外层 Library。程序发行包本身不含剧情与游戏素材。请使用自己有权使用的资源。

```text
Library/
├─ Resources/
│  ├─ resources.json
│  ├─ bg/         背景
│  ├─ cast/       立绘
│  ├─ face/       表情
│  ├─ rig/        动态立绘，可选
│  ├─ music/      音乐
│  ├─ se/         音效
│  ├─ voices/     配音，可选
│  ├─ popups/     弹窗
│  ├─ ui/         界面
│  └─ momo/       头像与聊天图片
├─ Official/
│  ├─ 序章.slstory
│  ├─ Vol.1.slstory
│  ├─ 好感剧情.slstory
│  └─ 活动剧情.slstory
└─ Fanmade/
   ├─ 故事.aap2
   └─ 故事/
      ├─ manifest.json
      └─ voices/
```

## 大厅音乐

选集大厅循环播放《Shooting Stars》。已导入含有 `Resources/music/12.ogg` 的共享库时无需再次导入。若设置提示缺少音轨，可以单独建立 `LobbyMusic/music/12.ogg`，选择「导入文件夹」并选中 `LobbyMusic`。请使用自己有权使用的本地文件。优先用 Ogg Vorbis、MP3 或 WAV。M4A 需使用支持该编码的 WebView 或浏览器。保留原扩展名，如 `music/12.mp3`。

返回大厅，打开右上角齿轮，选择「声音」。确认「大厅音乐」已开启、「大厅音量」大于零且「全部静音」已关闭。网页首次打开可能需要先点一下页面。大厅开关和音量单独保存，不会改变剧情音乐音量。应用进入后台时暂停播放。

## Windows 和 Web

1. 在 Windows 的「设置 → 系统 → 关于」查看系统类型，32 位选 x86，64 位选 x64。完整解压到一个可写的新目录，运行 StoryLite.exe。WebView2 版要保留同级 web 文件夹和其中的 fx 目录，本机需有 WebView2 Runtime。CPP 版使用 OpenGL，可单独运行。Web 版用较新的 Edge 或 Chrome 打开 web/index.html。
2. 点右上角向上箭头。内存紧张时可取消「导入动态立绘」或 C++ 版的「读取动态立绘」，再点「导入文件夹」。
3. 选择 Library 并确认系统提示。等待出现官方话数、资源文件数和二创条目。若只显示资源目录，检查是否漏选了 Official 或 Fanmade。
4. 点左上角「返回」，在底栏选择对应分类。进入有内容的好感分类会打开独立聊天界面，点关闭回到选集。多话故事先选章节，再点话数。
5. Windows C++ 记录原文件路径。如需换目录升级，可在程序退出后将同版本的 library.json 一起复制到新 C++ 目录。Windows WebView2 和浏览器分开保存本地缓存。更换浏览器、清理站点数据、移动本地网页后可能需要重新导入。如果提示「本次可用」，检查剩余空间和浏览器存储设置。保留原始文件。

## Android

### 使用系统文件选择器

1. 安装 Android-CPP 或 Android-WebView。两者的包名分别为 app.storylite.cpp 和 app.storylite.player，可以同时安装。将解压好的 Library 文件夹复制到手机本机存储，推荐放在 Documents/Library。不要只复制 APK 或 ZIP。
2. 打开 StoryLite，点齿轮旁的向上箭头，选「导入文件夹」。在系统文件管理器中进入 Documents，再进入 Library。屏幕上应能看到 Resources、Official、Fanmade。
3. 点「使用此文件夹」，确认允许访问这个目录。若按钮变灰，请进入 Library 子目录再尝试，避免选整个存储根目录或下载根目录。部分厂商需要从系统文件管理器切换到本机存储。
4. 等待扫描完成，点返回。Android 会记住获准访问的位置并按需读取文件。**不要删除、移动或重命名已导入的目录**。更换文件后请重新导入对应的目录或剧情，以更新索引。
5. 系统返回键优先关闭设置、退出当前话或返回上一级。在主线首页再次返回即可退出。应用不申请互联网权限。

### 使用 Android-CPP-Pure

纯原生包名为 app.storylite.cpp.pure。首次打开后退出，把 Resources、Official、Fanmade 和可选的 Memorial 放进应用自己的 files/Library 下，再打开应用，在资源管理中点「扫描 Library」。模型和索引可置于 Library/Memorial。**先备份库，再卸载应用或清理应用数据**，应用专属目录可能被系统一起删除。

手机文件管理器不能写入 Android/data 时，可用已获设备授权的 Android SDK Platform Tools。以下命令在电脑上进入含有 Library 子目录的目录后执行，仅用于这个测试设备。

~~~powershell
adb devices
adb push Library /sdcard/Android/data/app.storylite.cpp.pure/files/
~~~

有多台设备时使用 adb -s 设备序列号 push。复制后确认层级为 files/Library/Official，避免重复一层 Library。若只希望在系统文件管理器里选择共享目录，请使用普通 Android-CPP。

## 新增与更新

- 新版 .slstory 只含剧情与资源引用。已有共享目录时，更新一卷只需备份原卷、换入对应的同名文件。网页前端重新导入并确认替换，C++ 版点「刷新本地资源」。制作普通剧情时由 kind 决定进入主线或二创分类。
- 导入 AAP 或 AAP2 后，在「二创剧情」中阅读。在资源管理页点该条目旁的「编译」，另存为 .slstory。原工程会保留。编译不会将图片和音乐打进新文件。Windows C++ 输出到程序旁的 Compiled，Android C++ 保存到 Android/data/对应包名/files/Compiled，同名文件自动加数字。与他人分享时请另行提供有权分发的自定义素材。
- 自定义资源目录使用独立名称。与工程同名的目录可和工程一起导入。分开导入时可在 resources.json 中设置 scope 为故事名或工程名。资源键须和脚本中的引用匹配。说明见 [文件格式](FORMAT.md)。
- 点击条目右侧的 × 可移除本机索引或缓存，源文件会保留。C++ 版请展开「来源目录与文件」，一个目录作为一个来源移除。若要撤销 Android 文件夹访问授权，请在系统中管理应用的文件权限或清除应用数据。清除应用数据后需要重新导入。

## 排查

| 现象 | 处理方法 |
|---|---|
| 分类显示「空」 | 检查该类是否已有剧情。单独导入 Resources 不会生成剧情。检查资源管理页的错误提示。 |
| 有台词，没有角色、音乐或背景 | 导入匹配的 Resources 或工程自定义目录，确认相对路径、文件名和编号一致。 |
| Android 重启后提示无法恢复 | 检查原目录是否移动或授权是否失效，重新选择本机目录。 |
| 图片正常但动画少 | 低配设备默认限制动态立绘。需要时勾选「导入动态立绘」，重新导入含 rig 的 Resources，并在设置中开启动态立绘。 |
| 卡顿或内存不足 | 关闭动态立绘、环境特效和镜头平移，必要时关闭背景转场。优先使用已编译分卷，仅加载要看的卷。 |
| C++ 版黑屏或无法启动 | 检查系统 OpenGL 驱动，尝试另一套 WebView 版。 |
| 旧立绘碎裂或错位 | 4.0 识别部分旧版动态图集的旋转信息。仅有损坏静态图片时，请用对应资源包的正确图片替换，重新扫描或导入。 |
| WebView 或网页无法解压章节 | 检查 Windows WebView2、Android 系统 WebView 或浏览器是否支持 CompressionStream、DecompressionStream 和 IndexedDB，再检查文件是否完整。 |
