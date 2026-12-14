---
name: storylite-package
description: 为 StoryLite Windows 和 Web 制作、编译或检查纯剧情 .slstory 文件。适用于官方分卷、二创剧本、对白、选择分支、演出指令、AA 工程转换、读取 AAP/AAP2 引用并将二创剧情和非官方素材一并打包为离线文件夹、独立共享资源索引。新文件使用 SLS2，音画资源保持原格式外置。
---

# 制作与核对 StoryLite 剧情

收到「AA 二创剧情连同自定义资源一起打包」等请求时，先读 references/aa-bundle.md，直接运行 `python scripts/aa_bundle.py SOURCE.aap2 NEW_OUTPUT`，旧版 .aap 同样适用。自动读取工程和本地自定义清单，无需用户逐项整理。仅复制引用到的非官方资源，生成带 scope 的资源索引。核对 report.json，说明缺件、未匹配项和播放限制，交付整个 Fanmade 文件夹。默认保留原工程格式，只有另行要求时才编译 .slstory。

1. 阅读 references/format.md。确认输入类型，保留原有标题、语言、分支、合流和演出。除非用户要求改写，否则不修改剧情正文。不要将资源、模型、音频波形、字体、数据 URL 或任何二进制内容写进故事。
2. 对新剧情使用 UTF-8 story.json。按 official 或 fan 分类，以 episodes 表达普通故事，每话使用独立的 start 与 nodes。补齐每行出镜角色、台词、资源键和 cues。保留自动选项。检查未连接的节点和分支。若要从 AA 转换且本机有 StoryLitePlayer 源码，在仓库根目录使用 Node 20+ 运行 `node windows/compile.cjs SOURCE.aap2 OUTPUT.slstory`。也可直接使用播放器的编译按钮。原工程保持不变。
3. 在用户项目中保留 Resources、Official 和 Fanmade 的分层。只按用户指定生成外部 resources.json 映射，引用已有的原格式媒体。不要扫描无关文件。项目自定义资源放到独立目录并设置 scope。原媒体缺失时列出缺项，保留剧情引用。
4. 在本技能根目录使用 Python 3.10 或以上版本，将以下参数换成实际路径。目标文件存在时换用新版本名。默认不覆盖原稿与旧版剧情。
   
   `python scripts/slstory.py pack PROJECT/story.json OUTPUT/story.slstory`

   `python scripts/slstory.py verify OUTPUT/story.slstory`

5. 校验错误要修正后重试。verify 可读旧 SLS1、SLS2 普通故事与分卷合集。结构检查无法代替实际播放。有本机播放器时加载资源目录和新故事，走通主要分支、回退与结束，单独核对图片、音乐、声音及字幕。
6. 报告文件链接、话数、文件大小、外部资源引用与测试结果。未经用户要求不要上传用户剧情、资源或私有工程。

