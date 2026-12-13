# StoryLite

离线剧情播放器，支持 Windows x64 和 Web。仓库与发行包只包含程序、文档和测试。剧情、立绘、背景、音乐、语音及字体均由使用者在本机提供。

## 开始使用

- Windows 用户从 Releases 下载 Windows 压缩包，完整解压，运行 StoryLite.exe。需要安装 .NET Framework 4.8 和 Microsoft Edge WebView2 Runtime。程序未签名。
- Web 用户解压 Web 包，在近期版本的 Edge 或 Chrome 中打开 web/index.html。无需服务器或联网。
- 在故事库点击「导入文件」或拖入一个或多个本地文件。支持 .slstory、.aap、.aap2。导入故事和匹配的资源包后，点击故事标题开始。
- 大型内容包会占用本地存储空间。文件通过 IndexedDB 保存，Windows 与浏览器各自管理。清除站点数据会清空对应故事库。移除条目不会删除原文件。请保留自己的原始内容包。
- 点击或空格推进，左方向键回退，数字键选择，A 自动，M 静音，F 全屏，Esc 返回。播放设置中可分别关闭动态立绘、动作、转场和镜头效果。

## 兼容范围

AA 支持 JSON 工程与 AAP2 标头、对话、分支、合流、字幕、地点、结尾、角色站位、部分演出与音频引用。工程通常没有内嵌媒体，缺少匹配文件时仍可阅读文字。专用弹窗、部分特效和编辑器状态不保证逐项还原。空白工程没有可播放台词。不会执行导入文件中的脚本。

SLStory 支持官方和二创的多章节故事、分支及可独立加载的资源包。兼容离线合集的主线地图、聊天和活动目录。详见 [格式说明](FORMAT.md)。

## 构建

在 Windows PowerShell 中从仓库根目录运行以下命令。构建脚本会获取固定版本的 WebView2 SDK，执行 SHA-256 校验后提取所需 DLL 和微软许可文件。离线构建时可通过 -Sdk 指定已经下载的同版本 NuGet 包。生成位置为 dist/StoryLite。

```powershell
.\windows\build.ps1
node --test tests/formats.test.js
```

格式测试使用 Node.js 20 或以上版本。Web 端不需要 Node.js。Windows 外壳与 Web 端共用同一份代码，虚拟域名只映射至安装目录中的 web 文件夹。
