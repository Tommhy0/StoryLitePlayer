# SLStory v1 文件格式

扩展名为 `.slstory`。前四字节是 ASCII `SLS1`，接下来四字节是小端无符号整数 N，随后是 N 字节的 UTF-8 JSON 目录和连续的资源字节。N 上限为 32 MiB。无需解压或执行任何项目脚本。媒体按需读取。

## 最小分支故事

```json
{
  "version": 1,
  "title": "一封信",
  "kind": "fan",
  "episodes": [{
    "title": "来信",
    "start": "a",
    "nodes": [
      {"id": "a", "lines": [{"text": "门缝下有一封信。", "mode": "caption"}],
       "options": [{"text": "打开", "to": "b"}, {"text": "稍后再看", "to": "c"}]},
      {"id": "b", "lines": [{"speaker": "我", "text": "是昨天的明信片！"}], "next": "c"},
      {"id": "c", "lines": [{"text": "窗外天亮了。"}]}
    ]
  }],
  "files": {}
}
```

- `kind` 取 `official`、`fan` 或 `resources`。前两类共用章节结构，资源包可以省略 episodes。类型由制作者声明。
- 每话以 start 指向唯一的字符串节点 ID。按序显示 lines，接着进入 next 或显示 options。两者都省略即结束。可用 default 布尔值标记首选项，仍由读者确认。禁止无条件循环。通过选项返回前文时按需展开。
- 台词必须有字符串 text。可选 speaker、mode（dialogue、caption、place）、speed（instant、smooth）、background、music、sound、voice、transition（blend、fade、fade_white）及 actors。背景与配乐省略时沿用上一行，空字符串表示清空。sound 和 voice 使用 sounds 映射。没有映射的媒体将跳过。
- actors 是每行的完整站位，最多五人。每人填写 key、face（如 01）、slot（从左至右 1 到 5）、lit、shape（sig、black、near）、enter（ar、al）、action（greeting、falldownl、falldownr、shake、stiff、jump、hophop）和 emote。除 key 外均可省略。表情名见 web/formats.js 的 names 数组。
- backgrounds、music、sounds 各自将资源键映射到包内文件名。characters 的每个键对应一个对象，可含 name、image、faces、box。faces 按表情编号映射**完整立绘**。box 是 [x,y,宽,高]，建议 [-400,-1400,800,1400]。AA 兼容包按原角色名、背景名、BGM 编号、音效名和语音 ID 作为键。
- 支持 JPG、PNG、WebP、OGG、MP3、WAV、M4A，实际解码取决于本机浏览器。程序先加载本地合集和资源包，再应用当前故事的同名资源。媒体路径使用相对路径与正斜杠，禁止回退、绝对路径、URL 和忽略大小写后重名。
- files 的每个值为 [offset, length]，从 JSON 结束后开始按字节计数，首个 offset 为 0。按顺序连续写入媒体。无资源时直接在 JSON 后结束。
- catalog、art、stage 和 emotions 为原版离线合集兼容字段。新制官方内容使用 kind 为 official 的 episodes 即可。

## 创建文件

以下 Python 片段将无资源的 story.json 写成故事包。

```python
from pathlib import Path
import struct
data = Path("story.json").read_bytes()
Path("story.slstory").write_bytes(b"SLS1" + struct.pack("<I", len(data)) + data)
```
